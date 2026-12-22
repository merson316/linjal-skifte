// Writes src/core/lettering.c from the letters that Linjal has as outlines:
// node tools/make_lettering.mjs (after tests/ref/setup.sh)
import { writeFileSync } from "node:fs";
import { LETTERING } from "../reference/linjal/src/doc/starters/lettering.ts";
const wanted = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-./";
let text = "/* Written by tools/make_lettering.mjs from Linjal's starters/lettering.ts: don't edit by hand. */\n";
text += '#include "lettering.h"\n\nconst Font FONTS[FONT_COUNT] = {\n';
for (const font of ["poster", "grotesk", "mono"]) {
	const { capHeight, glyphs } = LETTERING[font];
	text += `\t[FONT_${font.toUpperCase()}] = {${capHeight}, {\n`;
	for (const letter of wanted) text += `\t\t['${letter}' - FIRST_LETTER] = {${glyphs[letter].advance}, "${glyphs[letter].d}"},\n`;
	text += "\t}},\n";
}
writeFileSync(new URL("../src/core/lettering.c", import.meta.url), `${text}};\n`);
