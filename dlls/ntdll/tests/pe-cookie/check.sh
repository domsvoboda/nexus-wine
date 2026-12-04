#!/bin/sh
# Run after build.sh with WINEPREFIX set to an initialized prefix.
set -eu
wine=${1:?usage: check.sh /path/to/wine [fixture-directory]}
out=${2:-/tmp/pe-cookie}
"$wine" "$out/check-cookie.exe"
"$wine" "$out/executable/check-cookie.exe" executable
"$wine" "$out/delay.exe"
