#!/bin/sh
# Writes tests/fixtures/<name>.txt from each <name>.mjs, run on Linjal's own code. The files named
# old-*.txt have no script: they're from Linjal at 325f361, whose patterns old seeds still give.
set -e
cd "$(dirname "$0")"
root=$(cd ../.. && pwd)
# drift.sh gives a newer Linjal, in a folder beside the usual one, and another place to write to.
ref=${LINJAL:-$root/reference/linjal}
out=${OUT:-$root/tests/fixtures}
mkdir -p "$ref/skifte" "$out"
# Linjal keeps some of its functions to itself, and joins outlines that touch. In this copy they're
# let out, and what was joined is kept as it was before, by the first of its edges.
git -C "$ref" checkout -q -f -- src
patterns=$ref/src/doc/patterns
shared=$patterns/shared
# A file that has moved is an error here, not a new one with only this in it.
ls "$patterns/makePattern.ts" "$shared/outlinesShape.ts" "$shared/linePaint.ts" > /dev/null
echo 'export { MESHES };' >> "$patterns/makePattern.ts"
echo 'export const APART = new Map<string, any>();' > "$shared/apart.ts"
sed -i 's/^export const outlinesParts = (/const joinedParts = (/; s/^export const withGapsEmpty = (/const gapsEmptied = (/' "$shared/outlinesShape.ts"
cat >> "$shared/outlinesShape.ts" <<'END'
import { makeEdge, makePoint } from "#/doc/makers";
import { APART } from "./apart";
// Between outlines that aren't joined there are no gaps to leave empty.
export const withGapsEmpty = (shape: TShape, _cells: string[][]) => shape;
export const outlinesParts = (outlines: TVec[][], _idOf?: () => string) => {
	const made = joinedParts(outlines);
	const points: TPoint[] = [];
	const edges: TEdge[] = [];
	for (const outline of outlines) {
		const mine = outline.map((at) => makePoint(at));
		points.push(...mine);
		mine.forEach((point, i) => edges.push(makeEdge(point.id, mine[(i + 1) % mine.length].id)));
	}
	if (made.edges.length > 0) {
		APART.set(made.edges[0].id, { points, edges, cells: made.edgesOfCells });
	}
	return made;
};
END
sed -i 's/^export const gathered = (/const joinedUp = (/' "$shared/linePaint.ts"
cat >> "$shared/linePaint.ts" <<'END'
import { APART } from "./apart";
export const gathered: typeof joinedUp = (parts, joinsShared) => {
	const made = joinedUp(parts, joinsShared);
	const apart = parts.map((part) => APART.get(part.edges[0]?.id) ?? part);
	if (made.edges.length > 0) {
		APART.set(made.edges[0].id, {
			points: apart.flatMap((part) => part.points),
			edges: apart.flatMap((part) => part.edges),
		});
	}
	return made;
};
END
# Of places as far from a line as each other the first is kept: which it was hung on how the last digit was rounded.
grep -q '^			if (off > far) {$' "$shared/outlines.ts"
sed -i 's/^			if (off > far) {$/			if (off > far + 1e-7) {/' "$shared/outlines.ts"
cp ./*.mjs ./*.js "$ref/skifte/"
# All at once: none reads what another writes.
pids=
for file in ${*:-*.mjs}; do
	name=${file%.mjs}
	(cd "$ref" && npx --yes esbuild@0.25 "skifte/$file" --bundle --platform=node --format=esm \
		--log-level=warning --outfile="skifte/out/$name.mjs" && node "skifte/out/$name.mjs") \
		> "$out/$name.txt" &
	pids="$pids $!"
done
failed=0
for pid in $pids; do wait "$pid" || failed=1; done
git -C "$ref" checkout -q -f -- src
rm "$shared/apart.ts"
exit $failed
