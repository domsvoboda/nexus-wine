/* Per-window Windows.UI.ViewManagement.ApplicationView support. */
#define WIDL_using_Windows_UI_Core
#include "private.h"
WINE_DEFAULT_DEBUG_CHANNEL(twinapi);
#include <stdlib.h>
#include "roapi.h"
#include "windows.ui.core.h"
#include "wine/uwp_window.h"

struct view
{
    IApplicationView iface;
    IApplicationView2 view2;
    IApplicationView3 view3;
    IApplicationView4 view4;
    LONG ref;
    ICoreWindow *window;
};
static struct view *view_from_iface(IApplicationView *iface)
{ return CONTAINING_RECORD(iface, struct view, iface); }
static HRESULT WINAPI view_query(IApplicationView *iface, REFIID iid, void **out)
{
    struct view *view = view_from_iface(iface);
    TRACE("ApplicationView %p iid %s\n", iface, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IApplicationView)) *out = &view->iface;
    else if (IsEqualGUID(iid, &IID_IApplicationView2)) *out = &view->view2;
    else if (IsEqualGUID(iid, &IID_IApplicationView3)) *out = &view->view3;
    else if (IsEqualGUID(iid, &IID_IApplicationView4)) *out = &view->view4;
    else return E_NOINTERFACE;
    IApplicationView_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI view_addref(IApplicationView *iface) { return InterlockedIncrement(&view_from_iface(iface)->ref); }
static ULONG WINAPI view_release(IApplicationView *iface)
{
    struct view *view = view_from_iface(iface);
    ULONG ref = InterlockedDecrement(&view->ref);
    if (!ref) { ICoreWindow_Release(view->window); free(view); }
    return ref;
}
static HRESULT WINAPI view_iids(IApplicationView *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI view_name(IApplicationView *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.ViewManagement.ApplicationView"; if (!name) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value) - 1, name); }
static HRESULT WINAPI view_trust(IApplicationView *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI view_orientation(IApplicationView *iface, ApplicationViewOrientation *out) { return E_NOTIMPL; }
static HRESULT WINAPI view_bool(IApplicationView *iface, boolean *out) { return E_NOTIMPL; }
static HRESULT WINAPI view_set_bool(IApplicationView *iface, boolean value) { return E_NOTIMPL; }
static HRESULT get_window_handle(ICoreWindow *window, HWND *hwnd)
{
    struct uwp_window_interop *interop;
    HRESULT hr;

    if (FAILED(hr = ICoreWindow_QueryInterface(window, &uwp_core_window_interop_iid, (void **)&interop))) return hr;
    hr = interop->lpVtbl->get_WindowHandle(interop, hwnd);
    interop->lpVtbl->Release(interop);
    return hr;
}

static HRESULT WINAPI view_set_title(IApplicationView *iface, HSTRING value)
{
    HWND hwnd;
    HRESULT hr;

    if (FAILED(hr = get_window_handle(view_from_iface(iface)->window, &hwnd))) return hr;
    if (!SetWindowTextW(hwnd, WindowsGetStringRawBuffer(value, NULL)))
        return HRESULT_FROM_WIN32(GetLastError());
    return S_OK;
}

static HRESULT WINAPI view_get_title(IApplicationView *iface, HSTRING *out)
{
    WCHAR *text;
    HWND hwnd;
    int len;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = get_window_handle(view_from_iface(iface)->window, &hwnd))) return hr;
    SetLastError(ERROR_SUCCESS);
    len = GetWindowTextLengthW(hwnd);
    if (!len && GetLastError()) return HRESULT_FROM_WIN32(GetLastError());
    if (!(text = malloc(((size_t)len + 1) * sizeof(*text)))) return E_OUTOFMEMORY;
    SetLastError(ERROR_SUCCESS);
    len = GetWindowTextW(hwnd, text, len + 1);
    hr = !len && GetLastError() ? HRESULT_FROM_WIN32(GetLastError()) : WindowsCreateString(text, len, out);
    free(text);
    return hr;
}

HRESULT application_view_id_for_window(ICoreWindow *window, INT32 *out)
{
    HWND hwnd;
    HRESULT hr;

    if (!window || !out) return E_POINTER;
    *out = 0;
    if (SUCCEEDED(hr = get_window_handle(window, &hwnd))) *out = HandleToUlong(hwnd);
    return hr;
}
static HRESULT WINAPI view_id(IApplicationView *iface, INT32 *out) { return application_view_id_for_window(view_from_iface(iface)->window, out); }
static HRESULT WINAPI view_add(IApplicationView *iface, ITypedEventHandler_ApplicationView_ApplicationViewConsolidatedEventArgs *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI view_remove(IApplicationView *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT view_adjacent_edge(IApplicationView *iface, BOOL left, boolean *out)
{
    struct view *view = view_from_iface(iface);
    MONITORINFO monitor = {sizeof(monitor)};
    RECT bounds;
    HWND hwnd;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = FALSE;
    if (FAILED(hr = get_window_handle(view->window, &hwnd))) return hr;
    if (!GetWindowRect(hwnd, &bounds) || !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
        return HRESULT_FROM_WIN32(GetLastError());
    *out = left ? bounds.left <= monitor.rcMonitor.left : bounds.right >= monitor.rcMonitor.right;
    return S_OK;
}
static HRESULT WINAPI view_adjacent_left(IApplicationView *iface, boolean *out) { return view_adjacent_edge(iface, TRUE, out); }
static HRESULT WINAPI view_adjacent_right(IApplicationView *iface, boolean *out) { return view_adjacent_edge(iface, FALSE, out); }
static HRESULT view3_change_fullscreen(IApplicationView3 *iface, int operation, boolean *out);
static HRESULT WINAPI view_fullscreen(IApplicationView *iface, boolean *out)
{
    return view3_change_fullscreen(&view_from_iface(iface)->view3, 0, out);
}

static const IApplicationViewVtbl view_vtbl = {view_query, view_addref, view_release, view_iids, view_name, view_trust,
    view_orientation, view_adjacent_left, view_adjacent_right, view_fullscreen, view_bool, view_bool, view_set_bool, view_set_title,
    view_get_title, view_id, view_add, view_remove};
DEFINE_IINSPECTABLE_(view2, IApplicationView2, struct view, view_from_view2, view2, &impl->iface)
static HRESULT view2_overlays(IApplicationView2 *iface, boolean *value, BOOL set)
{
    struct view *view = view_from_view2(iface);
    HRESULT (WINAPI *overlays)(ICoreWindow *, boolean *, BOOL);
    HMODULE module = GetModuleHandleW(L"windows.ui.dll");
    if (!value) return E_POINTER;
    if (!module || !(overlays = (void *)GetProcAddress(module, "__wine_core_window_suppress_overlays"))) return E_NOTIMPL;
    return overlays(view->window, value, set);
}
/* Windows desktop does not display the mobile overlays controlled by this property. */
static HRESULT WINAPI view2_get_overlays(IApplicationView2 *iface, boolean *value) { return view2_overlays(iface, value, FALSE); }
static HRESULT WINAPI view2_put_overlays(IApplicationView2 *iface, boolean value) { return view2_overlays(iface, &value, TRUE); }
static HRESULT WINAPI view2_bounds(IApplicationView2 *iface, Rect *value)
{
    /* Desktop CoreWindows have no mobile system overlays obscuring the client. */
    return ICoreWindow_get_Bounds(view_from_view2(iface)->window, value);
}
static HRESULT WINAPI view2_add(IApplicationView2 *iface, ITypedEventHandler_ApplicationView_IInspectable *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI view2_remove(IApplicationView2 *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI view2_set_mode(IApplicationView2 *iface, ApplicationViewBoundsMode mode, boolean *success) { return E_NOTIMPL; }
static HRESULT WINAPI view2_get_mode(IApplicationView2 *iface, ApplicationViewBoundsMode *value) { return E_NOTIMPL; }
static const IApplicationView2Vtbl view2_vtbl = {view2_QueryInterface, view2_AddRef, view2_Release,
    view2_GetIids, view2_GetRuntimeClassName, view2_GetTrustLevel, view2_get_overlays, view2_put_overlays,
    view2_bounds, view2_add, view2_remove, view2_set_mode, view2_get_mode};

DEFINE_IINSPECTABLE_(view3, IApplicationView3, struct view, view_from_view3, view3, &impl->iface)
struct application_titlebar
{
    IApplicationViewTitleBar iface;
    LONG ref;
    __FIReference_1_Color *colors[12];
};
static struct application_titlebar *titlebar_from_iface(IApplicationViewTitleBar *iface)
{ return CONTAINING_RECORD(iface, struct application_titlebar, iface); }
static HRESULT WINAPI titlebar_query(IApplicationViewTitleBar *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IApplicationViewTitleBar) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = iface; IApplicationViewTitleBar_AddRef(iface); return S_OK;
}
static ULONG WINAPI titlebar_addref(IApplicationViewTitleBar *iface) { return InterlockedIncrement(&titlebar_from_iface(iface)->ref); }
static ULONG WINAPI titlebar_release(IApplicationViewTitleBar *iface)
{
    struct application_titlebar *bar = titlebar_from_iface(iface);
    ULONG ref = InterlockedDecrement(&bar->ref);
    unsigned int i;
    if (!ref) { for (i = 0; i < ARRAY_SIZE(bar->colors); ++i) if (bar->colors[i]) IInspectable_Release((IInspectable *)bar->colors[i]); free(bar); }
    return ref;
}
static HRESULT WINAPI titlebar_iids(IApplicationViewTitleBar *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI titlebar_name(IApplicationViewTitleBar *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.ViewManagement.ApplicationViewTitleBar"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI titlebar_trust(IApplicationViewTitleBar *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define TITLEBAR_COLOR(name, index) \
static HRESULT WINAPI titlebar_put_##name(IApplicationViewTitleBar *iface, __FIReference_1_Color *value) \
{ struct application_titlebar *bar = titlebar_from_iface(iface); if (value) IInspectable_AddRef((IInspectable *)value); if (bar->colors[index]) IInspectable_Release((IInspectable *)bar->colors[index]); bar->colors[index] = value; return S_OK; } \
static HRESULT WINAPI titlebar_get_##name(IApplicationViewTitleBar *iface, __FIReference_1_Color **out) \
{ if (!out) return E_POINTER; *out = titlebar_from_iface(iface)->colors[index]; if (*out) IInspectable_AddRef((IInspectable *)*out); return S_OK; }
TITLEBAR_COLOR(foreground, 0)
TITLEBAR_COLOR(background, 1)
TITLEBAR_COLOR(button_foreground, 2)
TITLEBAR_COLOR(button_background, 3)
TITLEBAR_COLOR(hover_foreground, 4)
TITLEBAR_COLOR(hover_background, 5)
TITLEBAR_COLOR(pressed_foreground, 6)
TITLEBAR_COLOR(pressed_background, 7)
TITLEBAR_COLOR(inactive_foreground, 8)
TITLEBAR_COLOR(inactive_background, 9)
TITLEBAR_COLOR(button_inactive_foreground, 10)
TITLEBAR_COLOR(button_inactive_background, 11)
#undef TITLEBAR_COLOR
static const IApplicationViewTitleBarVtbl titlebar_vtbl = {titlebar_query, titlebar_addref, titlebar_release,
    titlebar_iids, titlebar_name, titlebar_trust, titlebar_put_foreground, titlebar_get_foreground,
    titlebar_put_background, titlebar_get_background, titlebar_put_button_foreground, titlebar_get_button_foreground,
    titlebar_put_button_background, titlebar_get_button_background, titlebar_put_hover_foreground, titlebar_get_hover_foreground,
    titlebar_put_hover_background, titlebar_get_hover_background, titlebar_put_pressed_foreground, titlebar_get_pressed_foreground,
    titlebar_put_pressed_background, titlebar_get_pressed_background, titlebar_put_inactive_foreground, titlebar_get_inactive_foreground,
    titlebar_put_inactive_background, titlebar_get_inactive_background, titlebar_put_button_inactive_foreground, titlebar_get_button_inactive_foreground,
    titlebar_put_button_inactive_background, titlebar_get_button_inactive_background};
static HRESULT WINAPI view3_titlebar(IApplicationView3 *iface, IApplicationViewTitleBar **out)
{
    struct view *view = view_from_view3(iface);
    HRESULT (WINAPI *get_titlebar)(ICoreWindow *, IInspectable *, IInspectable **);
    HMODULE module = GetModuleHandleW(L"windows.ui.dll");
    struct application_titlebar *candidate;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!module || !(get_titlebar = (void *)GetProcAddress(module, "__wine_core_window_titlebar"))) return E_NOTIMPL;
    if (!(candidate = calloc(1, sizeof(*candidate)))) return E_OUTOFMEMORY;
    candidate->iface.lpVtbl = &titlebar_vtbl; candidate->ref = 1;
    hr = get_titlebar(view->window, (IInspectable *)&candidate->iface, (IInspectable **)out);
    IApplicationViewTitleBar_Release(&candidate->iface);
    return hr;
}
static const WCHAR overlay_mode_property[] = L"Wine.ApplicationView.FullScreenSystemOverlayMode";
static HRESULT view3_overlay_window(IApplicationView3 *iface, HWND *hwnd)
{
    struct uwp_window_interop *interop;
    HRESULT hr;
    hr = ICoreWindow_QueryInterface(view_from_view3(iface)->window, &uwp_core_window_interop_iid, (void **)&interop);
    if (FAILED(hr)) return hr;
    hr = interop->lpVtbl->get_WindowHandle(interop, hwnd);
    interop->lpVtbl->Release(interop);
    return hr;
}
static HRESULT WINAPI view3_get_overlay(IApplicationView3 *iface, FullScreenSystemOverlayMode *out)
{
    HWND hwnd;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (FAILED(hr = view3_overlay_window(iface, &hwnd))) return hr;
    *out = (FullScreenSystemOverlayMode)(ULONG_PTR)GetPropW(hwnd, overlay_mode_property);
    return S_OK;
}
static HRESULT WINAPI view3_set_overlay(IApplicationView3 *iface, FullScreenSystemOverlayMode value)
{
    HWND hwnd;
    HRESULT hr;
    if (value != FullScreenSystemOverlayMode_Standard && value != FullScreenSystemOverlayMode_Minimal) return E_INVALIDARG;
    if (FAILED(hr = view3_overlay_window(iface, &hwnd))) return hr;
    /* There is no desktop shell overlay to hide; retain the preference per window. */
    return SetPropW(hwnd, overlay_mode_property, (HANDLE)(ULONG_PTR)value) ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}
static HRESULT view3_change_fullscreen(IApplicationView3 *iface, int operation, boolean *out)
{
    struct view *view = view_from_view3(iface);
    HRESULT (WINAPI *fullscreen)(ICoreWindow *, int, boolean *);
    HMODULE module = GetModuleHandleW(L"windows.ui.dll");
    if (!out) return E_POINTER;
    if (!module || !(fullscreen = (void *)GetProcAddress(module, "__wine_core_window_fullscreen"))) return E_NOTIMPL;
    return fullscreen(view->window, operation, out);
}
static HRESULT WINAPI view3_fullscreen(IApplicationView3 *iface, boolean *out) { return view3_change_fullscreen(iface, 0, out); }
static HRESULT WINAPI view3_enter(IApplicationView3 *iface, boolean *out) { return view3_change_fullscreen(iface, 1, out); }
static HRESULT WINAPI view3_exit(IApplicationView3 *iface) { boolean result; return view3_change_fullscreen(iface, 2, &result); }
static HRESULT WINAPI view3_show_overlays(IApplicationView3 *iface) { return E_NOTIMPL; }
static HRESULT WINAPI view3_resize(IApplicationView3 *iface, Size size, boolean *out)
{
    struct view *view = view_from_view3(iface);
    HRESULT (WINAPI *resize)(ICoreWindow *, const Size *, boolean *);
    HMODULE module = GetModuleHandleW(L"windows.ui.dll");
    if (!out) return E_POINTER;
    *out = FALSE;
    if (!module || !(resize = (void *)GetProcAddress(module, "__wine_resize_core_window"))) return E_NOTIMPL;
    return resize(view->window, &size, out);
}
static HRESULT WINAPI view3_min_size(IApplicationView3 *iface, Size size)
{
    struct view *view = view_from_view3(iface);
    HRESULT (WINAPI *set_min_size)(ICoreWindow *, const Size *);
    HMODULE module = GetModuleHandleW(L"windows.ui.dll");
    if (!module || !(set_min_size = (void *)GetProcAddress(module, "__wine_set_core_window_min_size"))) return E_NOTIMPL;
    return set_min_size(view->window, &size);
}
static const IApplicationView3Vtbl view3_vtbl = {view3_QueryInterface, view3_AddRef, view3_Release,
    view3_GetIids, view3_GetRuntimeClassName, view3_GetTrustLevel, view3_titlebar, view3_get_overlay,
    view3_set_overlay, view3_fullscreen, view3_enter, view3_exit, view3_show_overlays, view3_resize, view3_min_size};

DEFINE_IINSPECTABLE_(view4, IApplicationView4, struct view, view_from_view4, view4, &impl->iface)
static HRESULT WINAPI view4_get_mode(IApplicationView4 *iface, ApplicationViewMode *out)
{ if (!out) return E_POINTER; *out = ApplicationViewMode_Default; return S_OK; }
static HRESULT WINAPI view4_supported(IApplicationView4 *iface, ApplicationViewMode mode, boolean *out)
{ if (!out) return E_POINTER; if (mode != ApplicationViewMode_Default && mode != ApplicationViewMode_CompactOverlay) return E_INVALIDARG; *out = mode == ApplicationViewMode_Default; return S_OK; }
static HRESULT WINAPI view4_enter(IApplicationView4 *iface, ApplicationViewMode mode, IAsyncOperation_boolean **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI view4_enter_preferences(IApplicationView4 *iface, ApplicationViewMode mode, IViewModePreferences *preferences, IAsyncOperation_boolean **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI view4_consolidate(IApplicationView4 *iface, IAsyncOperation_boolean **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IApplicationView4Vtbl view4_vtbl = {view4_QueryInterface, view4_AddRef, view4_Release,
    view4_GetIids, view4_GetRuntimeClassName, view4_GetTrustLevel, view4_get_mode, view4_supported,
    view4_enter, view4_enter_preferences, view4_consolidate};

HRESULT application_view_for_current_thread(IApplicationView **out)
{
    static const WCHAR name[] = L"Windows.UI.Core.CoreWindow";
    ICoreWindowStatic *statics;
    ICoreWindow *window = NULL;
    struct view *view;
    HSTRING class_name;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = WindowsCreateString(name, ARRAY_SIZE(name) - 1, &class_name))) return hr;
    hr = RoGetActivationFactory(class_name, &IID_ICoreWindowStatic, (void **)&statics);
    WindowsDeleteString(class_name);
    if (FAILED(hr)) return hr;
    hr = ICoreWindowStatic_GetForCurrentThread(statics, &window);
    ICoreWindowStatic_Release(statics);
    if (FAILED(hr)) return hr;
    if (!window) return E_UNEXPECTED;
    if (!(view = calloc(1, sizeof(*view)))) { ICoreWindow_Release(window); return E_OUTOFMEMORY; }
    view->iface.lpVtbl = &view_vtbl;
    view->view2.lpVtbl = &view2_vtbl;
    view->view3.lpVtbl = &view3_vtbl;
    view->view4.lpVtbl = &view4_vtbl;
    view->ref = 1;
    view->window = window;
    *out = &view->iface;
    return S_OK;
}
