#!/bin/sh
# Run account-free fixtures against a source-built Wine tree and disposable prefix.
set -eu
if [ "$#" -ne 3 ]; then
    echo "Usage: $0 /path/to/wine-build /path/to/fixture-output /path/to/disposable-wine-prefix" >&2
    exit 2
fi
build=$1
out=$2
WINEPREFIX=$3
tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export WINEPREFIX WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml='
runtime="$WINEPREFIX/drive_c/windows/system32/xgameruntime.dll"
if [ ! -d "${runtime%/*}" ] || [ -e "$runtime" ]; then
    echo "A prepared disposable prefix without an xgameruntime.dll is required." >&2
    exit 2
fi
cleanup() {
    rm -f "$runtime"
    cp "$tests/xboxservices.config" "$out/package/xboxservices.config"
    "$build/server/wineserver" -k
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
run() {
    timeout 45s "$build/loader/wine" "$@"
}
for test in abi response account account_lookup string_map request request_activation provider_async context package/context token_parallel; do
    run "$out/$test.exe"
    printf '%s passed\n' "$test"
done
run "$out/manager.exe" 0
cp "$out/xgameruntime.dll" "$runtime"
run "$out/manager.exe" 1
cp "$tests/xboxservices.config" "$out/package/xboxservices.config"
run "$out/package/manager.exe" 1
run "$out/package/manager.exe" 1 regular regular interactive
run "$out/package/account_manager.exe"
printf '{"TitleId":123456}\n' > "$out/package/xboxservices.config"
run "$out/package/manager.exe" 1 missing-client
NEXUS_FIXTURE_POLICY=1 run "$out/package/manager.exe" 1 missing-client allow-policy
run "$out/token_cancel.exe"
run "$out/token_request_cancel.exe"
run "$out/token_request.exe"
run "$out/token_request.exe" 5 1
run "$out/token_request.exe" 5 2
run "$out/token_request.exe" 0 0 same
run "$out/token_request.exe" 0 0 different
run "$out/token_request.exe" 0 0 handle
for outcome in 1 2 3 4 5 6 7 8 9; do
    run "$out/token_request.exe" "$outcome"
done
run "$out/runtime.exe" 1
printf 'Manager, cancellation, request and runtime fixtures passed.\n'
