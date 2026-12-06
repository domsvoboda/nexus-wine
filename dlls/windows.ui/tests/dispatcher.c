/* CoreDispatcher idle work. SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#include "windows.ui.core.h"
#include "windows.ui.input.h"
#include "wine/test.h"

static LONG refs = 1, calls;
static DWORD owner;
static HRESULT WINAPI idle_query(IIdleDispatchedHandler *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IIdleDispatchedHandler)) return E_NOINTERFACE;
    *out = iface; IIdleDispatchedHandler_AddRef(iface); return S_OK;
}
static ULONG WINAPI idle_addref(IIdleDispatchedHandler *iface) { return InterlockedIncrement(&refs); }
static ULONG WINAPI idle_release(IIdleDispatchedHandler *iface) { return InterlockedDecrement(&refs); }
static HRESULT WINAPI idle_invoke(IIdleDispatchedHandler *iface, IIdleDispatchedHandlerArgs *args)
{
    boolean idle = FALSE;
    HRESULT hr;
    ok(GetCurrentThreadId() == owner, "Callback ran on another thread\n");
    ok(args != NULL, "Missing idle arguments\n");
    if (args)
    {
        hr = IIdleDispatchedHandlerArgs_get_IsDispatcherIdle(args, &idle);
        ok(hr == S_OK && idle, "Idle state: %#lx, %u\n", hr, idle);
    }
    calls++;
    return S_OK;
}
static const IIdleDispatchedHandlerVtbl idle_vtbl = {idle_query, idle_addref, idle_release, idle_invoke};
static IIdleDispatchedHandler handler = {&idle_vtbl};


static LONG accelerator_calls;
static HRESULT WINAPI accelerator_query(ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs)) return E_NOINTERFACE;
    *out = iface; return S_OK;
}
static ULONG WINAPI accelerator_addref(ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *iface) { return 2; }
static ULONG WINAPI accelerator_release(ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *iface) { return 1; }
static HRESULT WINAPI accelerator_invoke(ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *iface,
        ICoreDispatcher *sender, IAcceleratorKeyEventArgs *args)
{
    IAcceleratorKeyEventArgs2 *extended = NULL;
    ICoreWindowEventArgs *handled;
    IUnknown *left, *right;
    HSTRING device = (HSTRING)0xdeadbeef;
    HRESULT hr;
    boolean value = FALSE;
    ++accelerator_calls;
    hr = IAcceleratorKeyEventArgs_QueryInterface(args, &IID_IAcceleratorKeyEventArgs2, (void **)&extended);
    ok(hr == S_OK && extended, "Accelerator DeviceId interface: %#lx\n", hr);
    if (FAILED(hr)) return S_OK;
    hr = IAcceleratorKeyEventArgs2_get_DeviceId(extended, NULL);
    ok(hr == E_POINTER, "DeviceId null output: %#lx\n", hr);
    hr = IAcceleratorKeyEventArgs2_get_DeviceId(extended, &device);
    ok(hr == S_OK && !WindowsGetStringLen(device), "Keyboard DeviceId: %#lx\n", hr);
    if (SUCCEEDED(hr)) WindowsDeleteString(device);
    IAcceleratorKeyEventArgs_QueryInterface(args, &IID_IUnknown, (void **)&left);
    IAcceleratorKeyEventArgs2_QueryInterface(extended, &IID_IUnknown, (void **)&right);
    ok(left == right, "Extended interface changed COM identity\n");
    IUnknown_Release(left); IUnknown_Release(right);
    hr = IAcceleratorKeyEventArgs2_QueryInterface(extended, &IID_ICoreWindowEventArgs, (void **)&handled);
    ok(hr == S_OK, "Extended event Handled interface: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        ICoreWindowEventArgs_put_Handled(handled, TRUE);
        ICoreWindowEventArgs_get_Handled(handled, &value);
        ok(value, "Handled state not shared\n");
        ICoreWindowEventArgs_Release(handled);
    }
    IAcceleratorKeyEventArgs2_Release(extended);
    return S_OK;
}
static const ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgsVtbl accelerator_vtbl =
    {accelerator_query, accelerator_addref, accelerator_release, accelerator_invoke};
static BOOL CALLBACK find_core_window(HWND hwnd, LPARAM arg)
{
    WCHAR name[64];
    GetClassNameW(hwnd, name, ARRAY_SIZE(name));
    if (lstrcmpW(name, L"WineUwpCoreWindow")) return TRUE;
    *(HWND *)arg = hwnd;
    return FALSE;
}
static void test_accelerator_device(ICoreDispatcher *dispatcher)
{
    ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs handler = {&accelerator_vtbl};
    ICoreAcceleratorKeys *keys;
    EventRegistrationToken token;
    HRESULT hr = ICoreDispatcher_QueryInterface(dispatcher, &IID_ICoreAcceleratorKeys, (void **)&keys);
    ok(hr == S_OK, "Accelerator keys: %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = ICoreAcceleratorKeys_add_AcceleratorKeyActivated(keys, &handler, &token);
    ok(hr == S_OK, "Register accelerator: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        HWND hwnd = NULL;
        EnumThreadWindows(GetCurrentThreadId(), find_core_window, (LPARAM)&hwnd);
        ok(hwnd != NULL, "CoreWindow HWND missing\n");
        SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 1);
        SendMessageW(hwnd, WM_KEYUP, VK_RETURN, (LPARAM)0xc0000001);
        ok(accelerator_calls == 2, "Accelerator callbacks: %ld\n", accelerator_calls);
        ICoreAcceleratorKeys_remove_AcceleratorKeyActivated(keys, token);
    }
    ICoreAcceleratorKeys_Release(keys);
}

static void test_pointer_position(ICoreWindow *window)
{
    ICoreWindow2 *extended = NULL;
    Point position = {25, 35}, result = {0};
    HRESULT hr = ICoreWindow_QueryInterface(window, &IID_ICoreWindow2, (void **)&extended);
    ok(hr == S_OK && extended, "Pointer positioning interface: %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = ICoreWindow2_put_PointerPosition(extended, position);
    ok(hr == S_OK, "Set pointer position: %#lx\n", hr);
    hr = ICoreWindow_get_PointerPosition(window, &result);
    ok(hr == S_OK && result.X == position.X && result.Y == position.Y,
       "Pointer position: %#lx, %f %f\n", hr, result.X, result.Y);
    ICoreWindow2_Release(extended);
}

static unsigned int pointer_calls;
static PointerUpdateKind expected_update;
static HRESULT WINAPI pointer_query(ITypedEventHandler_CoreWindow_PointerEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = iface;
    return S_OK;
}
static ULONG WINAPI pointer_addref(ITypedEventHandler_CoreWindow_PointerEventArgs *iface) { return 2; }
static ULONG WINAPI pointer_release(ITypedEventHandler_CoreWindow_PointerEventArgs *iface) { return 1; }
static HRESULT WINAPI pointer_invoke(ITypedEventHandler_CoreWindow_PointerEventArgs *iface,
        ICoreWindow *sender, IPointerEventArgs *args)
{
    IPointerPoint *point;
    IPointerPointProperties *properties;
    PointerUpdateKind update = PointerUpdateKind_Other;
    HRESULT hr;
    ++pointer_calls;
    hr = IPointerEventArgs_get_CurrentPoint(args, &point);
    ok(hr == S_OK, "Current pointer point: %#lx\n", hr);
    if (FAILED(hr)) return S_OK;
    hr = IPointerPoint_get_Properties(point, &properties);
    ok(hr == S_OK, "Pointer properties: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IPointerPointProperties_get_PointerUpdateKind(properties, &update);
        ok(hr == S_OK && update == expected_update, "Pointer update: %#lx, %u expected %u\n",
           hr, update, expected_update);
        IPointerPointProperties_Release(properties);
    }
    IPointerPoint_Release(point);
    return S_OK;
}
static const ITypedEventHandler_CoreWindow_PointerEventArgsVtbl pointer_vtbl =
    {pointer_query, pointer_addref, pointer_release, pointer_invoke};
static void test_pointer_updates(ICoreWindow *window)
{
    static const struct {UINT message; PointerUpdateKind kind;} cases[] =
    {
        {WM_LBUTTONDOWN, PointerUpdateKind_LeftButtonPressed},
        {WM_LBUTTONUP, PointerUpdateKind_LeftButtonReleased},
        {WM_RBUTTONDOWN, PointerUpdateKind_RightButtonPressed},
        {WM_RBUTTONUP, PointerUpdateKind_RightButtonReleased},
        {WM_MBUTTONDOWN, PointerUpdateKind_MiddleButtonPressed},
        {WM_MBUTTONUP, PointerUpdateKind_MiddleButtonReleased},
    };
    ITypedEventHandler_CoreWindow_PointerEventArgs handler = {&pointer_vtbl};
    EventRegistrationToken pressed, released;
    HWND hwnd = NULL;
    unsigned int i;
    HRESULT hr;
    EnumThreadWindows(GetCurrentThreadId(), find_core_window, (LPARAM)&hwnd);
    hr = ICoreWindow_add_PointerPressed(window, &handler, &pressed);
    ok(hr == S_OK, "Register pointer press: %#lx\n", hr);
    hr = ICoreWindow_add_PointerReleased(window, &handler, &released);
    ok(hr == S_OK, "Register pointer release: %#lx\n", hr);
    for (i = 0; i < ARRAY_SIZE(cases); ++i)
    {
        expected_update = cases[i].kind;
        SendMessageW(hwnd, cases[i].message, 0, MAKELPARAM(25, 35));
    }
    ok(pointer_calls == ARRAY_SIZE(cases), "Pointer callbacks: %u\n", pointer_calls);
    ICoreWindow_remove_PointerPressed(window, pressed);
    ICoreWindow_remove_PointerReleased(window, released);
}

START_TEST(dispatcher)
{
    HRESULT (WINAPI *create)(ICoreWindow **);
    HMODULE module;
    ICoreWindow *window;
    ICoreDispatcher *dispatcher;
    IAsyncAction *action = NULL;
    IAsyncInfo *info;
    AsyncStatus status;
    HRESULT hr;
    int i;
    RoInitialize(RO_INIT_SINGLETHREADED);
    owner = GetCurrentThreadId();
    module = LoadLibraryW(L"windows.ui.dll");
    create = (void *)GetProcAddress(module, "__wine_create_core_window");
    if (!create) { win_skip("Wine CoreWindow fixture entry unavailable\n"); return; }
    hr = create(&window);
    ok(hr == S_OK, "Create CoreWindow: %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = ICoreWindow_get_Dispatcher(window, &dispatcher);
    ok(hr == S_OK, "Get dispatcher: %#lx\n", hr);
    hr = ICoreDispatcher_RunIdleAsync(dispatcher, &handler, &action);
    ok(hr == S_OK && action, "RunIdleAsync: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        ok(!calls, "Callback ran synchronously\n");
        IAsyncAction_QueryInterface(action, &IID_IAsyncInfo, (void **)&info);
        IAsyncInfo_get_Status(info, &status);
        ok(status == Started, "Initial status: %u\n", status);
        for (i = 0; i < 100 && !calls; i++)
        {
            MsgWaitForMultipleObjectsEx(0, NULL, 20, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            ICoreDispatcher_ProcessEvents(dispatcher, CoreProcessEventsOption_ProcessOneIfPresent);
        }
        ok(calls == 1, "Idle callback count: %ld\n", calls);
        IAsyncInfo_get_Status(info, &status);
        ok(status == Completed, "Final status: %u\n", status);
        hr = IAsyncAction_GetResults(action);
        ok(hr == S_OK, "GetResults: %#lx\n", hr);
        IAsyncInfo_Release(info);
        IAsyncAction_Release(action);
        ok(refs == 1, "Handler reference leaked: %ld\n", refs);
    }
    hr = ICoreDispatcher_RunIdleAsync(dispatcher, &handler, &action);
    ok(hr == S_OK, "Queue canceled idle work: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        IAsyncAction_QueryInterface(action, &IID_IAsyncInfo, (void **)&info);
        hr = IAsyncInfo_Cancel(info);
        ok(hr == S_OK, "Cancel idle work: %#lx\n", hr);
        IAsyncInfo_get_Status(info, &status);
        ok(status == Canceled, "Canceled status: %u\n", status);
        for (i = 0; i < 4; i++)
        {
            MsgWaitForMultipleObjectsEx(0, NULL, 20, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            ICoreDispatcher_ProcessEvents(dispatcher, CoreProcessEventsOption_ProcessOneIfPresent);
        }
        ok(calls == 1, "Canceled callback ran: %ld\n", calls);
        IAsyncInfo_Release(info);
        IAsyncAction_Release(action);
    }
    test_accelerator_device(dispatcher);
    test_pointer_position(window);
    test_pointer_updates(window);
    ICoreDispatcher_Release(dispatcher);
    ICoreWindow_Close(window);
    ICoreWindow_Release(window);
    FreeLibrary(module);
    RoUninitialize();
}
