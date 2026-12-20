import { randomPattern } from "../src/doc/patterns.ts";
import { patternFromLink, patternToLink } from "../src/editor/patternLink.ts";
// A screen, how large everything is on it in percent, and the picture that gives.
const screens = [
	[1920, 1080, 100, 1920, 1080], [3840, 2160, 100, 1920, 1080], [2256, 1504, 100, 1620, 1080],
	[1080, 1920, 100, 1080, 1920], [1366, 768, 100, 1921, 1080], [1920, 1080, 50, 3840, 2160],
	// Linjal's pictures are at most 4096 wide.
	[5120, 1440, 50, 4096, 1152],
];
const squared = ["bubbles", "blobs", "wash"], plain = ["rays", "rings", "waves", "peaks", "steps"];
for (let seed = 0; seed < 300; seed++) {
	const [w, h, percent, width, height] = screens[seed % screens.length];
	const settings = randomPattern(seed);
	// Today's page draws the dots as they were when they grow by half.
	if (settings.kind === "dots") settings.height = 0.5;
	const more = 100 / percent;
	if (squared.includes(settings.kind)) settings.count *= more * more;
	if (plain.includes(settings.kind)) settings.count *= more;
	const link = patternToLink({ settings, width, height });
	const read = patternFromLink(`#${link}`, { width: 1, height: 1 });
	if (!read || read.grid.enabled || read.width !== width || read.height !== height ||
		JSON.stringify(read.settings) !== JSON.stringify(settings)) throw new Error(`seed ${seed}`);
	console.log(seed, w, h, percent, link);
}
