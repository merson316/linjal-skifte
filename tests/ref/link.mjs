import { readFileSync } from "node:fs";
import { DEFAULT_PATTERN, patternKindOf, randomPattern } from "../src/doc/patterns.ts";
import { patternFromLink, patternToLink } from "../src/editor/patternLink.ts";
// A screen, how large everything is on it in percent, and the picture that gives.
const screens = [
	[1920, 1080, 100, 1920, 1080], [3840, 2160, 100, 1920, 1080], [2256, 1504, 100, 1620, 1080],
	[1080, 1920, 100, 1080, 1920], [1366, 768, 100, 1921, 1080], [1920, 1080, 50, 3840, 2160],
	// Linjal's pictures are at most 4096 wide.
	[5120, 1440, 50, 4096, 1152],
];
const squared = ["bubbles", "blobs", "wash", "confetti"], plain = ["rays", "rings", "waves", "peaks", "steps"];
const goesByCount = ({ kind, variant }) => plain.includes(kind) || (kind === "chevrons" && variant !== "classic");
const show = (seed, settings) => {
	const [w, h, percent, width, height] = screens[seed % screens.length];
	const more = 100 / percent;
	if (squared.includes(settings.kind)) settings.count *= more * more;
	if (goesByCount(settings)) settings.count *= more;
	const link = patternToLink({ settings, width, height });
	const read = patternFromLink(`#${link}`, { width: 1, height: 1 });
	// Settings newer than Skifte's links (a margin's paint, borders), when they're nothing.
	const plain = ({ marginPaint = null, borders = [], ...rest } = {}) =>
		marginPaint === null && borders.length === 0 ? JSON.stringify(rest) : "";
	if (!read || read.grid.enabled || read.width !== width || read.height !== height ||
		!plain(read.settings) || plain(read.settings) !== plain(settings)) throw new Error(`seed ${seed}`);
	console.log(seed, w, h, percent, link);
};
for (let seed = 0; seed < 400; seed++) show(seed, randomPattern(seed));
// What a seed gave in Skifte 1.0, whose Chevrons are Classic now.
const before = readFileSync("../../tests/fixtures/v1-options.txt", "utf8").split("\n").slice(0, 200);
for (const line of before) {
	const [seed, kind, size, stray, count, height, angle, coloring, gradientShape, hasLines, lineWidth,
		lineStyle, variant, markShape, x, y, twist, cellGap, its, ...colors] = line.split(" ");
	show(Number(seed), { kind, size: Number(size), stray: Number(stray), count: Number(count),
		height: Number(height), angle: Number(angle) + 0, coloring, gradientShape,
		hasLines: hasLines === "1", lineWidth: Number(lineWidth), lineColor: null, lineStyle,
		colors: colors.map((c) => c.slice(0, 7)), margin: 0,
		variant: kind === "chevrons" ? "classic" : variant === "-" ? "" : variant,
		markShape, center: [Number(x), Number(y)], twist: Number(twist), cellGap: Number(cellGap),
		seed: Number(its), colorShares: [], shadeStrength: 1,
		marginPaint: null, borders: [] });
}
// What an old seed gave, as today's page has it: the dots were as they are now when they grow by half.
const old = readFileSync("../../tests/fixtures/old-options.txt", "utf8").split("\n").slice(0, 200);
for (const line of old) {
	const [seed, kind, size, stray, count, height, angle, coloring, gradientShape, hasLines, lineWidth,
		lineStyle, its, ...colors] = line.split(" ");
	const { variants, markShapes } = patternKindOf(kind);
	const { margin, center, twist, cellGap } = DEFAULT_PATTERN;
	show(Number(seed), { kind, size: Number(size), stray: Number(stray), count: Number(count),
		height: kind === "dots" ? 0.5 : Number(height), angle: Number(angle) + 0, coloring, gradientShape,
		hasLines: hasLines === "1", lineWidth: Number(lineWidth), lineColor: null, lineStyle,
		colors: colors.map((c) => c.slice(0, 7)), margin, variant: variants?.[0].value ?? "",
		markShape: markShapes?.[0] ?? "mixed", center, twist, cellGap, seed: Number(its), colorShares: [], shadeStrength: 1,
		marginPaint: null, borders: [] });
}
