// Links of each version, as Linjal reads and draws them (tests/ref/link-cases.txt). Skifte reads the
// same links (tools/dump.c) and must draw the same; the first line is the newest version Linjal
// makes, so that a new one shows up here.
import { readFileSync } from "node:fs";
import { patternKindOf } from "../src/doc/patterns/kinds/kinds.ts";
import { makePattern } from "../src/doc/patterns/makePattern.ts";
import { cropOf } from "../src/doc/patterns/shared/crop.ts";
import { PATTERN_LINK_VERSION, patternFromLink } from "../src/editor/patterns/patternLink.ts";
import { croppedMeshLines, linesOf } from "./shape-lines.js";
console.log("version", PATTERN_LINK_VERSION);
const [w, h] = [1920, 1080];
const cases = readFileSync("../../tests/ref/link-cases.txt", "utf8").split("\n").filter((l) => l && !l.startsWith("#"));
cases.forEach((json, i) => {
	// Links newer than this Linjal are left out: it can't read them as they're meant.
	if ((JSON.parse(json).v ?? 0) > PATTERN_LINK_VERSION) return console.log(i, "newer");
	const link = Buffer.from(json).toString("base64url");
	const read = patternFromLink(`#${link}`, { width: 1, height: 1 });
	if (!read) return console.log(i, "none");
	// Mosaics are one mesh, which the shapes don't show (shapes.mjs): what was read, then.
	const { family, variants } = patternKindOf(read.settings.kind);
	if (process.env.KIND && process.env.KIND !== read.settings.kind) return;
	const drawn = () => makePattern({ ...read.settings, box: { minX: 0, minY: 0, maxX: w, maxY: h } }).shapes;
	if (family === "mesh") {
		console.log(i, read.settings.kind, read.settings.variant || (variants?.[0].value ?? ""));
		if (cropOf(read.settings)) for (const line of croppedMeshLines(drawn(), w, h)) console.log(...line);
		return;
	}
	const shapes = drawn();
	const lines = linesOf(shapes, w, h);
	console.log(i, read.settings.kind, lines.length);
	lines.forEach((line, k) => {
		if (k < 16 || k >= lines.length - 6) console.log(...line);
	});
});
