/* Local-session Windows.System.UserWatcher.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Enumeration shares User.FindAllAsync's local user; it does not invent Xbox identity.
 */
#define WIDL_using_Windows_System
#include "private.h"
#include "wine/list.h"

IUser *application_current_user(void);
enum watcher_event_kind
{
    WATCHER_ADDED,
    WATCHER_REMOVED,
    WATCHER_UPDATED,
    WATCHER_AUTHENTICATION_STATUS_CHANGED,
    WATCHER_AUTHENTICATION_STATUS_CHANGING,
    WATCHER_ENUMERATION_COMPLETED,
    WATCHER_STOPPED,
};
struct watcher_handler { struct list entry; IUnknown *handler; EventRegistrationToken token; enum watcher_event_kind kind; };
struct watcher { IUserWatcher iface; LONG ref; SRWLOCK lock; struct list handlers; UINT64 next_token; UserWatcherStatus status; };
static struct watcher *from_watcher(IUserWatcher *iface) { return CONTAINING_RECORD(iface, struct watcher, iface); }
static HRESULT WINAPI watcher_query(IUserWatcher *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
        !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IUserWatcher)) return E_NOINTERFACE;
    *out = iface; IUserWatcher_AddRef(iface); return S_OK;
}
static ULONG WINAPI watcher_addref(IUserWatcher *iface) { return InterlockedIncrement(&from_watcher(iface)->ref); }
static ULONG WINAPI watcher_release(IUserWatcher *iface)
{
    struct watcher *watcher=from_watcher(iface);
    ULONG ref=InterlockedDecrement(&watcher->ref);
    if (!ref)
    {
        struct watcher_handler *entry,*next;
        LIST_FOR_EACH_ENTRY_SAFE(entry,next,&watcher->handlers,struct watcher_handler,entry)
        { list_remove(&entry->entry); IUnknown_Release(entry->handler); free(entry); }
        free(watcher);
    }
    return ref;
}
static HRESULT WINAPI watcher_iids(IUserWatcher *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count=0; *out=CoTaskMemAlloc(sizeof(**out)); if (!*out) return E_OUTOFMEMORY;
    **out=IID_IUserWatcher; *count=1; return S_OK;
}
static HRESULT WINAPI watcher_name(IUserWatcher *iface, HSTRING *out)
{ const WCHAR name[]=L"Windows.System.UserWatcher"; if (!out) return E_POINTER; return WindowsCreateString(name,ARRAY_SIZE(name)-1,out); }
static HRESULT WINAPI watcher_trust(IUserWatcher *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI watcher_status(IUserWatcher *iface, UserWatcherStatus *out)
{
    struct watcher *watcher=from_watcher(iface); if (!out) return E_POINTER;
    AcquireSRWLockShared(&watcher->lock); *out=watcher->status; ReleaseSRWLockShared(&watcher->lock); return S_OK;
}
struct changed_args { IUserChangedEventArgs iface; LONG ref; };
static HRESULT WINAPI args_query(IUserChangedEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
        !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IUserChangedEventArgs)) return E_NOINTERFACE;
    *out=iface; IUserChangedEventArgs_AddRef(iface); return S_OK;
}
static ULONG WINAPI args_addref(IUserChangedEventArgs *iface)
{ return InterlockedIncrement(&CONTAINING_RECORD(iface,struct changed_args,iface)->ref); }
static ULONG WINAPI args_release(IUserChangedEventArgs *iface)
{ struct changed_args *args=CONTAINING_RECORD(iface,struct changed_args,iface); ULONG ref=InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI args_iids(IUserChangedEventArgs *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count=0; *out=CoTaskMemAlloc(sizeof(**out)); if (!*out) return E_OUTOFMEMORY; **out=IID_IUserChangedEventArgs; *count=1; return S_OK; }
static HRESULT WINAPI args_name(IUserChangedEventArgs *iface, HSTRING *out)
{ const WCHAR name[]=L"Windows.System.UserChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name,ARRAY_SIZE(name)-1,out); }
static HRESULT WINAPI args_trust(IUserChangedEventArgs *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI args_user(IUserChangedEventArgs *iface, IUser **out)
{ if (!out) return E_POINTER; *out=application_current_user(); IUser_AddRef(*out); return S_OK; }
static const IUserChangedEventArgsVtbl args_vtbl={args_query,args_addref,args_release,args_iids,args_name,args_trust,args_user};
/* All WinRT TypedEventHandler specializations share this ABI. The delegate is
 * retained as passed, without querying for an unrelated specialization's IID. */
struct event_delegate;
struct event_delegate_vtbl
{
    HRESULT (WINAPI *query)(struct event_delegate *,REFIID,void **);
    ULONG (WINAPI *addref)(struct event_delegate *);
    ULONG (WINAPI *release)(struct event_delegate *);
    HRESULT (WINAPI *invoke)(struct event_delegate *,IUserWatcher *,IInspectable *);
};
struct event_delegate { const struct event_delegate_vtbl *lpVtbl; };
static HRESULT notify(struct watcher *watcher,enum watcher_event_kind kind,IInspectable *args)
{
    struct watcher_handler *entry;
    IUnknown **handlers;
    unsigned count=0,i=0;
    AcquireSRWLockShared(&watcher->lock);
    LIST_FOR_EACH_ENTRY(entry,&watcher->handlers,struct watcher_handler,entry) if (entry->kind==kind) count++;
    handlers=calloc(count,sizeof(*handlers));
    if (!handlers && count) { ReleaseSRWLockShared(&watcher->lock); return E_OUTOFMEMORY; }
    LIST_FOR_EACH_ENTRY(entry,&watcher->handlers,struct watcher_handler,entry) if (entry->kind==kind)
    { handlers[i++]=entry->handler; IUnknown_AddRef(entry->handler); }
    ReleaseSRWLockShared(&watcher->lock);
    for (i=0;i<count;i++)
    {
        struct event_delegate *handler=(void *)handlers[i];
        handler->lpVtbl->invoke(handler,&watcher->iface,args);
        IUnknown_Release(handlers[i]);
    }
    free(handlers); return S_OK;
}
static HRESULT WINAPI watcher_start(IUserWatcher *iface)
{
    struct watcher *watcher=from_watcher(iface);
    struct changed_args *args;
    UserWatcherStatus status;
    HRESULT hr;
    if (!(args=calloc(1,sizeof(*args)))) return E_OUTOFMEMORY;
    args->iface.lpVtbl=&args_vtbl; args->ref=1;
    AcquireSRWLockExclusive(&watcher->lock);
    status=watcher->status;
    if (status==UserWatcherStatus_Created || status==UserWatcherStatus_Stopped) watcher->status=UserWatcherStatus_Started;
    ReleaseSRWLockExclusive(&watcher->lock);
    if (status!=UserWatcherStatus_Created && status!=UserWatcherStatus_Stopped)
    { IUserChangedEventArgs_Release(&args->iface); return E_ILLEGAL_METHOD_CALL; }
    IUserWatcher_AddRef(iface);
    hr=notify(watcher,WATCHER_ADDED,(IInspectable *)&args->iface);
    IUserChangedEventArgs_Release(&args->iface);
    AcquireSRWLockExclusive(&watcher->lock);
    status=watcher->status;
    if (status==UserWatcherStatus_Started) watcher->status=UserWatcherStatus_EnumerationCompleted;
    ReleaseSRWLockExclusive(&watcher->lock);
    if (status==UserWatcherStatus_Started && SUCCEEDED(hr)) hr=notify(watcher,WATCHER_ENUMERATION_COMPLETED,NULL);
    IUserWatcher_Release(iface); return hr;
}
static HRESULT WINAPI watcher_stop(IUserWatcher *iface)
{
    struct watcher *watcher=from_watcher(iface);
    UserWatcherStatus status;
    AcquireSRWLockExclusive(&watcher->lock); status=watcher->status;
    if (status==UserWatcherStatus_Started || status==UserWatcherStatus_EnumerationCompleted) watcher->status=UserWatcherStatus_Stopped;
    ReleaseSRWLockExclusive(&watcher->lock);
    if (status==UserWatcherStatus_Started || status==UserWatcherStatus_EnumerationCompleted)
    { IUserWatcher_AddRef(iface); notify(watcher,WATCHER_STOPPED,NULL); IUserWatcher_Release(iface); }
    return S_OK;
}
static HRESULT add_handler(IUserWatcher *iface,IUnknown *handler,EventRegistrationToken *token,enum watcher_event_kind kind)
{
    struct watcher *watcher=from_watcher(iface);
    struct watcher_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry=calloc(1,sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler=handler; entry->kind=kind; IUnknown_AddRef(handler);
    AcquireSRWLockExclusive(&watcher->lock); entry->token.value=++watcher->next_token;
    list_add_tail(&watcher->handlers,&entry->entry); *token=entry->token; ReleaseSRWLockExclusive(&watcher->lock); return S_OK;
}
static HRESULT remove_handler(IUserWatcher *iface,EventRegistrationToken token,enum watcher_event_kind kind)
{
    struct watcher *watcher=from_watcher(iface);
    struct watcher_handler *entry,*found=NULL;
    AcquireSRWLockExclusive(&watcher->lock);
    LIST_FOR_EACH_ENTRY(entry,&watcher->handlers,struct watcher_handler,entry)
        if (entry->kind==kind && entry->token.value==token.value) { list_remove(&entry->entry); found=entry; break; }
    ReleaseSRWLockExclusive(&watcher->lock);
    if (found) { IUnknown_Release(found->handler); free(found); } return S_OK;
}
#define WATCHER_EVENT(name,kind) \
static HRESULT WINAPI watcher_add_##name(IUserWatcher *iface,IUnknown *handler,EventRegistrationToken *token) { return add_handler(iface,handler,token,kind); } \
static HRESULT WINAPI watcher_remove_##name(IUserWatcher *iface,EventRegistrationToken token) { return remove_handler(iface,token,kind); }
WATCHER_EVENT(Added,WATCHER_ADDED)
WATCHER_EVENT(Removed,WATCHER_REMOVED)
WATCHER_EVENT(Updated,WATCHER_UPDATED)
WATCHER_EVENT(AuthenticationStatusChanged,WATCHER_AUTHENTICATION_STATUS_CHANGED)
WATCHER_EVENT(AuthenticationStatusChanging,WATCHER_AUTHENTICATION_STATUS_CHANGING)
WATCHER_EVENT(EnumerationCompleted,WATCHER_ENUMERATION_COMPLETED)
WATCHER_EVENT(Stopped,WATCHER_STOPPED)
static const IUserWatcherVtbl watcher_vtbl={watcher_query,watcher_addref,watcher_release,watcher_iids,watcher_name,watcher_trust,
    watcher_status,watcher_start,watcher_stop,watcher_add_Added,watcher_remove_Added,watcher_add_Removed,watcher_remove_Removed,
    watcher_add_Updated,watcher_remove_Updated,watcher_add_AuthenticationStatusChanged,watcher_remove_AuthenticationStatusChanged,
    watcher_add_AuthenticationStatusChanging,watcher_remove_AuthenticationStatusChanging,watcher_add_EnumerationCompleted,
    watcher_remove_EnumerationCompleted,watcher_add_Stopped,watcher_remove_Stopped};
HRESULT user_watcher_create(IInspectable **out)
{
    struct watcher *watcher; if (!out) return E_POINTER; *out=NULL;
    if (!(watcher=calloc(1,sizeof(*watcher)))) return E_OUTOFMEMORY;
    watcher->iface.lpVtbl=&watcher_vtbl; watcher->ref=1; InitializeSRWLock(&watcher->lock); list_init(&watcher->handlers);
    *out=(IInspectable *)&watcher->iface; return S_OK;
}
