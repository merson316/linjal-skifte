// How the letters' outlines are packed in src/core/ascii_letters.c and map_letters.c: each step from the one before, seven bits a byte.
const [MOVE, LINE, BEND] = [1, 2, 3];
export const push = (left, steps) => {
	for (; left > 127; left >>= 7) steps.push((left & 127) | 128);
	steps.push(left);
};
export const folded = (number) => (number < 0 ? -number * 2 - 1 : number * 2);
// Each curve of three handles was one of two before the font was read, but for how it was rounded.
export const read = (d) => {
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
			if (Math.hypot(one[0] - other[0], one[1] - other[1]) > 3) throw new Error(`${rest} is no bend`);
			out.push({ way: BEND, to: [0, 1].map((k) => Math.round((one[k] + other[k]) / 2)) });
		}
		at = n.slice(-2);
		out.push({ way: command === "M" ? MOVE : command === "L" ? LINE : BEND, to: at });
	}
	close();
	return out;
};
export const whole = (points, steps) => {
	let at = [0, 0];
	for (const { way, to } of points) {
		push(folded(to[0] - at[0]) * 4 + way, steps);
		push(folded(to[1] - at[1]), steps);
		at = to;
	}
};
