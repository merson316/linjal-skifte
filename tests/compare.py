"""Compares a program's output with a fixture: numbers within a tolerance, colours by channel."""
import sys

# Made from whole numbers, so there is nothing to round.
EXACT = {"num.txt", "options.txt", "sort.txt"}
name = sys.argv[1].rsplit("/", 1)[-1]
TOL, COLOR_TOL = (1e-12, 0) if name in EXACT else (1e-6, 1)


def same(a, b):
    if a == b:
        return True
    if a.startswith("#") and b.startswith("#") and len(a) == len(b) == 9:
        pairs = [(int(a[i:i + 2], 16), int(b[i:i + 2], 16)) for i in (1, 3, 5, 7)]
        return all(abs(x - y) <= COLOR_TOL for x, y in pairs)
    try:
        x, y = float(a), float(b)
    except ValueError:
        return False
    return abs(x - y) <= TOL * max(1.0, abs(x) / 1e4)


want, got = (open(path).read().splitlines() for path in sys.argv[1:3])
for number, (a, b) in enumerate(zip(want, got), 1):
    left, right = a.split(), b.split()
    if len(left) != len(right) or not all(map(same, left, right)):
        sys.exit(f"FAIL {name}:{number}\n  want {a[:400]}\n  got  {b[:400]}")
if len(want) != len(got) or not want:
    sys.exit(f"FAIL {name}: {len(want)} lines wanted, {len(got)} made")
print(f"ok   {name} ({len(want)} lines)")
