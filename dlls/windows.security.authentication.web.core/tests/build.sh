#!/bin/sh
# Build account-free fixtures against a source-built Wine tree.
set -eu
if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "Usage: $0 /path/to/output-directory /path/to/wine-build [x86_64|i386]" >&2
    exit 2
fi
out=$1
build=$2
arch=${3:-x86_64}
case "$arch" in
    x86_64) target=x86_64-w64-mingw32 ;;
    i386) target=i686-w64-mingw32 ;;
    *) echo "Unsupported PE architecture: $arch" >&2; exit 2 ;;
esac
tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
module=$(CDPATH= cd -- "$tests/.." && pwd)
repo=$(CDPATH= cd -- "$module/../.." && pwd)
mkdir -p "$out"
mkdir -p "$out/package"
winegcc=$build/tools/winegcc/winegcc
compile() {
    name=$1
    shift
    "$winegcc" --wine-objdir "$build" -b "$target" -mconsole -D__WINESRC__ -D_UCRT \
        -I"$build/include" -I"$repo/include" -I"$repo/include/msvcrt" "$@" -o "$out/$name.exe" \
        -lcombase -lole32 -luuid -lwinecrt0 -lucrtbase -lkernel32 -lntdll
}
compile abi "$tests/abi.c"
compile response "$module/projection.c" "$module/account.c" "$module/response.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/result.c" "$module/string_map.c" "$tests/response.c"
compile account_lookup "$module/binding.c" "$module/account_lookup.c" "$module/account.c" "$module/response.c" "$module/response_vector.c" "$module/result.c" "$module/empty_responses.c" "$module/string_map.c" "$tests/account_lookup.c"
compile account "$module/account.c" "$module/string_map.c" "$tests/account.c"
compile string_map "$module/string_map.c" "$tests/string_map.c"
compile request "$module/string_map.c" "$module/request.c" "$module/request_body.c" "$module/snapshot.c" "$tests/request.c"
compile request_activation -DTEST_ACTIVATION "$tests/request.c"
compile token_request "$module/binding.c" "$module/account.c" "$module/response.c" "$module/projection.c" "$module/provider.c" "$module/account_lookup.c" "$module/token_async.c" "$module/context.c" "$module/result.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/string_map.c" "$module/snapshot.c" "$module/request_body.c" "$module/runtime.c" "$tests/token_request.c"
compile token_parallel "$module/binding.c" "$module/account.c" "$module/response.c" "$module/projection.c" "$module/provider.c" "$module/account_lookup.c" "$module/token_async.c" "$module/context.c" "$module/result.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/string_map.c" "$module/snapshot.c" "$module/request_body.c" "$tests/token_parallel.c"
compile token_cancel "$module/binding.c" "$module/account.c" "$module/response.c" "$module/projection.c" "$module/provider.c" "$module/account_lookup.c" "$module/token_async.c" "$module/context.c" "$module/result.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/string_map.c" "$module/snapshot.c" "$module/request_body.c" "$module/runtime.c" "$tests/token_cancel.c"
compile token_request_cancel "$module/binding.c" -DTEST_CANCEL_REQUEST "$module/account.c" "$module/response.c" "$module/projection.c" "$module/provider.c" "$module/account_lookup.c" "$module/token_async.c" "$module/context.c" "$module/result.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/string_map.c" "$module/snapshot.c" "$module/request_body.c" "$module/runtime.c" "$tests/token_cancel.c"
compile provider_async "$module/provider_async.c" "$tests/provider_async.c"
compile context "$module/context.c" "$tests/context.c"
compile package/context -DTEST_PACKAGE "$module/context.c" "$tests/context.c"
cp "$tests/AppxManifest.xml" "$tests/xboxservices.config" "$out/package/"
compile package/account_manager "$module/binding.c" "$module/account.c" "$module/manager.c" "$module/provider_async.c" "$module/request.c" "$module/response.c" "$module/projection.c" "$module/account_lookup.c" "$module/token_async.c" "$module/context.c" "$module/result.c" "$module/response_vector.c" "$module/empty_responses.c" "$module/string_map.c" "$module/snapshot.c" "$module/request_body.c" "$module/runtime.c" "$tests/account_manager.c"
compile manager "$tests/manager.c"
compile package/manager "$tests/manager.c"
compile runtime "$module/runtime.c" "$tests/runtime.c"
"$winegcc" --wine-objdir "$build" -b "$target" -D__WINESRC__ -shared \
    -I"$build/include" -I"$repo/include" "$tests/mock_runtime.c" -o "$out/xgameruntime.dll" -lkernel32 -lucrtbase
