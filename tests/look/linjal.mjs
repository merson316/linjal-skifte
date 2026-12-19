// Draws patterns with Linjal's own canvas code in headless Chromium, to look at beside ours:
// node linjal.mjs <out folder> <kind:seed> ... (run by compare.sh from inside reference/linjal)
import { globSync, mkdirSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { chromium } from "@playwright/test";
const [out, script, ...wanted] = process.argv.slice(2);
mkdirSync(out, { recursive: true });
// Any headless Chromium that Playwright has already fetched will do.
const [executablePath] = globSync(`${homedir()}/.cache/ms-playwright/chromium_headless_shell-*/*/chrome-headless-shell`);
const browser = await chromium.launch({ executablePath });
const page = await browser.newPage();
await page.addScriptTag({ path: script });
for (const one of wanted) {
	const url = await page.evaluate((seed) => globalThis.picture(Number(seed)), one);
	writeFileSync(`${out}/${one}.png`, Buffer.from(url.split(",")[1], "base64"));
}
await browser.close();
