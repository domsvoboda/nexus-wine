/* Asynchronous work scheduled on a CoreWindow's dispatcher thread. */
#include "private.h"
#include "winuser.h"
#include "corewindow_private.h"
#include <stdlib.h>
struct dispatch_action
{
    IAsyncAction action;
    IAsyncInfo info;
    LONG ref;
    CRITICAL_SECTION lock;
    struct list entry;
    IDispatchedHandler *work;
    IIdleDispatchedHandler *idle_work;
    IAsyncActionCompletedHandler *completed;
    AsyncStatus status;
    HRESULT result;
    UINT32 id;
    BOOL closed, assigned;
};
static LONG next_id;
static struct dispatch_action *from_action(IAsyncAction *iface) { return CONTAINING_RECORD(iface, struct dispatch_action, action); }
static HRESULT WINAPI action_query(IAsyncAction *iface, REFIID iid, void **out)
{
    struct dispatch_action *action = from_action(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncAction)) *out = &action->action;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &action->info;
    else return E_NOINTERFACE;
    IAsyncAction_AddRef(iface); return S_OK;
}
static ULONG WINAPI action_addref(IAsyncAction *iface) { return InterlockedIncrement(&from_action(iface)->ref); }
static ULONG WINAPI action_release(IAsyncAction *iface)
{
    struct dispatch_action *action = from_action(iface); ULONG ref = InterlockedDecrement(&action->ref);
    if (!ref) { if (action->work) IDispatchedHandler_Release(action->work); if (action->idle_work) IIdleDispatchedHandler_Release(action->idle_work); if (action->completed) IAsyncActionCompletedHandler_Release(action->completed); DeleteCriticalSection(&action->lock); free(action); }
    return ref;
}
static HRESULT WINAPI action_iids(IAsyncAction *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI action_name(IAsyncAction *iface, HSTRING *out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI action_trust(IAsyncAction *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI action_set_completed(IAsyncAction *iface, IAsyncActionCompletedHandler *handler)
{
    struct dispatch_action *action = from_action(iface); AsyncStatus status; BOOL invoke;
    EnterCriticalSection(&action->lock);
    if (action->closed) { LeaveCriticalSection(&action->lock); return E_ILLEGAL_METHOD_CALL; }
    if (action->assigned) { LeaveCriticalSection(&action->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    action->assigned = TRUE; action->completed = handler; if (handler) IAsyncActionCompletedHandler_AddRef(handler);
    status = action->status; invoke = handler && status != Started;
    if (invoke) IAsyncActionCompletedHandler_AddRef(handler);
    LeaveCriticalSection(&action->lock);
    if (invoke) { IAsyncActionCompletedHandler_Invoke(handler, iface, status); IAsyncActionCompletedHandler_Release(handler); }
    return S_OK;
}
static HRESULT WINAPI action_get_completed(IAsyncAction *iface, IAsyncActionCompletedHandler **out)
{
    struct dispatch_action *action = from_action(iface);
    if (!out) return E_POINTER; *out = NULL;
    EnterCriticalSection(&action->lock);
    if (action->closed) { LeaveCriticalSection(&action->lock); return E_ILLEGAL_METHOD_CALL; }
    *out = action->completed; if (*out) IAsyncActionCompletedHandler_AddRef(*out);
    LeaveCriticalSection(&action->lock); return S_OK;
}
static HRESULT WINAPI action_results(IAsyncAction *iface)
{
    struct dispatch_action *action = from_action(iface); HRESULT hr;
    EnterCriticalSection(&action->lock);
    if (action->closed || action->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else if (action->status == Canceled) hr = E_ABORT;
    else hr = action->result;
    LeaveCriticalSection(&action->lock); return hr;
}
static const IAsyncActionVtbl action_vtbl = {action_query, action_addref, action_release, action_iids, action_name,
    action_trust, action_set_completed, action_get_completed, action_results};
DEFINE_IINSPECTABLE_(info, IAsyncInfo, struct dispatch_action, from_info, info, &impl->action)
static HRESULT WINAPI info_id(IAsyncInfo *iface, UINT32 *out) { if (!out) return E_POINTER; *out = from_info(iface)->id; return S_OK; }
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *out)
{ struct dispatch_action *action = from_info(iface); if (!out) return E_POINTER; EnterCriticalSection(&action->lock); *out = action->status; LeaveCriticalSection(&action->lock); return S_OK; }
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *out)
{ struct dispatch_action *action = from_info(iface); if (!out) return E_POINTER; EnterCriticalSection(&action->lock); *out = action->result; LeaveCriticalSection(&action->lock); return S_OK; }
static void finish(struct dispatch_action *action, AsyncStatus status, HRESULT result)
{
    IAsyncActionCompletedHandler *handler = NULL;
    EnterCriticalSection(&action->lock);
    if (action->status == Started)
    {
        action->status = status; action->result = result;
        if ((handler = action->completed)) IAsyncActionCompletedHandler_AddRef(handler);
    }
    LeaveCriticalSection(&action->lock);
    if (handler) { IAsyncActionCompletedHandler_Invoke(handler, &action->action, status); IAsyncActionCompletedHandler_Release(handler); }
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface) { finish(from_info(iface), Canceled, E_ABORT); return S_OK; }
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct dispatch_action *action = from_info(iface);
    EnterCriticalSection(&action->lock);
    if (action->status == Started) { LeaveCriticalSection(&action->lock); return E_ILLEGAL_METHOD_CALL; }
    action->closed = TRUE; LeaveCriticalSection(&action->lock); return S_OK;
}
static const IAsyncInfoVtbl info_vtbl = {info_QueryInterface, info_AddRef, info_Release, info_GetIids, info_GetRuntimeClassName,
    info_GetTrustLevel, info_id, info_status, info_error, info_cancel, info_close};
/* WM_TIMER is dispatched after queued input, posted messages and paint work.
 * Keep idle work separate from RunAsync so it cannot hold up normal dispatch. */
struct idle_args
{
    IIdleDispatchedHandlerArgs IIdleDispatchedHandlerArgs_iface;
    LONG ref;
    DWORD thread;
};
static struct idle_args *from_idle_args(IIdleDispatchedHandlerArgs *iface)
{ return CONTAINING_RECORD(iface, struct idle_args, IIdleDispatchedHandlerArgs_iface); }
static HRESULT WINAPI idle_args_query(IIdleDispatchedHandlerArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable)
        && !IsEqualGUID(iid, &IID_IIdleDispatchedHandlerArgs)) return E_NOINTERFACE;
    *out = iface;
    IIdleDispatchedHandlerArgs_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI idle_args_addref(IIdleDispatchedHandlerArgs *iface)
{ return InterlockedIncrement(&from_idle_args(iface)->ref); }
static ULONG WINAPI idle_args_release(IIdleDispatchedHandlerArgs *iface)
{
    struct idle_args *args = from_idle_args(iface);
    ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref) free(args);
    return ref;
}
static HRESULT WINAPI idle_args_iids(IIdleDispatchedHandlerArgs *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out) return E_OUTOFMEMORY;
    **out = IID_IIdleDispatchedHandlerArgs;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI idle_args_name(IIdleDispatchedHandlerArgs *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.UI.Core.IdleDispatchedHandlerArgs";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI idle_args_trust(IIdleDispatchedHandlerArgs *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI idle_args_get_idle(IIdleDispatchedHandlerArgs *iface, boolean *out)
{
    MSG message;
    if (!out) return E_POINTER;
    if (GetCurrentThreadId() != from_idle_args(iface)->thread) return RPC_E_WRONG_THREAD;
    *out = !PeekMessageW(&message, NULL, 0, 0, PM_NOREMOVE);
    return S_OK;
}
static const IIdleDispatchedHandlerArgsVtbl idle_args_vtbl =
{
    idle_args_query, idle_args_addref, idle_args_release, idle_args_iids,
    idle_args_name, idle_args_trust, idle_args_get_idle
};
HRESULT core_dispatch_idle_async(struct core_window *window, IIdleDispatchedHandler *handler, IAsyncAction **out)
{
    struct dispatch_action *action;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!handler) return E_POINTER;
    if (!(action = calloc(1, sizeof(*action)))) return E_OUTOFMEMORY;
    action->action.lpVtbl = &action_vtbl;
    action->info.lpVtbl = &info_vtbl;
    action->ref = 1;
    action->idle_work = handler;
    IIdleDispatchedHandler_AddRef(handler);
    action->status = Started;
    action->id = InterlockedIncrement(&next_id);
    InitializeCriticalSection(&action->lock);
    EnterCriticalSection(&window->dispatch_lock);
    if (!window->hwnd || !SetTimer(window->hwnd, WINE_UWP_IDLE_TIMER, USER_TIMER_MINIMUM, NULL))
    {
        LeaveCriticalSection(&window->dispatch_lock);
        IAsyncAction_Release(&action->action);
        return E_FAIL;
    }
    IAsyncAction_AddRef(&action->action);
    list_add_tail(&window->idle_dispatch_queue, &action->entry);
    LeaveCriticalSection(&window->dispatch_lock);
    *out = &action->action;
    return S_OK;
}
void core_dispatch_idle_process(struct core_window *window)
{
    struct dispatch_action *action;
    struct idle_args *args;
    struct list *entry;
    MSG message;
    HRESULT hr;
    BOOL run;

    if (PeekMessageW(&message, NULL, 0, 0, PM_NOREMOVE)) return;
    EnterCriticalSection(&window->dispatch_lock);
    if ((entry = list_head(&window->idle_dispatch_queue))) list_remove(entry);
    if (list_empty(&window->idle_dispatch_queue)) KillTimer(window->hwnd, WINE_UWP_IDLE_TIMER);
    LeaveCriticalSection(&window->dispatch_lock);
    if (!entry) return;
    action = LIST_ENTRY(entry, struct dispatch_action, entry);
    EnterCriticalSection(&action->lock);
    run = action->status == Started;
    LeaveCriticalSection(&action->lock);
    if (run)
    {
        hr = E_OUTOFMEMORY;
        if ((args = calloc(1, sizeof(*args))))
        {
            args->IIdleDispatchedHandlerArgs_iface.lpVtbl = &idle_args_vtbl;
            args->ref = 1;
            args->thread = GetCurrentThreadId();
            hr = IIdleDispatchedHandler_Invoke(action->idle_work, &args->IIdleDispatchedHandlerArgs_iface);
            IIdleDispatchedHandlerArgs_Release(&args->IIdleDispatchedHandlerArgs_iface);
        }
        finish(action, FAILED(hr) ? Error : Completed, hr);
    }
    IAsyncAction_Release(&action->action);
}

HRESULT core_dispatch_async(struct core_window *window, IDispatchedHandler *handler, IAsyncAction **out)
{
    struct dispatch_action *action;
    if (!handler || !out) return E_POINTER; *out = NULL;
    if (!(action = calloc(1, sizeof(*action)))) return E_OUTOFMEMORY;
    action->action.lpVtbl = &action_vtbl; action->info.lpVtbl = &info_vtbl; action->ref = 1;
    action->work = handler; IDispatchedHandler_AddRef(handler); action->status = Started; action->id = InterlockedIncrement(&next_id);
    InitializeCriticalSection(&action->lock);
    EnterCriticalSection(&window->dispatch_lock);
    if (!window->hwnd || !PostMessageW(window->hwnd, WM_WINE_UWP_DISPATCH, 0, 0))
    {
        LeaveCriticalSection(&window->dispatch_lock); IAsyncAction_Release(&action->action); return E_FAIL;
    }
    IAsyncAction_AddRef(&action->action); list_add_tail(&window->dispatch_queue, &action->entry);
    LeaveCriticalSection(&window->dispatch_lock);
    *out = &action->action; return S_OK;
}
void core_dispatch_process(struct core_window *window)
{
    struct list *entry; struct dispatch_action *action; HRESULT hr; BOOL run;
    EnterCriticalSection(&window->dispatch_lock);
    if ((entry = list_head(&window->dispatch_queue))) list_remove(entry);
    LeaveCriticalSection(&window->dispatch_lock);
    if (!entry) return;
    action = LIST_ENTRY(entry, struct dispatch_action, entry);
    EnterCriticalSection(&action->lock); run = action->status == Started; LeaveCriticalSection(&action->lock);
    if (run) { hr = IDispatchedHandler_Invoke(action->work); finish(action, FAILED(hr) ? Error : Completed, hr); }
    IAsyncAction_Release(&action->action);
}
void core_dispatch_destroy(struct core_window *window)
{
    struct list *entry; struct dispatch_action *action;
    EnterCriticalSection(&window->dispatch_lock);
    KillTimer(window->hwnd, WINE_UWP_IDLE_TIMER);
    window->hwnd = NULL;
    LeaveCriticalSection(&window->dispatch_lock);
    for (;;)
    {
        EnterCriticalSection(&window->dispatch_lock);
        if (!(entry = list_head(&window->dispatch_queue))) entry = list_head(&window->idle_dispatch_queue);
        if (entry) list_remove(entry);
        LeaveCriticalSection(&window->dispatch_lock);
        if (!entry) break;
        action = LIST_ENTRY(entry, struct dispatch_action, entry);
        finish(action, Canceled, E_ABORT); IAsyncAction_Release(&action->action);
    }
}
