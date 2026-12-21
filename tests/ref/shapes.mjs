import { makePattern, PATTERN_KINDS, randomPattern, takesOutlines } from "../src/doc/patterns.ts";
import { linesOf } from "./shape-lines.js";
for (const { id: kind, family } of PATTERN_KINDS) {
	if (family === "mesh") continue;
	for (const [w, h] of [[1920, 1080], [1080, 1920]]) {
		for (let seed = 1; seed <= 12; seed++) {
			const p = randomPattern(seed, kind);
			if (takesOutlines(p)) p.hasLines = seed % 3 === 0;
			const { shapes } = makePattern({ ...p, box: { minX: 0, minY: 0, maxX: w, maxY: h } });
			const lines = linesOf(shapes, w, h);
			console.log(kind, w, h, seed, lines.length);
			lines.forEach((line, i) => {
				if (i < 16 || i >= lines.length - 6) console.log(...line);
			});
		}
	}
}
