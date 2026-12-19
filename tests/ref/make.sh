#!/bin/sh
# Writes tests/fixtures/<name>.txt from each <name>.mjs, run on Linjal's own code.
set -e
cd "$(dirname "$0")"
root=$(cd ../.. && pwd)
ref=$root/reference/linjal
mkdir -p "$ref/skifte" "$root/tests/fixtures"
# Linjal keeps its cell functions to itself; a copy lets them out.
{ cat "$ref/src/doc/patterns.ts"; echo 'export { MESHES, rampOf };'; } > "$ref/src/doc/patterns-open.ts"
for file in ${*:-*.mjs}; do
	name=${file%.mjs}
	cp "$file" "$ref/skifte/$file"
	(cd "$ref" && npx --yes esbuild@0.25 "skifte/$file" --bundle --platform=node --format=esm \
		--log-level=warning --outfile="skifte/out/$name.mjs" && node "skifte/out/$name.mjs") \
		> "$root/tests/fixtures/$name.txt"
done
