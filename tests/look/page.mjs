import { buildDisplayList } from "../src/doc/display/buildDisplayList.ts";
import { randomPattern } from "../src/doc/patterns/random.ts";
import { DEFAULT_GRID, docOfPicture } from "../src/editor/patterns/patternLink.ts";
import { renderToCanvas } from "../src/render/canvas/drawCanvas.ts";
globalThis.picture = (seed) => renderToCanvas(buildDisplayList(
	docOfPicture({ settings: randomPattern(seed), grid: DEFAULT_GRID, width: 1920, height: 1080 }), 0), 1).toDataURL("image/png");
