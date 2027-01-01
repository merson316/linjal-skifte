import { readFileSync } from "node:fs";
import { DEFAULT_PATTERN } from "../src/doc/patterns/defaults.ts";
import { patternKindOf } from "../src/doc/patterns/kinds/kinds.ts";
import { randomPattern } from "../src/doc/patterns/random.ts";
import { GridSchema, patternFromLink, patternToLink } from "../src/editor/patterns/patternLink.ts";
// A screen, how large everything is on it in percent, and the picture that gives.
const screens = [
	[1920, 1080, 100, 1920, 1080], [3840, 2160, 100, 1920, 1080], [2256, 1504, 100, 1620, 1080],
	[1080, 1920, 100, 1080, 1920], [1366, 768, 100, 1921, 1080], [1920, 1080, 50, 3840, 2160],
	// Linjal's pictures are at most 4096 wide.
	[5120, 1440, 50, 4096, 1152],
];
const squared = ["bubbles", "blobs", "wash", "confetti", "marbling"], plain = ["rays", "rings", "waves", "peaks", "steps"];
const goesByCount = ({ kind, variant }) => plain.includes(kind) || (kind === "chevrons" && variant !== "classic");
const ten = (held) =>
	JSON.stringify(held, (_, value) => (typeof value === "number" ? Number(value.toPrecision(10)) : value));
const show = (seed, settings) => {
	const [w, h, percent, width, height] = screens[seed % screens.length];
	const more = 100 / percent;
	if (squared.includes(settings.kind)) settings.count *= more * more;
	if (goesByCount(settings)) settings.count *= more;
	const { grid, ...held } = JSON.parse(Buffer.from(patternToLink({ settings, grid: GridSchema.parse({}), width,
		height }), "base64url").toString());
	// Skifte's say nothing of a grid, and write ten digits.
	const link = Buffer.from(ten(held)).toString("base64url");
	const read = patternFromLink(`#${link}`, { width: 1, height: 1 });
	if (!read || read.grid.enabled || read.width !== width || read.height !== height ||
		ten(read.settings) !== ten(settings)) throw new Error(`seed ${seed}`);
	console.log(seed, w, h, percent, link);
};
for (let seed = 0; seed < 400; seed++) show(seed, randomPattern(seed));
// What came since, as it is when nothing's said of it.
const { shadeStrength, marginPaint, borders, clipsToMargin, lineOpacity, heavyLineEvery, lineEnds, lineGapScale, lineDashScale,
	linePosition, lineDashOffset, colorOffset, fieldShift, fieldShiftReach, flowShift, heat, dither, nuIndustrial,
	truchet, sashiko, ridgelines, city, weave, oneLine, opArt, pixelLand, guilloche, botanical, engraving,
	spectrogram, scanlines, growth, split, lightBars, glassLights, ascii, wireframe, readouts, figures, turing, circuitBoard, coral, flux, carved, blackHole, folded, midCentury, marbling, map, metro, petals, repeats, repeatLayout, finishes, crop } = DEFAULT_PATTERN;
const REST = { shadeStrength, marginPaint, borders, clipsToMargin, lineOpacity, heavyLineEvery, lineEnds, lineGapScale,
	lineDashScale, linePosition, lineDashOffset, colorOffset, fieldShift, fieldShiftReach, flowShift, heat, dither, nuIndustrial,
	truchet, sashiko, ridgelines, city, weave, oneLine, opArt, pixelLand, guilloche, botanical, engraving,
	spectrogram, scanlines, growth, split, lightBars, glassLights, ascii, wireframe, readouts, figures, turing, circuitBoard, coral, flux, carved, blackHole, folded, midCentury, marbling, map, metro, petals, repeats, repeatLayout, finishes, crop };
// What a seed gave in Skifte 1.0, whose Chevrons are Classic now.
const before = readFileSync("../../tests/fixtures/v1-options.txt", "utf8").split("\n").slice(0, 200);
for (const line of before) {
	const [seed, kind, size, stray, count, height, angle, coloring, gradientShape, hasLines, lineWidth,
		lineStyle, variant, markShape, x, y, twist, cellGap, its, ...colors] = line.split(" ");
	// Its Contours by the names they have now.
	const isMap = kind === "contours" && variant === "map" && hasLines === "0";
	const isOutlined = kind === "contours" && variant === "bands" && hasLines === "1";
	show(Number(seed), { kind, size: Number(size), stray: Number(stray), count: Number(count),
		height: Number(height), angle: Number(angle) + 0, coloring, gradientShape,
		hasLines: hasLines === "1" || isMap, lineWidth: Number(lineWidth), lineColor: null, lineStyle,
		colors: colors.map((c) => c.slice(0, 7)), margin: 0,
		variant: isMap ? "bands" : isOutlined ? "outlined" : kind === "chevrons" ? "classic" : variant === "-" ? "" : variant,
		markShape, center: [Number(x), Number(y)], twist: Number(twist), cellGap: Number(cellGap),
		seed: Number(its), colorShares: [], ...REST });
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
		markShape: markShapes?.[0] ?? "mixed", center, twist, cellGap, seed: Number(its), colorShares: [], ...REST });
}
