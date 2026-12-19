#!/bin/sh
# Fetches the pinned Linjal source that the fixtures are made from.
set -e
cd "$(dirname "$0")/../.."
mkdir -p reference
[ -d reference/linjal ] || git clone -q https://github.com/leonlarsson/linjal.git reference/linjal
cd reference/linjal
git checkout -q 325f361b86a8ba6a8a930740c1bb108f78dcf70c
npx --yes pnpm@10 install --frozen-lockfile --ignore-scripts
