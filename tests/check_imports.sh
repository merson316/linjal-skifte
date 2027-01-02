#!/bin/sh
# The program may need only what every Windows process has, or the tray would carry the rest.
set -e
exe=${1:-build/Skifte.exe}
found=$(x86_64-w64-mingw32-objdump -p "$exe" | sed -n 's/.*DLL Name: //p' | tr 'A-Z' 'a-z')
extra=$(echo "$found" | grep -vE '^(kernel32|user32|gdi32|advapi32|shell32|msvcrt|ucrtbase|api-ms-win-crt-.*)\.dll$' || true)
[ -n "$found" ] && [ -z "$extra" ] || { echo "FAIL imports:" $extra; exit 1; }
# Kept low on purpose: raise it only for a new pattern, by what that takes, as was done for the rules of odd.c (docs/following-linjal.md)
# and for the page to create with.
size=$(stat -c %s "$exe")
[ "$size" -lt 2011000 ] || { echo "FAIL size: $size bytes"; exit 1; }
echo "ok   imports ($(echo $found)), $size bytes"
