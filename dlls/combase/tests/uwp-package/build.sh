#!/bin/sh
set -eu
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
out=${1:-/tmp/uwp-package-activation}
mkdir -p "$out"
x86_64-w64-mingw32-gcc -o "$out/activation.exe" "$src/activation.c" -lruntimeobject -lole32 -luuid
x86_64-w64-mingw32-gcc -shared -o "$out/factory.dll" "$src/factory.c" -lruntimeobject -lole32 -luuid
cp "$src/AppxManifest.xml" "$out/AppxManifest.xml"
mkdir -p "$out/framework" "$out/unrelated"
cp "$out/factory.dll" "$out/framework/factory.dll"
cp "$out/factory.dll" "$out/unrelated/factory.dll"
cp "$src/framework-manifest.xml" "$out/framework/AppxManifest.xml"
cp "$src/unrelated-manifest.xml" "$out/unrelated/AppxManifest.xml"
x86_64-w64-mingw32-gcc -o "$out/framework.exe" "$src/framework.c" -lruntimeobject -lole32 -luuid
x86_64-w64-mingw32-gcc -o "$out/packaged_library.exe" "$src/packaged_library.c"
mkdir -p "$out/loader/framework" "$out/loader/nested" "$out/loader/unrelated"
cp "$src/AppxManifest.xml" "$out/loader/AppxManifest.xml"
cp "$out/packaged_library.exe" "$out/loader/"
cp "$out/factory.dll" "$out/loader/factory.dll"
mkdir -p "$out/loader/modules.with.dots"
cp "$out/factory.dll" "$out/loader/modules.with.dots/nested.dll"
printf 'not a PE file' > "$out/loader/broken.dll"
cp "$src/loader-framework-manifest.xml" "$out/loader/framework/AppxManifest.xml"
cp "$src/loader-nested-manifest.xml" "$out/loader/nested/AppxManifest.xml"
cp "$src/unrelated-manifest.xml" "$out/loader/unrelated/AppxManifest.xml"
cp "$out/factory.dll" "$out/loader/framework/dependency.dll"
cp "$out/factory.dll" "$out/loader/framework/factory.dll"
cp "$out/factory.dll" "$out/loader/framework/broken.dll"
cp "$out/factory.dll" "$out/loader/nested/nested.dll"
cp "$out/factory.dll" "$out/loader/unrelated/dependency.dll"
cp "$out/factory.dll" "$out/loader/unrelated/undeclared.dll"
for variant in publisher version architecture framework malformed; do
    mkdir -p "$out/loader/invalid-$variant"
    case $variant in
        publisher) expression='s/CN=NexusWine/CN=Other/g' ;;
        version) expression='s/Version="1.2.0.0"/Version="0.1.0.0"/' ;;
        architecture) expression='s/ProcessorArchitecture="x64"/ProcessorArchitecture="x86"/' ;;
        framework) expression='s/<Framework>true/<Framework>false/' ;;
        malformed) expression='s@</Framework>@</Invalid>@' ;;
    esac
    sed "$expression" "$src/loader-framework-manifest.xml" > "$out/loader/invalid-$variant/AppxManifest.xml"
    cp "$out/factory.dll" "$out/loader/invalid-$variant/dependency.dll"
done
if [ "${2:-}" ]; then
    build=$2
    repo=$(CDPATH= cd -- "$src/../../../.." && pwd)
    "$build/tools/winegcc/winegcc" --wine-objdir "$build" -b x86_64-w64-mingw32 -mconsole \
        -I"$build/include" -I"$repo/include" "$src/settings.c" -o "$out/settings.exe" \
        -lcombase -luuid -lwinecrt0 -lucrtbase -lkernel32 -lntdll
fi
