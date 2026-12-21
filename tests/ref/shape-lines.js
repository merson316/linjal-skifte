// A drawing as lines of numbers, the same as tools/dump.c prints for a scene of Skifte's.
import { APART } from "../src/doc/patternParts.ts";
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
export const linesOf = (shapes, w, h) => {
	const lines = [];
	for (const shape of shapes) {
		const { fill, stroke, opacity, dots, glow } = shape;
		if (glow.enabled) lines.push(["glow", glow.radius, glow.strength]);
		if (dots.enabled) {
			lines.push(["dots", full(dots.color), dots.shape, dots.size, shape.points.length,
				...["x", "y"].map((k) => shape.points.reduce((sum, p, i) => sum + p[k] * ((i % 7) + 1), 0) / 1000)]);
			continue;
		}
		if (shape.edges[0]?.color && shape.name === "Specks") {
			lines.push(...specksOf(shape));
			continue;
		}
		if (shape.edges[0]?.color) {
			// A colour and width of their own: as many lines, the coolest first.
			const styles = Map.groupBy(shape.edges, (edge) => `${edge.color}|${edge.width}`);
			for (const edges of styles.values()) {
				const sides = partsOf({ points: shape.points, edges }).map(({ spots: [a], to }) => [a, to]);
				lines.push(["line", opacity, edges[0].width, stroke.cap, stroke.dashLength, stroke.dashGap, 0,
					full(edges[0].color), ...sums(sides)]);
			}
			continue;
		}
		if (fill?.kind === "radial") {
			lines.push(["radial", fill.stops[0].color.slice(0, 7) + "ff", fill.gradientCenter[0] * w,
				fill.gradientCenter[1] * h, fill.gradientRadius * Math.max(w, h)]);
			continue;
		}
		if (fill) {
			const outlines = outlinesOf(APART.get(shape.edges[0]?.id) ?? shape), all = outlines.flat();
			lines.push(["fill", full(fill.color), opacity, outlines.length, all.length,
				Object.values(shape.surfaces).filter((one) => one === null).length,
				outlines.reduce((s, o) => s + Math.abs(areaOf(o)), 0),
				...sums(outlines.flatMap((o) => o.map((a, i) => [a, o[(i + 1) % o.length]])))]);
		}
		if (stroke.enabled) {
			const sides = partsOf(shape).flatMap(({ spots, to }) => spots.map((a, i) => [a, spots[i + 1] ?? to]));
			lines.push(["line", opacity, stroke.width, stroke.cap, stroke.dashLength, stroke.dashGap,
				stroke.widthProfile.length, ...(stroke.paint.kind === "linear"
					? [stroke.paint.gradientAngle, ...stroke.paint.stops.map((stop) => full(stop.color))] : [full(stroke.paint.color)]),
				...sums(sides)]);
		}
	}
	return lines;
};
