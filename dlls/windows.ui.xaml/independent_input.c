/* Independent input source backed by a dispatcher thread's CoreWindow. */
#include "private.h"
#include "wine/uwp_window.h"

static const IID input_base_iid = {0x9f488807,0x4580,0x4be8,{0xbe,0x68,0x92,0xa9,0x31,0x17,0x13,0xbb}};
static const IID pointer_iid = {0xbbf1bb18,0xe47a,0x48eb,{0x88,0x07,0xf8,0xf8,0xd3,0xea,0x45,0x51}};
struct input_source;
struct base_iface { const void *vtbl; };
struct pointer_iface { const void *vtbl; };
struct input_source { struct base_iface base; struct pointer_iface pointer; LONG ref; ICoreWindow *window; HWND hwnd, presentation; boolean enabled; };
static struct input_source *from_base(struct base_iface *iface) { return CONTAINING_RECORD(iface, struct input_source, base); }
static struct input_source *from_pointer(struct pointer_iface *iface) { return CONTAINING_RECORD(iface, struct input_source, pointer); }
static HRESULT WINAPI base_query(struct base_iface *iface, REFIID iid, void **out)
{
    struct input_source *s = from_base(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &input_base_iid)) *out = &s->base;
    else if (IsEqualGUID(iid, &pointer_iid)) *out = &s->pointer;
    else return E_NOINTERFACE;
    InterlockedIncrement(&s->ref);
    return S_OK;
}
static ULONG WINAPI base_addref(struct base_iface *iface) { return InterlockedIncrement(&from_base(iface)->ref); }
static ULONG WINAPI base_release(struct base_iface *iface)
{
    struct input_source *s = from_base(iface); ULONG ref = InterlockedDecrement(&s->ref);
    if (!ref) { if (s->presentation) { RemovePropW(s->presentation, L"WineIndependentInputWindow"); RemovePropW(s->presentation, L"WineIndependentInputCursorHidden"); } ICoreWindow_Release(s->window); free(s); }
    return ref;
}
static HRESULT WINAPI base_iids(struct base_iface *iface, ULONG *count, IID **ids) { return E_NOTIMPL; }
static HRESULT WINAPI base_name(struct base_iface *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.Core.CoreIndependentInputSource"; return WindowsCreateString(value, ARRAY_SIZE(value)-1, name); }
static HRESULT WINAPI base_trust(struct base_iface *iface, TrustLevel *level) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI base_dispatcher(struct base_iface *iface, ICoreDispatcher **out) { return ICoreWindow_get_Dispatcher(from_base(iface)->window, out); }
static HRESULT WINAPI base_enabled(struct base_iface *iface, boolean *out) { if (!out) return E_POINTER; *out = from_base(iface)->enabled; return S_OK; }
static HRESULT WINAPI base_set_enabled(struct base_iface *iface, boolean value) { from_base(iface)->enabled = value; return S_OK; }
static HRESULT WINAPI base_add_enabled(struct base_iface *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI base_remove_enabled(struct base_iface *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const struct { HRESULT (WINAPI *q)(struct base_iface *,REFIID,void **); ULONG (WINAPI *a)(struct base_iface *); ULONG (WINAPI *r)(struct base_iface *); HRESULT (WINAPI *i)(struct base_iface *,ULONG *,IID **); HRESULT (WINAPI *n)(struct base_iface *,HSTRING *); HRESULT (WINAPI *t)(struct base_iface *,TrustLevel *); HRESULT (WINAPI *d)(struct base_iface *,ICoreDispatcher **); HRESULT (WINAPI *g)(struct base_iface *,boolean *); HRESULT (WINAPI *p)(struct base_iface *,boolean); HRESULT (WINAPI *e)(struct base_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *x)(struct base_iface *,EventRegistrationToken); } base_vtbl = {base_query,base_addref,base_release,base_iids,base_name,base_trust,base_dispatcher,base_enabled,base_set_enabled,base_add_enabled,base_remove_enabled};
static HRESULT WINAPI ptr_query(struct pointer_iface *p, REFIID i, void **o) { return base_query(&from_pointer(p)->base,i,o); }
static ULONG WINAPI ptr_addref(struct pointer_iface *p) { return base_addref(&from_pointer(p)->base); }
static ULONG WINAPI ptr_release(struct pointer_iface *p) { return base_release(&from_pointer(p)->base); }
static HRESULT WINAPI ptr_iids(struct pointer_iface *p, ULONG *n, IID **i) { return base_iids(&from_pointer(p)->base,n,i); }
static HRESULT WINAPI ptr_name(struct pointer_iface *p, HSTRING *n) { return base_name(&from_pointer(p)->base,n); }
static HRESULT WINAPI ptr_trust(struct pointer_iface *p, TrustLevel *t) { return base_trust(&from_pointer(p)->base,t); }
static HRESULT capture_request(struct pointer_iface *iface, enum uwp_capture_operation operation)
{
    HWND window = from_pointer(iface)->presentation;
    DWORD_PTR result;
    DWORD error;
    if (!window) return HRESULT_FROM_WIN32(ERROR_INVALID_WINDOW_HANDLE);
    SetLastError(ERROR_SUCCESS);
    if (!SendMessageTimeoutW(window, WM_WINE_INDEPENDENT_CAPTURE, operation, 0,
                            SMTO_ABORTIFHUNG | SMTO_BLOCK, 5000, &result))
    {
        error = GetLastError();
        return HRESULT_FROM_WIN32(error ? error : ERROR_TIMEOUT);
    }
    return (HRESULT)result;
}
static HRESULT WINAPI ptr_release_capture(struct pointer_iface *iface)
{
    HRESULT hr = capture_request(iface, UWP_CAPTURE_RELEASE);
    return SUCCEEDED(hr) ? S_OK : hr;
}
static HRESULT WINAPI ptr_set_capture(struct pointer_iface *iface)
{ return capture_request(iface, UWP_CAPTURE_SET); }
static HRESULT WINAPI ptr_has_capture(struct pointer_iface *iface, boolean *out)
{
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = FALSE;
    hr = capture_request(iface, UWP_CAPTURE_QUERY);
    if (SUCCEEDED(hr)) *out = hr == S_OK;
    return SUCCEEDED(hr) ? S_OK : hr;
}
static HRESULT WINAPI ptr_position(struct pointer_iface *p, Point *out) { POINT pt; if (!out) return E_POINTER; GetCursorPos(&pt); ScreenToClient(from_pointer(p)->presentation,&pt); out->X=pt.x; out->Y=pt.y; return S_OK; }
static HRESULT WINAPI ptr_get_cursor(struct pointer_iface *p, ICoreCursor **out) { return ICoreWindow_get_PointerCursor(from_pointer(p)->window,out); }
static HRESULT WINAPI ptr_set_cursor(struct pointer_iface *p, ICoreCursor *v)
{
    struct input_source *source = from_pointer(p);
    HRESULT hr = ICoreWindow_put_PointerCursor(source->window, v);
    if (SUCCEEDED(hr) && source->presentation)
    {
        if (v) RemovePropW(source->presentation, L"WineIndependentInputCursorHidden");
        else SetPropW(source->presentation, L"WineIndependentInputCursorHidden", (HANDLE)1);
        PostMessageW(source->presentation, WM_SETCURSOR, (WPARAM)source->presentation, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    }
    return hr;
}
#define EVENT(name, method) static HRESULT WINAPI ptr_add_##name(struct pointer_iface *p,IUnknown *h,EventRegistrationToken *t) { return ICoreWindow_add_##method(from_pointer(p)->window,(ITypedEventHandler_CoreWindow_PointerEventArgs *)h,t); } static HRESULT WINAPI ptr_remove_##name(struct pointer_iface *p,EventRegistrationToken t) { return ICoreWindow_remove_##method(from_pointer(p)->window,t); }
EVENT(capture,PointerCaptureLost)
EVENT(entered,PointerEntered)
EVENT(exited,PointerExited)
EVENT(moved,PointerMoved)
EVENT(pressed,PointerPressed)
EVENT(released,PointerReleased)
EVENT(wheel,PointerWheelChanged)
#undef EVENT
static const struct { HRESULT (WINAPI *q)(struct pointer_iface *,REFIID,void **); ULONG (WINAPI *a)(struct pointer_iface *); ULONG (WINAPI *r)(struct pointer_iface *); HRESULT (WINAPI *i)(struct pointer_iface *,ULONG *,IID **); HRESULT (WINAPI *n)(struct pointer_iface *,HSTRING *); HRESULT (WINAPI *t)(struct pointer_iface *,TrustLevel *); HRESULT (WINAPI *rc)(struct pointer_iface *); HRESULT (WINAPI *sc)(struct pointer_iface *); HRESULT (WINAPI *hc)(struct pointer_iface *,boolean *); HRESULT (WINAPI *pos)(struct pointer_iface *,Point *); HRESULT (WINAPI *gc)(struct pointer_iface *,ICoreCursor **); HRESULT (WINAPI *pc)(struct pointer_iface *,ICoreCursor *); HRESULT (WINAPI *add1)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del1)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add2)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del2)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add3)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del3)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add4)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del4)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add5)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del5)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add6)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del6)(struct pointer_iface *,EventRegistrationToken); HRESULT (WINAPI *add7)(struct pointer_iface *,IUnknown *,EventRegistrationToken *); HRESULT (WINAPI *del7)(struct pointer_iface *,EventRegistrationToken); } pointer_vtbl = {ptr_query,ptr_addref,ptr_release,ptr_iids,ptr_name,ptr_trust,ptr_release_capture,ptr_set_capture,ptr_has_capture,ptr_position,ptr_get_cursor,ptr_set_cursor,ptr_add_capture,ptr_remove_capture,ptr_add_entered,ptr_remove_entered,ptr_add_exited,ptr_remove_exited,ptr_add_moved,ptr_remove_moved,ptr_add_pressed,ptr_remove_pressed,ptr_add_released,ptr_remove_released,ptr_add_wheel,ptr_remove_wheel};
HRESULT xaml_create_independent_input(HWND presentation, UINT32 types, IInspectable **out)
{
    HRESULT (WINAPI *create)(ICoreWindow **);
    struct uwp_window_interop *interop;
    struct input_source *s;
    HMODULE module;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!types || (types & ~7)) return E_INVALIDARG;
    if (!(module = GetModuleHandleW(L"windows.ui.dll")) || !(create = (void *)GetProcAddress(module,"__wine_create_core_window"))) return E_NOTIMPL;
    if (!(s = calloc(1,sizeof(*s)))) return E_OUTOFMEMORY;
    s->base.vtbl=&base_vtbl; s->pointer.vtbl=&pointer_vtbl; s->ref=1; s->enabled=TRUE; s->presentation=presentation;
    if (FAILED(hr = create(&s->window))) { free(s); return hr; }
    if (SUCCEEDED(hr = ICoreWindow_QueryInterface(s->window,&uwp_core_window_interop_iid,(void **)&interop)))
    { hr = interop->lpVtbl->get_WindowHandle(interop,&s->hwnd); interop->lpVtbl->Release(interop); }
    if (FAILED(hr)) { ICoreWindow_Release(s->window); free(s); return hr; }
    if (presentation) SetPropW(presentation,L"WineIndependentInputWindow",s->hwnd);
    *out=(IInspectable *)&s->base;
    return S_OK;
}
