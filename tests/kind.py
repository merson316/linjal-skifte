"""Compares what Skifte gives for one kind alone, with a comparison that says how much of it is right:
python3 tests/kind.py weave. While a kind is being made, the whole fixtures fail at the first of the others.
With REF=build/ref it's compared with what `KIND=weave OUT=$PWD/build/ref sh tests/ref/make.sh shapes.mjs link-read.mjs` made, which is quick."""
import os
import re
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
kind = sys.argv[1]


def blocks(text, name):
    """The kind's own parts: a line of options each, or a line that starts a drawing and those after it."""
    if name == "options":
        return [[line] for line in text.splitlines() if line.split()[1] == kind]
    found, mine = [], False
    for line in text.splitlines():
        starts = re.match(r"([a-z]+[A-Za-z]*) (1920 1080|1080 1920) \d+ \d+$", line) if name == "shapes" else re.match(r"\d+ ([a-z][A-Za-z]*)( |$)", line)
        if starts:
            mine = starts[1] == kind
            if mine:
                found.append([])
        if mine:
            found[-1].append(line)
    return found


def folder_of(name):
    return root / (os.environ.get("REF", "tests/fixtures") if name != "options" or (root / os.environ.get("REF", "tests/fixtures") / "options.txt").exists() else "tests/fixtures")


names = ("options", "shapes", "link-read")
# All at once: none waits for another.
dumps = [subprocess.Popen([root / "build/dump", name], cwd=root, env={**os.environ, "KIND": kind}, stdout=(root / f"build/kind-{kind}-{name}.txt").open("w")) for name in names]
if any([dump.wait() for dump in dumps]):
    sys.exit("build/dump failed")
wrong = False
for name in names:
    got = (root / f"build/kind-{kind}-{name}.txt").read_text()
    want, ours = (blocks(text, name) for text in ((folder_of(name) / f"{name}.txt").read_text(), got))
    right, first = 0, ""
    for number, (a, b) in enumerate(zip(want, ours)):
        for side, lines in (("want", a), ("got", b)):
            folder = root / "build/kind" / kind / side
            folder.mkdir(parents=True, exist_ok=True)
            (folder / f"{name}.txt").write_text("\n".join(lines) + "\n")
        done = subprocess.run([sys.executable, root / "tests/compare.py", root / f"build/kind/{kind}/want/{name}.txt", root / f"build/kind/{kind}/got/{name}.txt"], capture_output=True, text=True)
        right += done.returncode == 0
        first = first or (done.returncode and f"part {number} ({a[0][:60]}): {done.stderr.strip()}")
    print(f"{name}: {right} of {len(want)} right" + (f", {len(ours)} made" if len(ours) != len(want) else ""))
    if first:
        print("  first:", first)
    wrong |= right != len(want) or len(ours) != len(want)
sys.exit(wrong)
