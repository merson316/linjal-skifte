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
const show = (seed, settings) => {
	const [w, h, percent, width, height] = screens[seed % screens.length];
	const more = 100 / percent;
	if (squared.includes(settings.kind)) settings.count *= more * more;
	if (plain.includes(settings.kind)) settings.count *= more;
	const link = patternToLink({ settings, width, height });
	const read = patternFromLink(`#${link}`, { width: 1, height: 1 });
	if (!read || read.grid.enabled || read.width !== width || read.height !== height ||
		JSON.stringify(read.settings) !== JSON.stringify(settings)) throw new Error(`seed ${seed}`);
	console.log(seed, w, h, percent, link);
};
for (let seed = 0; seed < 400; seed++) show(seed, randomPattern(seed));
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
		markShape: markShapes?.[0] ?? "mixed", center, twist, cellGap, seed: Number(its) });
}
