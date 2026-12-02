/* DispatcherQueue associated with a UWP CoreWindow thread. */
#include "private.h"
#include "winuser.h"
#include "initguid.h"
#include "windows.ui.core.h"
#include <stdlib.h>

struct queue { IDispatcherQueue iface; IDispatcherQueue2 access; LONG ref; DWORD thread; HWND window; };
static DWORD tls_index;
static struct queue *queue_from_iface(IDispatcherQueue *iface) { return CONTAINING_RECORD(iface, struct queue, iface); }
static LRESULT CALLBACK queue_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    struct queue *q = (struct queue *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTW *create = (CREATESTRUCTW *)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    }
    if (msg == WM_APP + 1)
    {
        IDispatcherQueueHandler *handler = (IDispatcherQueueHandler *)lp;
        IDispatcherQueueHandler_Invoke(handler);
        IDispatcherQueueHandler_Release(handler);
        return 0;
    }
    if (msg == WM_NCDESTROY && q && q->window)
    {
        MSG pending;
        while (PeekMessageW(&pending, hwnd, WM_APP + 1, WM_APP + 1, PM_REMOVE))
            IDispatcherQueueHandler_Release((IDispatcherQueueHandler *)pending.lParam);
        TlsSetValue(tls_index, NULL);
        q->window = NULL;
        IDispatcherQueue_Release(&q->iface);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
static HRESULT WINAPI queue_query(IDispatcherQueue *iface, REFIID iid, void **out)
{
    struct queue *q = queue_from_iface(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDispatcherQueue)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IDispatcherQueue2)) *out = &q->access;
    else return E_NOINTERFACE;
    IDispatcherQueue_AddRef(iface); return S_OK;
}
static ULONG WINAPI queue_addref(IDispatcherQueue *iface) { return InterlockedIncrement(&queue_from_iface(iface)->ref); }
static ULONG WINAPI queue_release(IDispatcherQueue *iface)
{
    struct queue *q = queue_from_iface(iface); ULONG ref = InterlockedDecrement(&q->ref);
    if (!ref) free(q); return ref;
}
static HRESULT WINAPI queue_iids(IDispatcherQueue *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI queue_name(IDispatcherQueue *iface, HSTRING *out) { return WindowsCreateString(L"Windows.System.DispatcherQueue", 30, out); }
static HRESULT WINAPI queue_trust(IDispatcherQueue *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI queue_timer(IDispatcherQueue *iface, IDispatcherQueueTimer **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI queue_enqueue(IDispatcherQueue *iface, IDispatcherQueueHandler *handler, boolean *out)
{
    struct queue *q = queue_from_iface(iface);
    if (!handler || !out) return E_POINTER;
    IDispatcherQueueHandler_AddRef(handler);
    *out = !!PostMessageW(q->window, WM_APP + 1, 0, (LPARAM)handler);
    if (!*out) IDispatcherQueueHandler_Release(handler);
    return S_OK;
}
static HRESULT WINAPI queue_enqueue_priority(IDispatcherQueue *iface, DispatcherQueuePriority priority, IDispatcherQueueHandler *handler, boolean *out)
{ if (priority != -10 && priority != 0 && priority != 10) return E_INVALIDARG; if (priority) return E_NOTIMPL; return queue_enqueue(iface, handler, out); }
static HRESULT WINAPI queue_add_start(IDispatcherQueue *iface, ITypedEventHandler_DispatcherQueue_DispatcherQueueShutdownStartingEventArgs *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI queue_add_completed(IDispatcherQueue *iface, ITypedEventHandler_DispatcherQueue_IInspectable *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI queue_remove(IDispatcherQueue *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const IDispatcherQueueVtbl queue_vtbl = {queue_query, queue_addref, queue_release, queue_iids, queue_name, queue_trust,
    queue_timer, queue_enqueue, queue_enqueue_priority, queue_add_start, queue_remove, queue_add_completed, queue_remove};
DEFINE_IINSPECTABLE_(access, IDispatcherQueue2, struct queue, from_access, access, &impl->iface)
static HRESULT WINAPI access_thread(IDispatcherQueue2 *iface, boolean *out) { if (!out) return E_POINTER; *out = GetCurrentThreadId() == from_access(iface)->thread; return S_OK; }
static const IDispatcherQueue2Vtbl access_vtbl = {access_QueryInterface, access_AddRef, access_Release, access_GetIids, access_GetRuntimeClassName, access_GetTrustLevel, access_thread};

struct queue_factory { IActivationFactory activation; IDispatcherQueueStatics statics; };
static struct queue_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IDispatcherQueueStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return WindowsCreateString(L"Windows.System.DispatcherQueue", 30, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IDispatcherQueueStatics, struct queue_factory, from_statics, statics, &impl->activation)
static INIT_ONCE tls_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK init_tls(INIT_ONCE *once, void *param, void **context)
{ tls_index = TlsAlloc(); return tls_index != TLS_OUT_OF_INDEXES; }
static HRESULT WINAPI statics_current(IDispatcherQueueStatics *iface, IDispatcherQueue **out)
{
    static const WCHAR class_name[] = L"Wine.Uwp.DispatcherQueue";
    static const WCHAR core_name[] = L"Windows.UI.Core.CoreWindow";
    struct queue *current;
    __x_ABI_CWindows_CUI_CCore_CICoreWindowStatic *core;
    __x_ABI_CWindows_CUI_CCore_CICoreWindow *window;
    WNDCLASSW cls = {0}; HSTRING name; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&tls_once, init_tls, NULL, NULL)) return E_OUTOFMEMORY;
    current = TlsGetValue(tls_index);
    if (current) { *out = &current->iface; IDispatcherQueue_AddRef(*out); return S_OK; }
    if (FAILED(hr = WindowsCreateString(core_name, ARRAY_SIZE(core_name)-1, &name))) return hr;
    hr = RoGetActivationFactory(name, &IID___x_ABI_CWindows_CUI_CCore_CICoreWindowStatic, (void **)&core);
    WindowsDeleteString(name);
    if (FAILED(hr)) return S_OK;
    hr = __x_ABI_CWindows_CUI_CCore_CICoreWindowStatic_GetForCurrentThread(core, &window);
    __x_ABI_CWindows_CUI_CCore_CICoreWindowStatic_Release(core);
    if (FAILED(hr) || !window) return S_OK;
    __x_ABI_CWindows_CUI_CCore_CICoreWindow_Release(window);
    if (!(current = calloc(1, sizeof(*current)))) return E_OUTOFMEMORY;
    cls.lpfnWndProc = queue_proc; cls.hInstance = GetModuleHandleW(NULL); cls.lpszClassName = class_name;
    RegisterClassW(&cls);
    current->iface.lpVtbl = &queue_vtbl; current->access.lpVtbl = &access_vtbl; current->ref = 1; current->thread = GetCurrentThreadId();
    current->window = CreateWindowExW(0, class_name, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, cls.hInstance, current);
    if (!current->window) { free(current); current = NULL; return HRESULT_FROM_WIN32(GetLastError()); }
    TlsSetValue(tls_index, current);
    *out = &current->iface; IDispatcherQueue_AddRef(*out); return S_OK;
}
static const IDispatcherQueueStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_current};
static struct queue_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *dispatcher_queue_factory = &factory.activation;
