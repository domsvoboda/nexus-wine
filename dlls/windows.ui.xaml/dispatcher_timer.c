/* UI-thread DispatcherTimer backed by the thread's message queue. */
#include "private.h"
#include <stdlib.h>

struct timer_handler { struct timer_handler *next; IUnknown *callback; INT64 token; };
struct dispatcher_timer
{
    IDispatcherTimer iface;
    LONG ref;
    DWORD thread;
    TimeSpan interval;
    UINT_PTR id;
    INT64 next_token;
    struct timer_handler *handlers;
    struct dispatcher_timer *next;
};
static SRWLOCK timers_lock = SRWLOCK_INIT;
static struct dispatcher_timer *timers;
static struct dispatcher_timer *from_timer(IDispatcherTimer *iface) { return CONTAINING_RECORD(iface, struct dispatcher_timer, iface); }
static HRESULT WINAPI timer_query(IDispatcherTimer *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IDispatcherTimer)) return E_NOINTERFACE;
    *out = iface; IDispatcherTimer_AddRef(iface); return S_OK;
}
static ULONG WINAPI timer_addref(IDispatcherTimer *iface) { return InterlockedIncrement(&from_timer(iface)->ref); }
static ULONG WINAPI timer_release(IDispatcherTimer *iface)
{
    struct dispatcher_timer *timer = from_timer(iface);
    ULONG ref = InterlockedDecrement(&timer->ref);
    if (!ref)
    {
        struct timer_handler *entry, *next;
        for (entry = timer->handlers; entry; entry = next) { next = entry->next; IUnknown_Release(entry->callback); free(entry); }
        free(timer);
    }
    return ref;
}
static HRESULT WINAPI timer_iids(IDispatcherTimer *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI timer_name(IDispatcherTimer *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.DispatcherTimer"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI timer_trust(IDispatcherTimer *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT timer_thread(struct dispatcher_timer *timer) { return timer->thread == GetCurrentThreadId() ? S_OK : RPC_E_WRONG_THREAD; }
static UINT timer_milliseconds(TimeSpan span) { ULONGLONG ms = ((ULONGLONG)span.Duration + 9999) / 10000; return ms > USER_TIMER_MAXIMUM ? USER_TIMER_MAXIMUM : max(USER_TIMER_MINIMUM, (UINT)ms); }
static HRESULT WINAPI timer_get_interval(IDispatcherTimer *iface, TimeSpan *out) { struct dispatcher_timer *t = from_timer(iface); HRESULT hr = timer_thread(t); if (FAILED(hr)) return hr; if (!out) return E_POINTER; *out = t->interval; return S_OK; }
static void CALLBACK timer_proc(HWND hwnd, UINT message, UINT_PTR id, DWORD time);
static HRESULT WINAPI timer_set_interval(IDispatcherTimer *iface, TimeSpan value)
{
    struct dispatcher_timer *t = from_timer(iface); HRESULT hr = timer_thread(t); UINT_PTR id;
    if (FAILED(hr)) return hr;
    if (value.Duration < 0) return E_INVALIDARG;
    if (t->id && !(id = SetTimer(NULL, t->id, timer_milliseconds(value), timer_proc))) return HRESULT_FROM_WIN32(GetLastError());
    t->interval = value; return S_OK;
}
static HRESULT WINAPI timer_enabled(IDispatcherTimer *iface, boolean *out) { struct dispatcher_timer *t = from_timer(iface); HRESULT hr = timer_thread(t); if (FAILED(hr)) return hr; if (!out) return E_POINTER; *out = !!t->id; return S_OK; }
static HRESULT WINAPI timer_add(IDispatcherTimer *iface, IUnknown *callback, EventRegistrationToken *token)
{
    struct dispatcher_timer *t = from_timer(iface); struct timer_handler *entry; HRESULT hr = timer_thread(t);
    if (FAILED(hr)) return hr; if (!callback || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(callback); entry->callback = callback; entry->token = ++t->next_token;
    entry->next = t->handlers; t->handlers = entry; token->value = entry->token; return S_OK;
}
static HRESULT WINAPI timer_remove(IDispatcherTimer *iface, EventRegistrationToken token)
{
    struct dispatcher_timer *t = from_timer(iface); struct timer_handler **cursor, *entry; HRESULT hr = timer_thread(t);
    if (FAILED(hr)) return hr;
    for (cursor = &t->handlers; (entry = *cursor); cursor = &entry->next) if (entry->token == token.value)
    { *cursor = entry->next; IUnknown_Release(entry->callback); free(entry); break; }
    return S_OK;
}
struct event_handler_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IInspectable *); };
static void CALLBACK timer_proc(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    struct dispatcher_timer *timer; struct timer_handler *entry; IUnknown **handlers = NULL; SIZE_T count = 0, i = 0;
    AcquireSRWLockShared(&timers_lock);
    for (timer = timers; timer && (timer->id != id || timer->thread != GetCurrentThreadId()); timer = timer->next) ;
    if (timer) IDispatcherTimer_AddRef(&timer->iface);
    ReleaseSRWLockShared(&timers_lock);
    if (!timer) return;
    for (entry = timer->handlers; entry; entry = entry->next) ++count;
    if (count && (handlers = calloc(count, sizeof(*handlers))))
    {
        for (entry = timer->handlers; entry; entry = entry->next) { handlers[i++] = entry->callback; IUnknown_AddRef(entry->callback); }
        for (i = 0; i < count; ++i) { ((const struct event_handler_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i], (IInspectable *)&timer->iface, NULL); IUnknown_Release(handlers[i]); }
        free(handlers);
    }
    IDispatcherTimer_Release(&timer->iface);
}
static HRESULT WINAPI timer_start(IDispatcherTimer *iface)
{
    struct dispatcher_timer *t = from_timer(iface); HRESULT hr = timer_thread(t);
    if (FAILED(hr)) return hr; if (t->id) return S_OK;
    if (!(t->id = SetTimer(NULL, 0, timer_milliseconds(t->interval), timer_proc))) return HRESULT_FROM_WIN32(GetLastError());
    IDispatcherTimer_AddRef(iface); AcquireSRWLockExclusive(&timers_lock); t->next = timers; timers = t; ReleaseSRWLockExclusive(&timers_lock); return S_OK;
}
static HRESULT WINAPI timer_stop(IDispatcherTimer *iface)
{
    struct dispatcher_timer *t = from_timer(iface), **cursor; HRESULT hr = timer_thread(t);
    if (FAILED(hr)) return hr; if (!t->id) return S_OK;
    KillTimer(NULL, t->id); AcquireSRWLockExclusive(&timers_lock); for (cursor = &timers; *cursor && *cursor != t; cursor = &(*cursor)->next) ; if (*cursor) *cursor = t->next; t->id = 0; ReleaseSRWLockExclusive(&timers_lock);
    IDispatcherTimer_Release(iface); return S_OK;
}
static const IDispatcherTimerVtbl timer_vtbl = {timer_query, timer_addref, timer_release, timer_iids, timer_name, timer_trust, timer_get_interval, timer_set_interval, timer_enabled, timer_add, timer_remove, timer_start, timer_stop};
struct timer_factory { IActivationFactory activation; IDispatcherTimerFactory composable; };
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out);
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return timer_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return timer_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return timer_trust(NULL, out); }
static HRESULT create_timer(IDispatcherTimer **out)
{
    struct dispatcher_timer *timer;
    if (!out) return E_POINTER; *out = NULL;
    if (!(timer = calloc(1, sizeof(*timer)))) return E_OUTOFMEMORY;
    timer->iface.lpVtbl = &timer_vtbl; timer->ref = 1; timer->thread = GetCurrentThreadId(); *out = &timer->iface; return S_OK;
}
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return create_timer((IDispatcherTimer **)out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IDispatcherTimerFactory, struct timer_factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_create(IDispatcherTimerFactory *iface, IInspectable *outer, IInspectable **inner, IDispatcherTimer **out)
{
    HRESULT hr; if (!out || (outer && !inner)) return E_POINTER; *out = NULL; if (inner) *inner = NULL; if (outer) return E_NOTIMPL;
    if (SUCCEEDED(hr = create_timer(out)) && inner) { *inner = (IInspectable *)*out; IInspectable_AddRef(*inner); } return hr;
}
static const IDispatcherTimerFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct timer_factory factory = {{&activation_vtbl}, {&composable_vtbl}};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IDispatcherTimerFactory)) *out = &factory.composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
IActivationFactory *xaml_dispatcher_timer_factory = &factory.activation;
