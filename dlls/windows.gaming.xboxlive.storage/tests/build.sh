#!/bin/sh
# Standalone, account-free fixtures against a source-built Wine tree.
set -eu
[ "$#" -eq 2 ] || { echo "Usage: $0 OUTPUT_DIRECTORY WINE_BUILD" >&2; exit 2; }
out=$1
build=$2
tests=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
module=$(CDPATH= cd -- "$tests/.." && pwd)
repo=$(CDPATH= cd -- "$module/../.." && pwd)
mkdir -p "$out"
compile() {
    name=$1
    shift
    "$build/tools/winegcc/winegcc" --wine-objdir "$build" -b x86_64-w64-mingw32 \
        -D__WINESRC__ -D_MSVCR_VER=0 -DSTANDALONE -I"$build/include" -I"$repo/include" -I"$repo/include/msvcrt" \
        "$@" -o "$out/$name.exe" -lcombase -luuid -lwinecrt0 -lmsvcrt -lkernel32 -lntdll
}
compile provider "$tests/provider.c"
compile runtime "$tests/runtime.c"
compile async "$module/async.c" "$tests/async.c"
compile vector "$module/vector.c" "$tests/vector.c"
compile result "$module/result.c" "$tests/result.c"

compile read "$module/read.c" "$module/blob_map.c" "$module/vector.c" "$module/async.c" "$module/result.c" "$tests/read.c"

compile submit "$module/submit.c" "$module/container.c" "$module/blob_info.c" "$module/container_info.c" "$module/query.c" "$module/read.c" "$module/blob_map.c" "$module/vector.c" "$module/async.c" "$module/result.c" "$tests/submit.c"
compile blob_query "$module/container.c" "$module/blob_info.c" "$module/container_info.c" "$module/query.c" "$module/vector.c" "$module/async.c" "$module/result.c" "$tests/blob_query.c"

compile container_query "$module/provider.c" "$module/blob_info.c" "$module/container_info.c" "$module/query.c" "$module/vector.c" "$module/async.c" "$module/result.c" "$tests/container_query.c" -ladvapi32
