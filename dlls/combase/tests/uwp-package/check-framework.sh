#!/bin/sh
set -eu
wine=${1:?usage: check-framework.sh /path/to/wine /absolute/fixture-directory}
dir=${2:?usage: check-framework.sh /path/to/wine /absolute/fixture-directory}
framework=$(printf '%s' "$dir/framework" | sed 's|/|\\|g')
unrelated=$(printf '%s' "$dir/unrelated" | sed 's|/|\\|g')
WINEPATH="Z:$framework" "$wine" "$dir/framework.exe"
WINEPATH="Z:$unrelated" "$wine" "$dir/framework.exe" missing
