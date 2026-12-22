#!/bin/sh
# Has Linjal's output changed since the commit in PIN? Runs the reference scripts on a newer Linjal
# (its main, the commit given, or an open pull request as pull/<number>) and compares. Writes
# build/drift.md (or $REPORT) and exits 1 if it has, or if the scripts don't run on it any more.
cd "$(dirname "$0")/../.." || exit 2
root=$(pwd)
# The code Skifte is ported from.
PATTERN_CODE="src/doc/pattern*.ts src/doc/displayList.ts src/doc/facets.ts src/doc/paint.ts src/doc/topology.ts
	src/editor/patternLink.ts src/lib/color.ts src/lib/math.ts src/render/drawCanvas.ts"
pin=$(cat tests/ref/PIN)
new=$root/reference/latest
out=$root/build/drift
report=${REPORT:-$root/build/drift.md}
mkdir -p reference "$out"
rm -f "$out"/* "$report"
[ -d "$new" ] || git clone -q https://github.com/leonlarsson/linjal.git "$new" || exit 2
git -C "$new" fetch -q origin || exit 2
# The pin may be of a pull request that isn't merged yet.
git -C "$new" cat-file -e "$pin" 2>/dev/null || git -C "$new" fetch -q origin "$pin" || exit 2
# Their code runs on this machine, so only the pull requests of Linjal's own author.
case $1 in
pull/*)
	author=$(curl -fsS "https://api.github.com/repos/leonlarsson/linjal/pulls/${1#pull/}" | sed -n 's/^    "login": "\(.*\)",$/\1/p' | head -n 1)
	[ -n "$GITHUB_ACTIONS" ] || [ "$author" = leonlarsson ] || { echo "FAIL ${1}: it's by ${author:-somebody unknown}"; exit 2; } ;;
esac
case $1 in
pull/*) git -C "$new" fetch -q origin "$1/head" && git -C "$new" checkout -q -f FETCH_HEAD || exit 2 ;;
*) git -C "$new" checkout -q -f "${1:-origin/main}" || exit 2 ;;
esac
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
	case $1 in
	pull/*)
		echo "## Open pull request #${1#pull/}"
		echo
		echo "Linjal's pull request https://github.com/leonlarsson/linjal/${1%%/*}/${1#pull/} gives other output than"
		echo "the version Skifte follows, \`$(echo "$pin" | cut -c1-7)\`. Nothing has changed on linjal.app yet."
		;;
	*)
		echo "Linjal's pattern code gives other output than the version Skifte follows."
		echo
		echo "Skifte follows \`$(echo "$pin" | cut -c1-7)\`, compared with \`$(echo "$head" | cut -c1-7)\`:"
		echo "https://github.com/leonlarsson/linjal/compare/$pin...$head"
		;;
	esac
	printf '%b\n' "$changed"
	echo
	echo "Commits that touch the code Skifte is ported from:"
	echo
	echo '```'
	git -C "$new" log --reverse --format='%h %s' "$pin..$head" -- $PATTERN_CODE
	echo '```'
	echo
	echo "What to do is in \`docs/following-linjal.md\`."
} > "$report"
exit 1
