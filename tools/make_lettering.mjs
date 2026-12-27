// Writes src/core/lettering.c from the letters that Linjal has as outlines:
// node tools/make_lettering.mjs (after tests/ref/setup.sh)
import { writeFileSync } from "node:fs";
import { LETTERING } from "../reference/linjal/src/doc/starters/lettering.ts";
// The plain one is only for the words of Figures.
const wanted = (font) => (font === "plain" ? "ABCDEFGHIKLMNOPQRSTUVWXYZ" : "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-./");
const tenths = (number) => {
	const tens = Math.round(number * 10);
	if (tens / 10 !== Number(number)) throw new Error(`${number} is finer than a tenth`);
	return tens;
};
const steps = [];
const add = (number, way) => {
	const folded = number < 0 ? -number * 2 - 1 : number * 2;
	let left = way === undefined ? folded : folded * 4 + way;
	for (; left > 127; left >>= 7) steps.push((left & 127) | 128);
	steps.push(left);
};
let text = "/* Written by tools/make_lettering.mjs from Linjal's starters/lettering.ts: don't edit by hand. */\n";
text += '#include "lettering.h"\n\nconst Font FONTS[FONT_COUNT] = {\n';
for (const font of ["poster", "grotesk", "mono", "plain"]) {
	const { capHeight, glyphs } = LETTERING[font];
	text += `\t[FONT_${font.toUpperCase()}] = {${tenths(capHeight)}, {\n`;
	for (const letter of wanted(font)) {
		text += `\t\t['${letter}' - FIRST_LETTER] = {${tenths(glyphs[letter].advance)}, ${steps.length}},\n`;
		let at = [0, 0];
		for (const [, command, rest] of glyphs[letter].d.matchAll(/([A-Z])([^A-Z]*)/g)) {
			const numbers = (rest.match(/-?(\d+\.?\d*|\.\d+)/g) ?? []).map(tenths);
			if (numbers.length !== { M: 2, L: 2, Q: 4 }[command]) throw new Error(`${command}${rest} is not M, L or Q`);
			for (let i = 0; i < numbers.length; i += 2) {
				add(numbers[i] - at[0], { M: 1, L: 2, Q: 3 }[command]);
				add(numbers[i + 1] - at[1]);
				at = [numbers[i], numbers[i + 1]];
			}
		}
		steps.push(0);
	}
	text += "\t}},\n";
}
if (steps.length > 65535) throw new Error("too many steps for 16 bits");
text += "};\n\nconst uint8_t LETTER_STEPS[] = {\n";
for (let i = 0; i < steps.length; i += 30) text += `\t${steps.slice(i, i + 30).join(", ")},\n`;
text += "};\n";
writeFileSync(new URL("../src/core/lettering.c", import.meta.url), text);
