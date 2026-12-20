#!/bin/sh
# Has Linjal's output changed since the commit in PIN? Runs the reference scripts on a newer Linjal
# (its main, or the commit given) and compares. Writes build/drift.md and exits 1 if it has, or if
# the scripts don't run on it any more.
cd "$(dirname "$0")/../.." || exit 2
root=$(pwd)
pin=$(cat tests/ref/PIN)
new=$root/reference/latest
out=$root/build/drift
report=$root/build/drift.md
mkdir -p reference "$out"
rm -f "$out"/* "$report"
[ -d "$new" ] || git clone -q https://github.com/leonlarsson/linjal.git "$new" || exit 2
git -C "$new" fetch -q origin || exit 2
git -C "$new" checkout -q -f "${1:-origin/main}" || exit 2
(cd "$new" && npx --yes pnpm@10 install --frozen-lockfile --ignore-scripts) > "$out/install.log" 2>&1 ||
	{ tail -n 20 "$out/install.log"; exit 2; }

changed=
for script in tests/ref/*.mjs; do
	name=$(basename "$script" .mjs)
	if ! LINJAL=$new OUT=$out tests/ref/make.sh "$name.mjs" 2> "$out/$name.log"; then
		changed="$changed\n- \`$name\`: the script doesn't run on it"
		echo "FAIL $name doesn't run:"
		head -n 12 "$out/$name.log"
	elif ! python3 tests/compare.py "tests/fixtures/$name.txt" "$out/$name.txt" > "$out/$name.log" 2>&1; then
		changed="$changed\n- \`$name\`: other output"
		cut -c1-300 "$out/$name.log"
	else
		cat "$out/$name.log"
	fi
done
[ -z "$changed" ] && exit 0

head=$(git -C "$new" rev-parse HEAD)
{
	echo "Linjal's pattern code gives other output than the version Skifte follows."
	echo
	echo "Skifte follows \`$(echo "$pin" | cut -c1-7)\`, compared with \`$(echo "$head" | cut -c1-7)\`:"
	echo "https://github.com/leonlarsson/linjal/compare/$pin...$head"
	printf '%b\n' "$changed"
	echo
	echo "Commits that touch the code Skifte is ported from:"
	echo
	echo '```'
	git -C "$new" log --reverse --format='%h %s' "$pin..$head" -- src/doc/pattern*.ts \
		src/doc/displayList.ts src/doc/facets.ts src/doc/paint.ts src/doc/topology.ts \
		src/editor/patternLink.ts src/lib/color.ts src/lib/math.ts src/render/drawCanvas.ts
	echo '```'
	echo
	echo "What to do is in \`docs/following-linjal.md\`."
} > "$report"
exit 1
