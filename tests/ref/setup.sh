#!/bin/sh
# Fetches the pinned Linjal source that the fixtures are made from.
set -e
cd "$(dirname "$0")/../.."
mkdir -p reference
[ -d reference/linjal ] || git clone -q https://github.com/leonlarsson/linjal.git reference/linjal
cd reference/linjal
git cat-file -e 36bd715350c319df20b9c7e85c6a950c8d32b3ad 2>/dev/null || git fetch -q origin
git checkout -q -f 36bd715350c319df20b9c7e85c6a950c8d32b3ad
npx --yes pnpm@10 install --frozen-lockfile --ignore-scripts
