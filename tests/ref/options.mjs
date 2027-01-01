import { DEFAULT_PATTERN } from "../src/doc/patterns/defaults.ts";
import { PATTERN_KINDS } from "../src/doc/patterns/kinds/kinds.ts";
import { randomPattern } from "../src/doc/patterns/random.ts";
// The settings that only Heat map, Dither or Nu Industrial has, and those of later kinds as a link says them.
// But for a weave's other finishes while it has none (withoutNoFinishes in patternLink.ts).
const weaveSaid = ({ finishes, ...rest }) =>
	JSON.stringify(finishes) === JSON.stringify(DEFAULT_PATTERN.weave.finishes) ? rest : { ...rest, finishes };
// Skifte's have ten digits, as its links do.
const tenDigits = (_, value) => (typeof value === "number" ? Number(value.toPrecision(10)) : value);
const own = (p) => {
	const { kind, heat, dither, nuIndustrial } = p;
	if (["sashiko", "ridgelines", "weave", "oneLine", "opArt", "isometricCity", "pixelLand", "guilloche", "engraving", "botanical", "spectrogram", "scanlines", "growth", "splitColor", "lightBars", "glassLights", "ascii", "readouts", "figures", "turing", "circuitBoard", "coral", "map", "flux", "carved", "blackHole", "folded", "wireframe", "marbling", "midCentury", "petals", "metro"].includes(kind)) return [JSON.stringify({ [kind]: kind === "weave" ? weaveSaid(p.weave) : kind === "isometricCity" ? p.city : kind === "splitColor" ? p.split : p[kind] }, tenDigits).replace(/[{}[\],:"]+/g, " ")];
	if (kind === "nuIndustrial") {
		const { heroes: [{ id, ...hero }, ...heroes], grids: [grid, ...grids], ...rest } = nuIndustrial;
		if (heroes.length || grids.length || id !== "h1" || grid.id !== "g1") throw new Error("thrown with more");
		return [...Object.values(rest), ...Object.values({ ...hero, hasCallouts: Number(hero.hasCallouts) }),
			...Object.values(grid).slice(1)];
	}
	if (kind === "dither") return Object.values({ ...dither, inverts: Number(dither.inverts) });
	if (kind !== "heatmap") return [];
	const { grounds: [ground], specks: [specks], points, connections, ...rest } = heat;
	if (points.length || connections.length) throw new Error("thrown with places");
	return [...Object.values(rest), ...Object.values(ground).slice(1), ...Object.values(specks).slice(1)];
};
const show = (s, p) => console.log(s, p.kind, p.size, p.stray, p.count, p.height, p.angle, p.coloring,
	p.gradientShape, Number(p.hasLines), p.lineWidth, p.lineStyle, p.variant || "-", p.markShape, ...p.center,
	p.twist, p.cellGap, p.colorShares.join(",") || "-", p.seed, ...p.colors.map((c) => `${c}ff`), ...own(p));
for (let s = 0; s < 2000; s++) show(s, randomPattern(s));
for (let s = 4294000000; s <= 4294967295; s += 9973) show(s, randomPattern(s));
for (const { id } of PATTERN_KINDS) for (let s = 0; s < 40; s++) show(s, randomPattern(s, id));
