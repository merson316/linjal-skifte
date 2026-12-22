"""Draws some seeds of every kind with Linjal and with Skifte, and puts them side by side in
build/look.png. Prints how far each pair of pictures is apart, in levels from 0 to 255."""
import io
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

root = Path(__file__).resolve().parents[2]
ref = root / "reference/linjal"
per_kind = int(sys.argv[1]) if len(sys.argv) > 1 else 2
only = sys.argv[2:]  # some kinds, by Linjal's names
found = {}
for line in open(root / "tests/fixtures/options.txt"):
    seed, kind = line.split()[:2]
    found.setdefault(kind, []).append(seed)
seeds = [(kind, seed) for kind in only or found for seed in found[kind][3:3 + per_kind]]
(ref / "skifte").mkdir(exist_ok=True)
for name in ("page.mjs", "linjal.mjs"):
    (ref / "skifte" / name).write_text((root / "tests/look" / name).read_text())
subprocess.run(["npx", "--yes", "esbuild@0.25", "skifte/page.mjs", "--bundle", "--format=iife",
                "--log-level=error", "--outfile=skifte/out/page.js"], cwd=ref, check=True)
out = root / "build/look"
subprocess.run(["node", "skifte/linjal.mjs", out, "skifte/out/page.js", *[s for _, s in seeds]],
               cwd=ref, check=True)
sheet = Image.new("RGB", (4 * 650, (len(seeds) + 1) // 2 * 370))
for i, (kind, seed) in enumerate(seeds):
    theirs = Image.open(out / f"{seed}.png").convert("RGB")
    ours = Image.open(io.BytesIO(subprocess.run(
        [root / "build/sheet", "-1", seed, "1920", "1080"], capture_output=True, check=True).stdout))
    apart = ImageStat.Stat(ImageChops.difference(theirs, ours)).mean
    print(f"{kind:10} {seed:>4}  {sum(apart) / 3:6.2f}")
    for side, picture in enumerate((theirs, ours)):
        sheet.paste(picture.resize((640, 360), Image.LANCZOS), ((i % 2 * 2 + side) * 650, i // 2 * 370))
sheet.save(root / "build/look.png")
