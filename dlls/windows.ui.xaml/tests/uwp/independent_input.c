/* Cross-thread capture against the actual independent-input implementation. */
#include "initguid.h"
#include "../../independent_input.c"
#include <stdio.h>

static HANDLE ready;
static HWND presentation, other;
static unsigned checks, failures;
#define CHECK(value) do { ++checks; if (!(value)) { ++failures; printf("FAIL line %u\n", __LINE__); } } while (0)
#define WM_TEST_STEAL_CAPTURE (WM_APP + 1)

static LRESULT CALLBACK presentation_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_WINE_INDEPENDENT_CAPTURE) return uwp_window_capture(window, wparam);
    if (message == WM_TEST_STEAL_CAPTURE) { SetCapture(other); return 0; }
    if (message == WM_CLOSE) { DestroyWindow(other); DestroyWindow(window); PostQuitMessage(0); return 0; }
    return DefWindowProcW(window, message, wparam, lparam);
}
static DWORD WINAPI presentation_thread(void *unused)
{
    WNDCLASSW cls = {0};
    MSG message;
    cls.lpfnWndProc = presentation_proc;
    cls.lpszClassName = L"IndependentInputCaptureFixture";
    RegisterClassW(&cls);
    presentation = CreateWindowExW(0, cls.lpszClassName, L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    other = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    SetEvent(ready);
    if (presentation && other)
        while (GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}
int main(void)
{
    struct input_source source = {0};
    GUITHREADINFO info = {sizeof(info)};
    DWORD owner;
    HANDLE thread;
    boolean captured = TRUE;
    CHECK(!!(ready = CreateEventW(NULL, TRUE, FALSE, NULL)));
    CHECK(!!(thread = CreateThread(NULL, 0, presentation_thread, NULL, 0, &owner)));
    CHECK(WaitForSingleObject(ready, 10000) == WAIT_OBJECT_0);
    if (!presentation || !other) return 2;
    source.presentation = presentation;
    CHECK(owner != GetCurrentThreadId());
    CHECK(ptr_has_capture(&source.pointer, &captured) == S_OK && !captured);
    CHECK(ptr_set_capture(&source.pointer) == S_OK);
    CHECK(GetGUIThreadInfo(owner, &info) && info.hwndCapture == presentation);
    CHECK(ptr_has_capture(&source.pointer, &captured) == S_OK && captured);
    CHECK(ptr_release_capture(&source.pointer) == S_OK);
    CHECK(GetGUIThreadInfo(owner, &info) && !info.hwndCapture);
    CHECK(ptr_has_capture(&source.pointer, &captured) == S_OK && !captured);
    CHECK(ptr_set_capture(&source.pointer) == S_OK);
    SendMessageW(presentation, WM_TEST_STEAL_CAPTURE, 0, 0);
    CHECK(ptr_has_capture(&source.pointer, &captured) == S_OK && !captured);
    CHECK(ptr_release_capture(&source.pointer) == S_OK);
    CHECK(GetGUIThreadInfo(owner, &info) && info.hwndCapture == other);
    PostMessageW(presentation, WM_CLOSE, 0, 0);
    CHECK(WaitForSingleObject(thread, 10000) == WAIT_OBJECT_0);
    CHECK(FAILED(ptr_set_capture(&source.pointer)));
    CHECK(FAILED(ptr_release_capture(&source.pointer)));
    CHECK(FAILED(ptr_has_capture(&source.pointer, &captured)) && !captured);
    CloseHandle(thread); CloseHandle(ready);
    printf("CAPTURE checks=%u failures=%u\n", checks, failures);
    return failures ? 1 : 0;
}
