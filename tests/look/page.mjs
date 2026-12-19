import { buildDisplayList } from "../src/doc/displayList.ts";
import { randomPattern } from "../src/doc/patterns.ts";
import { DEFAULT_GRID, docOfPicture } from "../src/editor/patternLink.ts";
import { renderToCanvas } from "../src/render/drawCanvas.ts";
globalThis.picture = (seed) => renderToCanvas(buildDisplayList(
	docOfPicture({ settings: randomPattern(seed), grid: DEFAULT_GRID, width: 1920, height: 1080 }), 0), 1).toDataURL("image/png");
