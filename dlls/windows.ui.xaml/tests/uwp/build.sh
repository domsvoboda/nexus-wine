#!/bin/sh
# Build focused WinRT ABI checks against a source-built Wine tree.
set -eu
if [ "$#" -ne 2 ]; then
    echo "Usage: $0 /path/to/output-directory /path/to/wine-build" >&2
    exit 2
fi
out=$1
build=$2
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$src/../../../.." && pwd)
mkdir -p "$out"
for test in data_context_event list_bindable state_trigger composition_brush canvas dispatcher_timer swap_chain_panel frame_factory focus_navigation automation_view auto_rows grid_border stack_panel tool_tip relative_source visual_layout scroll_viewer command_binding storyboard popup keyboard_accelerator grid themes control weak_composition control_template content_presenter control_style gradient access_key border text; do
    "$build/tools/winegcc/winegcc" --wine-objdir "$build" -b x86_64-w64-mingw32 -mconsole \
        -I"$build/dlls/windows.ui.xaml" -I"$build/include" -I"$repo/include" \
        "$src/$test.c" -o "$out/$test.exe" \
        -lcombase -lole32 -luser32 -lgdi32 -luuid -lwinecrt0 -lucrtbase -lkernel32 -lntdll
done
# Include the real independent-input implementation to exercise its private
# cross-thread presentation protocol without requiring a GPU swap chain.
"$build/tools/winegcc/winegcc" --wine-objdir "$build" -b x86_64-w64-mingw32 \
    -D__WINESRC__ -D_MSVCR_VER=0 -I"$build/dlls/windows.ui.xaml" -I"$build/include" \
    -I"$repo/include" -I"$repo/include/msvcrt" "$src/independent_input.c" \
    -o "$out/independent_input.exe" -lcombase -luser32 -luuid -lwinecrt0 -lmsvcrt -lkernel32 -lntdll
# This fixture uses a raw PE entry point so returning leaves a worker alive.
for test in lifecycle_exit application_exit; do
    x86_64-w64-mingw32-gcc -nostartfiles -Wl,-e,lifecycle_entry \
        -I"$build/dlls/windows.ui.xaml" -I"$build/include" -I"$repo/include" \
        "$src/$test.c" -o "$out/$test.exe" \
        -L"$build/dlls/combase/x86_64-windows" -lcombase -lole32 -luuid -lkernel32 -lntdll
done
