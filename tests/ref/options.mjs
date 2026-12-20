import { PATTERN_KINDS, randomPattern } from "../src/doc/patterns.ts";
const show = (s, p) => console.log(s, p.kind, p.size, p.stray, p.count, p.height, p.angle, p.coloring,
	p.gradientShape, Number(p.hasLines), p.lineWidth, p.lineStyle, p.variant || "-", p.markShape, ...p.center,
	p.twist, p.cellGap, p.colorShares.join(",") || "-", p.seed, ...p.colors.map((c) => `${c}ff`));
for (let s = 0; s < 2000; s++) show(s, randomPattern(s));
for (let s = 4294000000; s <= 4294967295; s += 9973) show(s, randomPattern(s));
for (const { id } of PATTERN_KINDS) for (let s = 0; s < 40; s++) show(s, randomPattern(s, id));
