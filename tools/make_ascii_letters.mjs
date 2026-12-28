// Writes src/core/ascii_letters.c from the characters that Linjal types its ASCII and Readouts with:
// node tools/make_ascii_letters.mjs (after tests/ref/setup.sh)
import { writeFileSync } from "node:fs";
import { CHARACTER_OUTLINES } from "../reference/linjal/src/doc/characterOutlines.ts";
const wanted = ".:-=+*ox#%@;/<{$&1742356908ilrcvnakSGRNWX'()[]}|\\" +
	// And what Readouts says besides, ~ for a degree sign and ^ for a times sign, and the rest of Circuit board's codes.
	"ABCDEFHIKLMOPTUVY~^JZ";
const [MOVE, LINE, BEND] = [1, 2, 3];
const steps = [];
const push = (left) => {
	for (; left > 127; left >>= 7) steps.push((left & 127) | 128);
	steps.push(left);
};
const folded = (number) => (number < 0 ? -number * 2 - 1 : number * 2);
// Each curve of three handles was one of two before the font was read, but for how it was rounded.
const read = (d) => {
	const out = [];
	let at = [0, 0], start = 0;
	const close = () => {
		// The way back to the start is drawn without being said.
		const last = out.at(-1);
		if (last?.way === LINE && last.to.join() === out[start].to.join()) out.pop();
	};
	for (const [, command, rest] of d.matchAll(/([MLCZ])([^MLCZ]*)/g)) {
		const n = rest ? rest.split(" ").map((one) => Math.round(one * 10)) : [];
		if (command === "Z") continue;
		if (command === "L" && n.join() === at.join()) continue;
		if (command === "M") close(), (start = out.length);
		if (command === "C") {
			const one = [0, 1].map((k) => (3 * n[k] - at[k]) / 2), other = [0, 1].map((k) => (3 * n[k + 2] - n[k + 4]) / 2);
			if (Math.hypot(one[0] - other[0], one[1] - other[1]) > 2) throw new Error(`${rest} is no bend`);
			out.push({ way: BEND, to: [0, 1].map((k) => Math.round((one[k] + other[k]) / 2)) });
		}
		at = n.slice(-2);
		out.push({ way: command === "M" ? MOVE : command === "L" ? LINE : BEND, to: at });
	}
	close();
	return out;
};
const whole = (points) => {
	let at = [0, 0];
	for (const { way, to } of points) {
		push(folded(to[0] - at[0]) * 4 + way);
		push(folded(to[1] - at[1]));
		at = to;
	}
};
for (const letter of wanted) {
	const [bold, thin] = ["bold", "regular"].map((weight) => read(CHARACTER_OUTLINES[weight][{ "~": "°", "^": "×" }[letter] ?? letter].d));
	whole(bold);
	if (bold.map((one) => one.way).join() === thin.map((one) => one.way).join()) {
		steps.push(0);
		let was = [0, 0];
		thin.forEach(({ to }, i) => {
			const off = [to[0] - bold[i].to[0], to[1] - bold[i].to[1]];
			push(folded(off[0] - was[0]));
			push(folded(off[1] - was[1]));
			was = off;
		});
	} else {
		steps.push(4);
		whole(thin);
		steps.push(0);
	}
}
let text = "/* Written by tools/make_ascii_letters.mjs from Linjal's characterOutlines.ts: don't edit by hand. */\n#include \"ascii.h\"\n\n";
text += `const char ASCII_TYPED[] = ${JSON.stringify(wanted)};\n\nconst uint8_t ASCII_STEPS[] = {\n`;
for (let i = 0; i < steps.length; i += 30) text += `\t${steps.slice(i, i + 30).join(", ")},\n`;
text += "};\n";
writeFileSync(new URL("../src/core/ascii_letters.c", import.meta.url), text);
console.log(steps.length, "bytes");
