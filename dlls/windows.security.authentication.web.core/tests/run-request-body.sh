#!/bin/sh
# Host-side test for the request-body decoder; no account or Wine prefix needed.
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
test_exe=$(mktemp "${TMPDIR:-/tmp}/web-auth-body.XXXXXX")
trap 'rm -f "$test_exe"' EXIT HUP INT TERM
${CC:-cc} -std=c99 -Wall -Wextra -Werror "$src/request_body.c" "$src/tests/request_body.c" -o "$test_exe"
"$test_exe"
