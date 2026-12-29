import { MESHES } from "../src/doc/patterns/makePattern.ts";
import { randomPattern } from "../src/doc/patterns/random.ts";
const areaOf = (cell) => Math.abs(cell.reduce((sum, a, i) => {
	const b = cell[(i + 1) % cell.length];
	return sum + a[0] * b[1] - b[0] * a[1];
}, 0)) / 2;
for (const kind of Object.keys(MESHES)) {
	for (const [w, h] of [[1920, 1080], [1080, 1920]]) {
		for (let seed = 1; seed <= 10; seed++) {
			const { cells, tilesOf, shades } = MESHES[kind]({ ...randomPattern(seed, kind), box: { minX: 0, minY: 0, maxX: w, maxY: h } });
			const sum = (of) => cells.reduce((total, cell) => total + of(cell), 0);
			console.log(kind, w, h, seed, cells.length, sum((c) => c.reduce((s, p) => s + p[0], 0)),
				sum((c) => c.reduce((s, p) => s + p[1], 0)), sum(areaOf));
			// Who has which colour, in one number for each count of colours.
			console.log("tiles", ...[2, 3, 4, 5].map((n) => {
				const tiles = tilesOf?.(n);
				return tiles ? tiles.reduce((s, tile, i) => s + (tile % n) * ((i % 97) + 1), 0) : "none";
			}), shades ? shades.reduce((s, shade, i) => s + shade * ((i % 97) + 1), 0) : "none");
			cells.forEach((cell, i) => {
				if (i < 8 || i >= cells.length - 8) console.log(i, cell.length, ...cell.flat());
			});
		}
	}
}
