#!/bin/sh
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$src/../../../.." && pwd)
out=${1:?output directory required}
build=${2:?Wine build directory required}
mkdir -p "$out/nested"
"$build/tools/winegcc/winegcc" --wine-objdir "$build" -b x86_64-w64-mingw32 -mconsole \
    -I"$build/include" -I"$repo/include" -I"$build/dlls/windows.storage" \
    "$src/storage.c" -o "$out/storage.exe" -lcombase -luuid -lwinecrt0 -lucrtbase -lkernel32 -lntdll
cp "$src/AppxManifest.xml" "$out/AppxManifest.xml"
printf 'asset\000bytes\377' > "$out/nested/data.bin"
