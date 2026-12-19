import { randomPattern } from "../src/doc/patterns.ts";
const seeds = Array.from({ length: 2000 }, (_, i) => i);
for (let s = 999990000; s <= 999999999; s += 997) seeds.push(s);
for (const s of seeds) {
	const p = randomPattern(s);
	console.log(s, p.kind, p.size, p.stray, p.count, p.height, p.angle, p.coloring, p.gradientShape,
		Number(p.hasLines), p.lineWidth, p.lineStyle, p.seed, ...p.colors.map((c) => `${c}ff`));
}
