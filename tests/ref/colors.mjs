import { randomColors } from "../src/doc/patterns/colors.ts";
import { rampOf } from "../src/doc/patterns/shared/shares.ts";
import { mixColors, shade } from "../src/lib/color.ts";
import { seededRandom } from "../src/lib/math.ts";
const full = (c) => (c.length === 7 ? `${c}ff` : c);
const next = seededRandom(5);
const one = () => `#${Array.from({ length: 3 }, () => Math.floor(next() * 256).toString(16).padStart(2, "0")).join("")}`;
for (let i = 0; i < 2000; i++) {
	const [a, b] = [one(), one()];
	console.log(full(a), full(b), ...[0, 0.16, 0.5, 1].map((t) => full(mixColors(a, b, t))),
		...[0.1, -0.1, 0.25, -0.25, 0.6, -0.6].map((t) => full(shade(a, t))));
}
const set = ["#1d1b4b", "#7a3cff", "#ff3d81", "#ffc53d"];
for (const n of [1, 3, 4])
	console.log("ramp", n, ...[-1, 0, 0.2, 0.5, 0.9, 1, 2].map((t) => full(rampOf(set.slice(0, n), t))));
for (let s = 0; s < 1000; s++) console.log("made", s, ...randomColors(s).map(full));
