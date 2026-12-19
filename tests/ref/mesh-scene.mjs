import { facetColorsOf } from "../src/doc/facets.ts";
import { chainsOf } from "../src/doc/displayList.ts";
import { colorOfGradientAt } from "../src/doc/paint.ts";
import { makePattern, randomPattern } from "../src/doc/patterns-open.ts";
import { freshTopologyOf, indexShape, polygonsOfSurface } from "../src/doc/topology.ts";
import { hashToUnit, seededRandom } from "../src/lib/math.ts";
const full = (c) => (c.length === 7 ? `${c}ff` : c);
const box = { minX: 0, minY: 0, maxX: 1920, maxY: 1080 };
const areaOf = (cell) => Math.abs(cell.reduce((sum, a, i) => {
	const b = cell[(i + 1) % cell.length];
	return sum + a[0] * b[1] - b[0] * a[1];
}, 0)) / 2;
const looks = [["gradient", "linear"], ["gradient", "radial"], ["gradient", "conic"],
	["gradient", "spiral"], ["palette", "linear"], ["facets", "linear"]];
for (const kind of ["triangles", "shards", "splinters", "squares", "hexagons", "stripes", "rays"]) {
	for (const [coloring, gradientShape] of looks) {
		for (const seed of [3, 4, 5]) {
			const p = { ...randomPattern(seed), kind, coloring, gradientShape, hasLines: true };
			const shape = makePattern({ ...p, box }).shapes[0];
			const topology = freshTopologyOf(shape);
			const index = indexShape(shape, topology);
			// Keys of our own in place of the random ones, so a seed is always the same picture.
			const next = seededRandom(p.seed * 6007 + 29);
			const surfaces = topology.surfaces.map((surface) => ({ ...surface, key: String(Math.floor(next() * 4294967296)) }));
			const facets = coloring === "facets"
				? facetColorsOf(shape.fill.color, surfaces, index, box, shape.facets) : null;
			const chains = chainsOf(shape.edges, index);
			console.log(kind, coloring, gradientShape, seed, surfaces.length, chains.length,
				shape.stroke.width, full(shape.stroke.paint.color), shape.stroke.cap,
				shape.stroke.dashLength, shape.stroke.dashGap);
			const step = Math.ceil(surfaces.length / 50);
			surfaces.forEach((surface, i) => {
				if (i % step) return;
				const [outline] = polygonsOfSurface(surface, index);
				const at = [0, 1].map((k) => outline.reduce((sum, c) => sum + c[k] / outline.length, 0));
				const color = facets ? facets.get(surface.key)
					: coloring === "palette" ? shape.surfaces[topology.surfaces[i].key].color
					: colorOfGradientAt(shape.fill, box, at, 0,
						(hashToUnit(surface.key) - 0.5) * shape.fill.perSurface.variation);
				console.log(i, outline.length, ...at, areaOf(outline), full(color));
			});
			const skip = Math.ceil(chains.length / 20);
			chains.forEach(({ curves, isClosed }, i) => {
				if (i % skip) return;
				const length = curves.reduce((sum, c) => sum + Math.hypot(c[3][0] - c[0][0], c[3][1] - c[0][1]), 0);
				console.log("line", i, curves.length, Number(isClosed), length, ...curves[0][0], ...curves.at(-1)[3]);
			});
		}
	}
}
