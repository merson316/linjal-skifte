#!/bin/sh
# Fetches the Linjal source that the fixtures are made from: the commit in PIN.
set -e
cd "$(dirname "$0")/../.."
pin=$(cat tests/ref/PIN)
mkdir -p reference
[ -d reference/linjal ] || git clone -q https://github.com/leonlarsson/linjal.git reference/linjal
cd reference/linjal
git cat-file -e "$pin" 2>/dev/null || git fetch -q origin "$pin"
git checkout -q -f "$pin"
npx --yes pnpm@10 install --frozen-lockfile --ignore-scripts
