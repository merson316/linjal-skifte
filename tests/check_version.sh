#!/bin/sh
# The version is written twice for Windows, and must not be behind the newest release's.
set -e
cd "$(dirname "$0")/.."
version=$(sed -n 's/^#define APP_VERSION "\(.*\)"$/\1/p' src/win/app.h)
parts=$(sed -n 's/^#define APP_VERSION_PARTS \([0-9,]*\).*/\1/p' src/win/app.h | tr , .)
case $parts in "$version".0 | "$version".0.0) ;; *) echo "FAIL version: $version, but $parts in app.h"; exit 1 ;; esac
grep -q "version=\"$parts\"" src/win/app.manifest || { echo "FAIL version: app.manifest hasn't $parts"; exit 1; }
echo "ok   version $version"
