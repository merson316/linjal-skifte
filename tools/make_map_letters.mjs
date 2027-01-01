// Writes src/core/map_letters.c, the letters that maps are lettered with, from Linjal's letterOutlines.ts:
// node tools/make_map_letters.mjs (after tests/ref/setup.sh)
import { writeFileSync } from "node:fs";
import { LETTER_OUTLINES } from "../reference/linjal/src/doc/text/letterOutlines.ts";
import { read, whole } from "./letter_steps.mjs";
// Only those that a map's words are made of, and after them those that only Metro's are, which has one face.
const mapped = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghiklmnorstuvwy0123456789.-()", wanted = `${mapped}pqz`;
const steps = [], widths = [];
for (const face of ["plain", "serif", "italic"]) {
	widths.push([...wanted].map((letter) => Math.round(LETTER_OUTLINES[face][letter].wide * 10)));
	for (const letter of face === "plain" ? wanted : mapped) {
		// In steps of 0.003 of the em: no larger than a tenth of a pixel in the largest type there is, and a fifth smaller.
		const points = read(LETTER_OUTLINES[face][letter].d).map(({ way, to }) => ({ way, to: to.map((one) => Math.round(one / 3)) }));
		if (points.length > 128) throw new Error(`${letter} has ${points.length} steps`);
		whole(points, steps);
		steps.push(0);
	}
}
let text = "/* Written by tools/make_map_letters.mjs from Linjal's letterOutlines.ts: don't edit by hand. */\n#include \"scene_parts.h\"\n\n";
text += `const char MAP_LETTERS[] = ${JSON.stringify(wanted)};\n\nconst uint16_t MAP_WIDTHS[3][${wanted.length}] = {\n`;
for (const row of widths) text += `\t{${row.join(", ")}},\n`;
text += "};\n\nconst uint8_t MAP_STEPS[] = {\n";
for (let i = 0; i < steps.length; i += 30) text += `\t${steps.slice(i, i + 30).join(", ")},\n`;
writeFileSync(new URL("../src/core/map_letters.c", import.meta.url), text + "};\n");
console.log(steps.length, "bytes");
