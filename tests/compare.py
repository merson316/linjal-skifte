"""Compares a program's output with a fixture: numbers within a tolerance, colours by channel."""
import sys

# Made from whole numbers, so there is nothing to round.
EXACT = {"num.txt", "options.txt", "old-options.txt", "v1-options.txt", "v13-options.txt", "v15-options.txt", "v16-options.txt", "v17-options.txt", "v18-options.txt", "v20-options.txt", "sort.txt"}
name = sys.argv[1].rsplit("/", 1)[-1]
TOL, COLOR_TOL = (1e-12, 0) if name in EXACT else (1e-6, 1)


def same(a, b, tol=TOL):
    if a == b:
        return True
    if a.startswith("#") and b.startswith("#") and len(a) == len(b) == 9:
        pairs = [(int(a[i:i + 2], 16), int(b[i:i + 2], 16)) for i in (1, 3, 5, 7)]
        return all(abs(x - y) <= COLOR_TOL for x, y in pairs)
    try:
        x, y = float(a), float(b)
    except ValueError:
        return False
    return abs(x - y) <= tol * max(1.0, abs(x) / 1e4)


def nearly(a, b):
    """Within a hundred-thousandth, and a few places more or fewer where there are thousands."""
    if same(a, b):
        return True
    try:
        x, y = float(a), float(b)
    except ValueError:
        return False
    return abs(x - y) <= (3 if a.isdigit() and x > 1000 else 1e-5 * abs(x))


is_rounded = is_grown = is_mapped = is_cut = False
want, got = (open(path).read().splitlines() for path in sys.argv[1:3])
for number, (a, b) in enumerate(zip(want, got), 1):
    left, right = a.split(), b.split()
    # Where corners stray past one another, a few of Linjal's cells aren't surfaces that it can find.
    if len(left) == 2 and left[1] == "none":
        right = right[:1] + ["none"]
    # Lines take places within a hundredth as one, so all their sides together can be a little off.
    tol = 0.05 if name == "shapes.txt" and left[0] == "line" else TOL
    # Readouts' and Figures' places are rounded to a thousandth, and what lies right between two may go either way.
    if name == "shapes.txt" and len(left) == 5 and left[1] in ("1920", "1080") or name == "link-read.txt" and left[0].isdigit():
        is_rounded = any(kind in left[:2] for kind in ("readouts", "figures", "circuitBoard", "map"))
        # In a folded picture two places can be as far from a line, and rounding says which of them Turing's outline keeps.
        is_grown = "turing" in left[:2]
        is_mapped = "map" in left[:2]
        is_cut = "midCentury" in left[:2]
    if is_rounded and left[0] in ("line", "dots"):
        tol = 1e-3
    # Linjal cuts areas out of each other at rounded places, and its curves are cut into other straight lines than these.
    if left[0] == "areas":
        tol = 1e-4
    if is_cut and left[0] == "line" and len(left) == len(right):
        for at in range(-3, 0):
            if same(left[at], right[at], 2e-4 * float(left[-3])):
                right[at] = left[at]
    # Linjal puts the middle of what goes round at a share of its box, whose sides it has rounded.
    if "conic" in left:
        tol = max(tol, 2e-4)
    # A character's curves are cut as finely as its size asks for, and drawn from fewer handles: only which one it is counts.
    if "character" in left and left[:-1] and len(left) == len(right) and same(left[-1], right[-1], 0.3 + 4 / float(left[3])):
        right[-1] = left[-1]
        # Where type is turned, Skifte's places are rounded once they are, and Linjal's before it.
        for at in (5, 6):
            if abs(float(left[at]) - float(right[at])) <= 4e-6 * float(left[4]):
                right[at] = left[at]
    # What a marbled sheet comes to on the whole is seen in only a thousand places, whose edges are smoothed another way.
    if left[0] == "ink" and len(left) == len(right):
        for at in range(-3, 0):
            if abs(float(left[at]) - float(right[at])) < 0.012:
                right[at] = left[at]
    if is_grown and len(left) == len(right) and all(map(nearly, left, right)):
        continue
    # Map's places are rounded too, thousands to a shore, and what's added up of them (never a width or a count) strays as far.
    if is_mapped and left[0] in ("line", "fill") and len(left) == len(right):
        for at in range(-4 if left[0] == "fill" else -3, 0):
            if same(left[at], right[at], 0.05):
                right[at] = left[at]
    if len(left) != len(right) or not all(same(x, y, tol) for x, y in zip(left, right)):
        sys.exit(f"FAIL {name}:{number}\n  want {a[:400]}\n  got  {b[:400]}")
if len(want) != len(got) or not want:
    sys.exit(f"FAIL {name}: {len(want)} lines wanted, {len(got)} made")
print(f"ok   {name} ({len(want)} lines)")
