// Writes src/core/ascii_letters.c from the characters that Linjal types its ASCII and Readouts with:
// node tools/make_ascii_letters.mjs (after tests/ref/setup.sh)
import { writeFileSync } from "node:fs";
import { CHARACTER_OUTLINES } from "../reference/linjal/src/doc/text/characterOutlines.ts";
import { folded, push, read, whole } from "./letter_steps.mjs";
const wanted = ".:-=+*ox#%@;/<{$&1742356908ilrcvnakSGRNWX'()[]}|\\" +
	// And what Readouts says besides, ~ for a degree sign and ^ for a times sign, the rest of Circuit board's codes, and Map's words.
	"ABCDEFHIKLMOPTUVY~^JZQbdefghmtuwy";
const steps = [];
for (const letter of wanted) {
	const [bold, thin] = ["bold", "regular"].map((weight) => read(CHARACTER_OUTLINES[weight][{ "~": "°", "^": "×" }[letter] ?? letter].d));
	whole(bold, steps);
	if (bold.map((one) => one.way).join() === thin.map((one) => one.way).join()) {
		steps.push(0);
		let was = [0, 0];
		thin.forEach(({ to }, i) => {
			const off = [to[0] - bold[i].to[0], to[1] - bold[i].to[1]];
			push(folded(off[0] - was[0]), steps);
			push(folded(off[1] - was[1]), steps);
			was = off;
		});
	} else {
		steps.push(4);
		whole(thin, steps);
		steps.push(0);
	}
}
let text = "/* Written by tools/make_ascii_letters.mjs from Linjal's characterOutlines.ts: don't edit by hand. */\n#include \"ascii.h\"\n\n";
text += `const char ASCII_TYPED[] = ${JSON.stringify(wanted)};\n\nconst uint8_t ASCII_STEPS[] = {\n`;
for (let i = 0; i < steps.length; i += 30) text += `\t${steps.slice(i, i + 30).join(", ")},\n`;
text += "};\n";
writeFileSync(new URL("../src/core/ascii_letters.c", import.meta.url), text);
console.log(steps.length, "bytes");
