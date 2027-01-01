// A drawing as lines of numbers, the same as tools/dump.c prints for a scene of Skifte's.
import { chainsOf } from "../src/doc/display/outlines.ts";
import { matrixOfShape } from "../src/doc/display/posed.ts";
import { localBoundsOf } from "../src/doc/display/reach.ts";
import { freshTopologyOf } from "../src/doc/geometry/topology/findSurfaces.ts";
import { indexShape, polygonsOfSurface } from "../src/doc/geometry/topology/shapeIndex.ts";
import { inkReader } from "../src/doc/look/marbled/inkAt.ts";
import { packInk, sheetOf } from "../src/doc/look/marbled/packInk.ts";
import { profiledPolygons } from "../src/doc/geometry/widthProfile.ts";
import { resolvePaint } from "../src/doc/look/paint/resolvePaint.ts";
import { APART } from "../src/doc/patterns/shared/apart.ts";
import { characterMark, characterPath } from "../src/doc/text/characters.ts";
import { applyMatrix } from "../src/lib/math.ts";
// A crop, or a Spectrogram that's turned or goes by, moves, turns and enlarges shapes as they are: where that puts a place, a handle and a width.
const seenOf = (shape) => {
	const matrix = matrixOfShape(shape), zoom = Math.hypot(matrix[0], matrix[1]);
	const place = (at) => applyMatrix(matrix, at), [x, y] = place([0, 0]);
	return { isMoved: zoom !== 1 || matrix[1] !== 0 || x !== 0 || y !== 0, zoom, place, way: (by) => { const [a, b] = place(by); return [a - x, b - y]; } };
};
const movedBy = ({ place, way, zoom }, { points, edges }) => ({
	points: points.map((p) => { const [x, y] = place([p.x, p.y]); return { ...p, x, y }; }),
	edges: edges.map((edge) => ({ ...edge, handleA: edge.handleA && way(edge.handleA), handleB: edge.handleB && way(edge.handleB),
		...(edge.width && { width: edge.width * zoom }) })),
});
// The shape as it's seen, with what it was made as for what goes by that: its paints, and lines of changing width.
const shapeSeen = (shape) => {
	const seen = seenOf(shape), { dots, stroke } = shape, { zoom } = seen;
	return !seen.isMoved ? shape : { ...shape, ...movedBy(seen, shape), made: shape, seen, dots: { ...dots, size: dots.size * zoom },
		stroke: { ...stroke, width: stroke.width * zoom, dashLength: stroke.dashLength * zoom, dashGap: stroke.dashGap * zoom } };
};
const full = (c) => (c.length === 7 ? `${c}ff` : c);
// The same cutting of curves as scene.c: to within 0.05 of where they lie.
const flat = ([ax, ay], [bx, by], [cx, cy], [dx, dy]) => {
	const bend = Math.max(Math.hypot(ax - 2 * bx + cx, ay - 2 * by + cy), Math.hypot(bx - 2 * cx + dx, by - 2 * cy + dy));
	const n = Math.max(Math.ceil(Math.sqrt((bend * 0.75) / 0.05)), 1);
	return Array.from({ length: n }, (_, i) => {
		const t = i / n, u = 1 - t;
		const mix = (a, b, c, d) => u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d;
		return [mix(ax, bx, cx, dx), mix(ay, by, cy, dy)];
	});
};
const partsOf = ({ points, edges }) => {
	const at = new Map(points.map((p) => [p.id, [p.x, p.y]]));
	return edges.filter((edge) => !edge.isHidden).map((edge) => {
		const [a, b] = [at.get(edge.a), at.get(edge.b)];
		const [out, into] = [edge.handleA, edge.handleB];
		return { edge, to: b, spots: out || into
			? flat(a, [a[0] + (out?.[0] ?? 0), a[1] + (out?.[1] ?? 0)], [b[0] + (into?.[0] ?? 0), b[1] + (into?.[1] ?? 0)], b)
			: [a] };
	});
};
// A paint of its own: where it starts and ends, or its middle and reach, and its stops, in order as a canvas takes them.
const paintOf = (shape, paint) => {
	const { kind, x1, y1, x2, y2, cx, cy, r, angle, stops } = resolvePaint(paint, localBoundsOf(shape.made ?? shape), 0);
	const { place, way, zoom } = shape.seen ?? { place: (at) => at, way: (by) => by, zoom: 1 };
	// One that goes round says which way its first color lies.
	const [ahead, down] = kind === "conic" ? way([Math.cos(angle), Math.sin(angle)]) : [];
	const reach = kind === "conic" ? Math.atan2(down, ahead) : r * zoom;
	return [kind, ...(kind === "linear" ? [...place([x1, y1]), ...place([x2, y2])] : [...place([cx, cy]), reach]), ...[...stops].sort((a, b) => a.offset - b.offset).flatMap((stop) => [stop.offset, full(stop.color)])];
};
// Truchet's lines and the like go by an angle alone, over the whole box, with their colors evenly along it.
const isRamp = ({ kind, gradientLine, stops }) => kind === "linear" && !gradientLine &&
	stops.every((stop, i) => Math.abs(stop.offset - i / (stops.length - 1)) < 1e-9);
const outlinesOf = (shape) => {
	const outlines = [];
	let end = null;
	for (const { edge, spots } of partsOf(shape)) {
		if (edge.a !== end) outlines.push([]);
		outlines.at(-1).push(...spots);
		end = edge.b;
	}
	return outlines;
};
// A sun with nearer ones cut out of it has its sides in any order and either way round: strung together
// again, as Skifte has them.
const isCutSun = ({ name }) => /^Sun or moon \d/.test(name);
// So has the ground under a Guilloche's ribbon, whose two sides are joined at their ends.
const isRibbon = ({ name }) => /^Ribbon( \d+)? ground$/.test(name);
const ringsOf = (shape) => {
	const left = partsOf(shape), rings = [];
	while (left.length > 0) {
		const [first] = left.splice(0, 1);
		const ring = [...first.spots];
		for (let end = first.edge.b; end !== first.edge.a; ) {
			const at = left.findIndex(({ edge }) => edge.a === end || edge.b === end);
			if (at < 0) throw new Error("a sun that isn't closed");
			const [{ edge, spots, to }] = left.splice(at, 1);
			ring.push(...(edge.a === end ? spots : [...spots.slice(1), to].reverse()));
			end = edge.a === end ? edge.b : edge.a;
		}
		rings.push(ring);
	}
	return rings;
};
// Land is closed by sides without a line, and what's drawn across it encloses nothing.
const filledOf = (shape) => isCutSun(shape) || isRibbon(shape) ? ringsOf(shape) :
	outlinesOf({ ...shape, edges: shape.edges.map((edge) => ({ ...edge, isHidden: false })) }).filter((outline) => outline.length > 1);
// Sums over sides, which don't depend on their order or on which way they run.
const sums = (sides) => sides.reduce(([length, x, y], [a, b]) => {
	const l = Math.hypot(b[0] - a[0], b[1] - a[1]);
	return [length + l, x + (l * (a[0] + b[0])) / 2000, y + (l * (a[1] + b[1])) / 2000];
}, [0, 0, 0]);
// Specks of a colour: how many, and sums of their places, widths and lengths.
const specksOf = ({ points, edges, stroke }) => {
	const at = new Map(points.map((p) => [p.id, p]));
	return [...Map.groupBy(edges, (edge) => edge.color)].map(([color, some]) => {
		const sum = (of) => some.reduce((all, edge) => all + of(at.get(edge.a), at.get(edge.b), edge), 0);
		return ["specks", full(color), stroke.cap, some.length, sum((a) => a.x) / 1000, sum((a) => a.y) / 1000,
			sum((a, b, edge) => edge.width), sum((a, b) => Math.hypot(b.x - a.x, b.y - a.y))];
	});
};
const areaOf = (o) => o.reduce((s, a, i) => s + a[0] * o[(i + 1) % o.length][1] - o[(i + 1) % o.length][0] * a[1], 0) / 2;
const blendOf = ({ blend }) => ["add", "multiply", "screen"].includes(blend) ? [blend] : [];
// A line whose points say how wide it is there: for each of its colours the outlines Linjal fills, and then what's
// as wide all along as a line.
const taperingOf = (seenShape) => {
	const shape = seenShape.made ?? seenShape, { place, zoom } = seenShape.seen ?? { place: (at) => at, zoom: 1 };
	const { stroke, opacity } = shape, index = indexShape(shape), lines = [];
	for (const edges of Map.groupBy(shape.edges, (edge) => edge.color).values()) {
		// In one color, or a paint of its own.
		const color = edges[0].color || stroke.paint.kind === "solid" ? [full(edges[0].color ?? stroke.paint.color)] : paintOf(seenShape, stroke.paint), chains = chainsOf(edges, index);
		const outlines = profiledPolygons(chains.filter((chain) => chain.shares), { width: stroke.width, stops: [], cap: stroke.cap, join: stroke.join },
			stroke.dashLength > 0 ? { length: stroke.dashLength, gap: stroke.dashGap || stroke.dashLength, offset: stroke.dashOffset } : null).map((outline) => outline.map(place));
		const even = chains.filter((chain) => !chain.shares);
		if (outlines.length) {
			lines.push([...blendOf(shape), "fill", ...color, opacity, outlines.length, outlines.flat().length, outlines.filter((o) => areaOf(o) < 0).length,
				outlines.reduce((s, o) => s + Math.abs(areaOf(o)), 0), ...sums(outlines.flatMap((o) => o.map((a, i) => [a, o[(i + 1) % o.length]])))]);
		}
		if (even.length) {
			lines.push([...blendOf(shape), "line", opacity, stroke.width * zoom, stroke.cap, stroke.dashLength * zoom, stroke.dashGap * zoom, 0, ...color, ...sums(even.flatMap(({ curves }) =>
				curves.map((curve) => curve.map(place)).flatMap((curve) => {
					const isStraight = String(curve[0]) === String(curve[1]) && String(curve[2]) === String(curve[3]);
					const spots = isStraight ? [curve[0]] : flat(...curve);
					return spots.map((a, i) => [a, spots[i + 1] ?? curve[3]]);
				})))]);
		}
	}
	return lines;
};
// A cropped mosaic's cells together, whatever colours they have, and then their lines.
export const croppedMeshLines = ([, mesh], w, h) => {
	const cells = outlinesOf(movedBy(seenOf(mesh), APART.get(mesh.edges[0].id)));
	return [["cells", cells.length, cells.flat().length, cells.reduce((s, o) => s + Math.abs(areaOf(o)), 0),
		...sums(cells.flatMap((o) => o.map((a, i) => [a, o[(i + 1) % o.length]])))], ...linesOf([{ ...mesh, fill: null }], w, h)];
};
// How much of a square as large as itself a character inks, in hundredths: what tells one from another. Drawn large, so its
// curves are cut finely.
const inkOf = ({ character, isBold, face }) => {
	let sum = 0, at = [0, 0];
	const to = (spot) => { sum += at[0] * spot[1] - spot[0] * at[1]; at = spot; };
	let start = at;
	for (const [letter, ...units] of characterPath(characterMark(character, isBold, face))) {
		const n = units.map((one) => one * 1000);
		if (letter === "O") sum += 2 * Math.PI * n[2] * n[2];
		else if (letter === "M") to(start), (start = at = n);
		else if (letter === "L") to(n);
		else if (letter === "C") for (const spot of [...flat(at, [n[0], n[1]], [n[2], n[3]], [n[4], n[5]]).slice(1), [n[4], n[5]]]) to(spot);
	}
	to(start);
	return Math.abs(sum) * 50 / 1e6;
};
// A marbled sheet: how many steps it's taken back through and sums of their numbers, how its ink lies, and its colors on the whole.
const inkOfSheet = (paint, w, h) => {
	const { numbers, count } = packInk(paint), sheet = sheetOf(paint), read = inkReader(paint, 1);
	const sums = Array.from({ length: 8 }, (_, k) => {
		let sum = 0;
		for (let i = 0; i < count; i++) sum += numbers[i * 8 + k] * ((i % 7) + 1);
		return sum;
	});
	const mean = [0, 0, 0];
	for (let i = 0; i < 1024; i++) read(((i % 32) + 0.5) * w / 32, (Math.floor(i / 32) + 0.5) * h / 32).slice(0, 3).forEach((one, k) => { mean[k] += one / 1024; });
	return ["ink", count, ...sums, ...sheet.half, ...sheet.folds, ...sheet.slices, sheet.bleed, ...sheet.rim, ...sheet.relief, ...sheet.light, sheet.thinning,
		...sheet.uneven, sheet.seed, ...mean];
};
// What's left of an outline in the picture.
const inBox = (outline, w, h) => [[0, 0, 1], [0, w, -1], [1, 0, 1], [1, h, -1]].reduce((left, [axis, at, way]) => left.flatMap((a, i) => {
	const b = left[(i + 1) % left.length], [here, there] = [(a[axis] - at) * way, (b[axis] - at) * way];
	const t = here / (here - there), middle = [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
	return [...(here >= 0 ? [a] : []), ...(here >= 0 !== there >= 0 ? [middle] : [])];
}), outline);
// A picture cut into areas: how much each color has of it, and where that lies on the whole.
const areasOf = (shape, w, h) => {
	const index = indexShape(shape), all = new Map();
	for (const surface of freshTopologyOf(shape).surfaces) {
		const color = full((shape.surfaces[surface.key] ?? shape.fill).color), held = all.get(color) ?? [0, 0, 0];
		all.set(color, held);
		polygonsOfSurface(surface, index).forEach((polygon, k) => {
			const outline = inBox(polygon, w, h), sum = [0, 0, 0];
			outline.forEach((a, i) => {
				const b = outline[(i + 1) % outline.length], cross = a[0] * b[1] - b[0] * a[1];
				[cross / 2, (cross * (a[0] + b[0])) / 6, (cross * (a[1] + b[1])) / 6].forEach((one, n) => { sum[n] += one; });
			});
			const way = Math.sign(sum[0]) * (k ? -1 : 1);
			sum.forEach((one, n) => { held[n] += one * way; });
		});
	}
	return ["areas", ...[...all].filter(([, [area]]) => area > 0).sort(([a], [b]) => (a < b ? -1 : 1))
		.flatMap(([color, [area, x, y]]) => [color, ...[area, x / w, y / h].map((one) => (one / w / h).toFixed(6))])];
};
export const linesOf = (all, w, h) => {
	// What cuts a crop off draws nothing, and nor does what petals that reach past the picture are cut off by.
	const shapes = (all[0]?.name === "Margin edge" ? all.slice(1) : all).filter(({ name }) => name !== "Mask");
	const lines = [], isWoven = shapes[1]?.name === "Edge";
	for (const made of shapes) {
		const shape = shapeSeen(made);
		if (shape.isHidden) continue;
		// Op art keeps its colors that nothing is in, so that none comes and goes as it moves.
		if (/^(Ink|Accent)( |$)/.test(shape.name) && shape.edges.length === 0) continue;
		// So does Botanical, whose leaves and flowers have yet to grow.
		if (/^(Stems|Leaves|Flowers|Berries|Tendrils|Shadow)$/.test(shape.name) && shape.edges.length === 0) continue;
		const { fill, stroke, opacity, dots, glow } = shape;
		// And ASCII, whose characters come and go.
		if (dots.enabled && shape.points.length === 0 && /^(Characters|Backlight) /.test(shape.name)) continue;
		// And Readouts and Figures, that may have nothing to draw in one of their colors.
		if (shape.points.length === 0 && /^(Lines|Dots|Type .|Card|Sector|Swept area|Body|Middle|Seam|Opening|Moons|Tonight's|Glass|Bob|Pointer|Peak|Peak's middle|Blocks|Gap|Plate|Slat|Ring|Band|Edge|Tops|Tiles|Folds|Letter|Word|Part|Chip|Hole|Shadow|Lines|Rays|Arms|(Tops|Tiles|Folds|Lines|Rays|Arms|Blades) in the accent)$/.test(shape.name)) continue;
		// And Coral, that may have none of a color.
		if (shape.points.length === 0 && /^((Coral|Age \d+)(, color \d+)?|Bristles)$/.test(shape.name)) continue;
		// And Turing, whose inks may have no island.
		if (shape.points.length === 0 && /^((Ink|Layer \d+)(, color \d+)?|Middles|Dots \d+)$/.test(shape.name)) continue;
		// And Metro, whose trains may all be past the picture, and its marks.
		if (shape.points.length === 0 && /^((Line|Train|Over) \d+( inside)?|Zone|River|Shadow|Stations?|End|Interchange( link)?)$/.test(shape.name)) continue;
		// And Map, that may have none of what's in one of its inks. What its sheet is cut off by draws nothing either.
		if (shape.points.length === 0 && /^(Area|Height|Light|Water|Woods|Rain|Bed|Trees|Houses|Tops|Towns|Built up|Cloud|Mare|Open|Thicket|Front|Sheet|Travelers)$/.test(shape.name)) continue;
		// And Flux, whose lines may all lie outside what they're seen through.
		if (shape.edges.length === 0 && /^Light #/.test(shape.name)) continue;
		// And Folded, whose panels may stand outside the picture.
		if (shape.points.length === 0 && /^(Paper|Tint|Lines|Dots)( \d+( [a-z])?)?$/.test(shape.name)) continue;
		if (glow.enabled) lines.push(["glow", glow.radius, glow.strength]);
		if (dots.enabled) {
			lines.push(["dots", full(dots.color), dots.shape, dots.size, ...(dots.shape === "pill" ? [dots.stretch, shape.blend] : dots.shape === "square" && dots.stretch !== undefined ? [dots.stretch] : []), shape.points.length,
				...["x", "y"].map((k) => shape.points.reduce((sum, p, i) => sum + p[k] * ((i % 7) + 1), 0) / 1000), ...(dots.shape === "character" ? [inkOf(dots)] : [])]);
			continue;
		}
		if (shape.edges[0]?.color && shape.name === "Specks") {
			lines.push(...specksOf(shape));
			continue;
		}
		if (stroke.enabled && shape.points.some((point) => point.widthShare !== undefined)) {
			lines.push(...taperingOf(shape));
			continue;
		}
		// Of Sashiko's stitches any can be a dot with a width of its own, not only the first.
		const hasDots = /^(Thread|Fine thread) /.test(shape.name) && shape.edges.some((edge) => edge.width);
		if (shape.edges[0]?.color || shape.edges[0]?.width || hasDots ||
			(isWoven && shape.edges.some((edge) => edge.color || edge.width))) {
			// A colour and width of their own: as many lines, the coolest first. A weave's first is always the shape's own.
			const styles = Map.groupBy(shape.edges, (edge) => `${edge.color}|${edge.width}`);
			for (const edges of styles.values()) {
				const sides = partsOf({ points: shape.points, edges }).flatMap(({ spots, to }) => spots.map((a, i) => [a, spots[i + 1] ?? to]));
				lines.push(["line", opacity, edges[0].width ?? stroke.width, stroke.cap, stroke.dashLength, stroke.dashGap, 0,
					...(edges[0].color ? [full(edges[0].color)] : stroke.paint.kind === "solid" ? [full(stroke.paint.color)] : paintOf(shape, stroke.paint)), ...sums(sides)]);
			}
			continue;
		}
		if (fill?.kind === "radial" && shape.name.startsWith("Patch ")) {
			const { place, zoom } = shape.seen ?? { place: (at) => at, zoom: 1 };
			lines.push(["radial", fill.stops[0].color.slice(0, 7) + "ff", ...place([fill.gradientCenter[0] * w,
				fill.gradientCenter[1] * h]), fill.gradientRadius * Math.max(w, h) * zoom]);
			continue;
		}
		const blended = blendOf(shape);
		if (fill && shape.name === "Mid-century") lines.push(areasOf(shape, w, h));
		else if (fill?.kind === "marbled") lines.push(inkOfSheet(fill, w, h));
		else if (fill?.kind === "grain") {
			lines.push([...blended, "grain", full(fill.color), fill.grainStrength, fill.grainSize]);
		} else if (fill) {
			const apart = /^Halves \d/.test(shape.name) ? undefined : APART.get(shape.edges[0]?.id), outlines = filledOf(apart ? (shape.seen ? movedBy(shape.seen, apart) : apart) : shape), all = outlines.flat();
			lines.push([...blended, "fill", ...(fill.kind === "solid" ? [full(fill.color)] : paintOf(shape, fill)), opacity, outlines.length, all.length,
				Object.values(shape.surfaces).filter((one) => one === null).length,
				outlines.reduce((s, o) => s + Math.abs(areaOf(o)), 0),
				...sums(outlines.flatMap((o) => o.map((a, i) => [a, o[(i + 1) % o.length]])))]);
		}
		if (stroke.enabled) {
			const sides = partsOf(shape).flatMap(({ spots, to }) => spots.map((a, i) => [a, spots[i + 1] ?? to]));
			lines.push([...blended, "line", opacity, stroke.width, stroke.cap, stroke.dashLength, stroke.dashGap || (shape.name === "Lines" ? stroke.dashLength : 0),
				stroke.widthProfile.length, ...(stroke.paint.kind !== "solid" && (shape.seen || !isRamp(stroke.paint)) ? paintOf(shape, stroke.paint) : stroke.paint.kind === "linear"
					? [stroke.paint.gradientAngle, ...stroke.paint.stops.map((stop) => full(stop.color))] : [full(stroke.paint.color)]),
				...sums(sides)]);
		}
	}
	return lines;
};
