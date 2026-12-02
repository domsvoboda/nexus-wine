#!/bin/sh
set -eu
out=${1:-/tmp/pe-cookie}
mkdir -p "$out"
x86_64-w64-mingw32-gcc -shared -o "$out/cookie.dll" "$(dirname "$0")/cookie.c"
x86_64-w64-mingw32-gcc -o "$out/check-cookie.exe" "$(dirname "$0")/check.c"
x86_64-w64-mingw32-gcc -o "$out/delay.exe" "$(dirname "$0")/delay.c"
python3 "$(dirname "$0")/set-load-config.py" "$out/cookie.dll"
mkdir -p "$out/executable"
cp "$out/check-cookie.exe" "$out/executable/check-cookie.exe"
x86_64-w64-mingw32-gcc -shared -o "$out/executable/cookie.dll" "$(dirname "$0")/cookie.c"
python3 "$(dirname "$0")/set-load-config.py" "$out/executable/cookie.dll" --executable
