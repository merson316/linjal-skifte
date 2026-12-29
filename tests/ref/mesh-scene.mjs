import { chainsOf } from "../src/doc/display/outlines.ts";
import { freshTopologyOf, surfaceKeyOf } from "../src/doc/geometry/topology/findSurfaces.ts";
import { indexShape, polygonsOfSurface } from "../src/doc/geometry/topology/shapeIndex.ts";
import { facetColorsOf } from "../src/doc/look/facets.ts";
import { colorOfGradientAt } from "../src/doc/look/paint/gradients.ts";
import { makePattern, MESHES } from "../src/doc/patterns/makePattern.ts";
import { randomPattern } from "../src/doc/patterns/random.ts";
import { APART } from "../src/doc/patterns/shared/apart.ts";
import { hashToUnit, seededRandom } from "../src/lib/math.ts";
const full = (c) => (c.length === 7 ? `${c}ff` : c);
const box = { minX: 0, minY: 0, maxX: 1920, maxY: 1080 };
const areaOf = (cell) => Math.abs(cell.reduce((sum, a, i) => {
	const b = cell[(i + 1) % cell.length];
	return sum + a[0] * b[1] - b[0] * a[1];
}, 0)) / 2;
const looks = [["gradient", "linear"], ["gradient", "radial"], ["gradient", "conic"],
	["gradient", "spiral"], ["palette", "linear"], ["tiled", "linear"], ["facets", "linear"],
	// With uneven shares, which a seed seldom gives.
	["gradient", "linear", true], ["gradient", "conic", true], ["palette", "linear", true], ["tiled", "linear", true]];
const sharing = ["triangles", "chevrons", "stripes", "rays"];
for (const kind of Object.keys(MESHES)) {
	for (const [coloring, gradientShape, shares] of looks) {
		if (shares && !sharing.includes(kind)) continue;
		for (const seed of [3, 4, 5, 7]) {
			const p = { ...randomPattern(seed, kind), coloring, gradientShape, hasLines: true };
			if (shares) p.colorShares = p.colors.map((_, i) => [5, 1, 3, 1, 1][i]);
			const shape = makePattern({ ...p, box }).shapes[0];
			const topology = freshTopologyOf(shape);
			const index = indexShape(shape, topology);
			// Keys of our own in place of the random ones, so a seed is always the same picture.
			const next = seededRandom(p.seed * 6007 + 29);
			const found = new Map(topology.surfaces.map((surface) => [surface.key, surface]));
			const cells = APART.get(shape.edges[0].id).cells.map((ids) => {
				const key = surfaceKeyOf(ids);
				return { ...found.get(key), was: key, key: String(Math.floor(next() * 4294967296)) };
			});
			const facets = coloring === "facets"
				? facetColorsOf(shape.fill.color, cells.filter((cell) => cell.boundary), index, box, shape.facets) : null;
			const chains = chainsOf(shape.edges, index);
			console.log(kind, coloring, gradientShape, seed, cells.length, chains.length,
				shape.stroke.width, full(shape.stroke.paint.color), shape.stroke.cap,
				shape.stroke.dashLength, shape.stroke.dashGap);
			const step = Math.ceil(cells.length / 40);
			cells.forEach((surface, i) => {
				if (i % step) return;
				// Where corners stray past one another, a few of Linjal's cells aren't surfaces.
				if (!surface.boundary) return console.log(i, "none");
				const [outline] = polygonsOfSurface(surface, index);
				const at = [0, 1].map((k) => outline.reduce((sum, c) => sum + c[k] / outline.length, 0));
				const color = facets ? facets.get(surface.key) : shape.surfaces[surface.was]?.color ??
					colorOfGradientAt(shape.fill, box, at, 0,
						(hashToUnit(surface.key) - 0.5) * shape.fill.perSurface.variation);
				console.log(i, outline.length, ...at, areaOf(outline), full(color));
			});
			console.log("line", ...chains.reduce(([n, length], { curves }) => [n + curves.length,
				curves.reduce((sum, c) => sum + Math.hypot(c[3][0] - c[0][0], c[3][1] - c[0][1]), length)], [0, 0]));
		}
	}
}
