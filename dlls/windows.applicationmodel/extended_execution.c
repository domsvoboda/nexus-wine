/* Extended-execution requests without a background-lifetime broker.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "private.h"
#include "wine/list.h"
#include <stdlib.h>

static const GUID session_iid = {0xaf908a2d,0x118b,0x48f1,{0x93,0x08,0x0c,0x4f,0xc4,0x1e,0x20,0x0f}};
static const GUID result_iid = {0x1dbb1bc9,0x6cd7,0x5947,{0x8c,0xd1,0x29,0x63,0x2b,0x5a,0xa9,0x50}};
static const WCHAR class_name[] = L"Windows.ApplicationModel.ExtendedExecution.ExtendedExecutionSession";
struct revoked_handler { struct list entry; IUnknown *handler; INT64 token; };
struct execution_session
{
    IInspectable session;
    IClosable closable;
    LONG ref;
    SRWLOCK lock;
    BOOL closed;
    INT32 reason;
    UINT32 progress;
    HSTRING description;
    struct list handlers;
    INT64 next_token;
};
/* SDK IExtendedExecutionSession ABI. Enum properties have a 32-bit ABI. */
struct execution_vtbl
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get_reason)(IInspectable *, INT32 *);
    HRESULT (WINAPI *put_reason)(IInspectable *, INT32);
    HRESULT (WINAPI *get_description)(IInspectable *, HSTRING *);
    HRESULT (WINAPI *put_description)(IInspectable *, HSTRING);
    HRESULT (WINAPI *get_progress)(IInspectable *, UINT32 *);
    HRESULT (WINAPI *put_progress)(IInspectable *, UINT32);
    HRESULT (WINAPI *add_revoked)(IInspectable *, IUnknown *, EventRegistrationToken *);
    HRESULT (WINAPI *remove_revoked)(IInspectable *, EventRegistrationToken);
    HRESULT (WINAPI *request)(IInspectable *, IInspectable **);
};
static struct execution_session *from_session(IInspectable *iface)
{ return CONTAINING_RECORD(iface, struct execution_session, session); }
static HRESULT session_close(struct execution_session *session)
{
    struct revoked_handler *handler, *next;
    struct list handlers = LIST_INIT(handlers);
    HSTRING description;
    AcquireSRWLockExclusive(&session->lock);
    session->closed = TRUE;
    description = session->description;
    session->description = NULL;
    while (!list_empty(&session->handlers))
    {
        struct list *entry = list_head(&session->handlers);
        list_remove(entry);
        list_add_tail(&handlers, entry);
    }
    ReleaseSRWLockExclusive(&session->lock);
    LIST_FOR_EACH_ENTRY_SAFE(handler, next, &handlers, struct revoked_handler, entry)
    {
        list_remove(&handler->entry);
        IUnknown_Release(handler->handler);
        free(handler);
    }
    WindowsDeleteString(description);
    return S_OK;
}
static HRESULT WINAPI session_QueryInterface(IInspectable *iface, REFIID iid, void **out)
{
    struct execution_session *session = from_session(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &session_iid)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IClosable)) *out = &session->closable;
    else return E_NOINTERFACE;
    IInspectable_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI session_AddRef(IInspectable *iface) { return InterlockedIncrement(&from_session(iface)->ref); }
static ULONG WINAPI session_Release(IInspectable *iface)
{
    struct execution_session *session = from_session(iface);
    ULONG ref = InterlockedDecrement(&session->ref);
    if (!ref) { session_close(session); free(session); }
    return ref;
}
static HRESULT WINAPI session_GetIids(IInspectable *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = session_iid; (*iids)[1] = IID_IClosable; *count = 2;
    return S_OK;
}
static HRESULT WINAPI session_GetRuntimeClassName(IInspectable *iface, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name); }
static HRESULT WINAPI session_GetTrustLevel(IInspectable *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI session_get_reason(IInspectable *iface, INT32 *value)
{
    struct execution_session *session = from_session(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared(&session->lock);
    hr = session->closed ? RO_E_CLOSED : S_OK; *value = session->reason;
    ReleaseSRWLockShared(&session->lock);
    return hr;
}
static HRESULT WINAPI session_put_reason(IInspectable *iface, INT32 value)
{
    struct execution_session *session = from_session(iface);
    HRESULT hr;
    if (value < 0 || value > 2) return E_INVALIDARG;
    AcquireSRWLockExclusive(&session->lock);
    hr = session->closed ? RO_E_CLOSED : S_OK;
    if (SUCCEEDED(hr)) session->reason = value;
    ReleaseSRWLockExclusive(&session->lock);
    return hr;
}
static HRESULT WINAPI session_get_description(IInspectable *iface, HSTRING *value)
{
    struct execution_session *session = from_session(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared(&session->lock);
    hr = session->closed ? RO_E_CLOSED : WindowsDuplicateString(session->description, value);
    ReleaseSRWLockShared(&session->lock);
    return hr;
}
static HRESULT WINAPI session_put_description(IInspectable *iface, HSTRING value)
{
    struct execution_session *session = from_session(iface);
    HSTRING copy, old = NULL;
    HRESULT hr = WindowsDuplicateString(value, &copy);
    if (FAILED(hr)) return hr;
    AcquireSRWLockExclusive(&session->lock);
    if (session->closed) hr = RO_E_CLOSED;
    else { old = session->description; session->description = copy; copy = NULL; }
    ReleaseSRWLockExclusive(&session->lock);
    WindowsDeleteString(old); WindowsDeleteString(copy);
    return hr;
}
static HRESULT WINAPI session_get_progress(IInspectable *iface, UINT32 *value)
{
    struct execution_session *session = from_session(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    AcquireSRWLockShared(&session->lock);
    hr = session->closed ? RO_E_CLOSED : S_OK; *value = session->progress;
    ReleaseSRWLockShared(&session->lock);
    return hr;
}
static HRESULT WINAPI session_put_progress(IInspectable *iface, UINT32 value)
{
    struct execution_session *session = from_session(iface);
    HRESULT hr;
    if (value > 100) return E_INVALIDARG;
    AcquireSRWLockExclusive(&session->lock);
    hr = session->closed ? RO_E_CLOSED : S_OK;
    if (SUCCEEDED(hr)) session->progress = value;
    ReleaseSRWLockExclusive(&session->lock);
    return hr;
}
static HRESULT WINAPI session_add_revoked(IInspectable *iface, IUnknown *value, EventRegistrationToken *token)
{
    struct execution_session *session = from_session(iface);
    struct revoked_handler *handler;
    if (!value || !token) return E_POINTER;
    if (!(handler = malloc(sizeof(*handler)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(value); handler->handler = value;
    AcquireSRWLockExclusive(&session->lock);
    if (session->closed)
    {
        ReleaseSRWLockExclusive(&session->lock);
        IUnknown_Release(value); free(handler); return RO_E_CLOSED;
    }
    token->value = handler->token = ++session->next_token;
    list_add_tail(&session->handlers, &handler->entry);
    ReleaseSRWLockExclusive(&session->lock);
    return S_OK;
}
static HRESULT WINAPI session_remove_revoked(IInspectable *iface, EventRegistrationToken token)
{
    struct execution_session *session = from_session(iface);
    struct revoked_handler *handler, *found = NULL;
    AcquireSRWLockExclusive(&session->lock);
    LIST_FOR_EACH_ENTRY(handler, &session->handlers, struct revoked_handler, entry)
        if (handler->token == token.value) { found = handler; list_remove(&handler->entry); break; }
    ReleaseSRWLockExclusive(&session->lock);
    if (found) { IUnknown_Release(found->handler); free(found); }
    return S_OK;
}
static HRESULT WINAPI session_request(IInspectable *iface, IInspectable **out)
{
    struct execution_session *session = from_session(iface);
    BOOL closed;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&session->lock); closed = session->closed; ReleaseSRWLockShared(&session->lock);
    if (closed) return RO_E_CLOSED;
    /* ExtendedExecutionResult.Denied: no background-lifetime broker exists. */
    return completed_async_create(&result_iid, S_OK, 1, out);
}
static const struct execution_vtbl session_vtbl =
{
    {session_QueryInterface, session_AddRef, session_Release, session_GetIids, session_GetRuntimeClassName, session_GetTrustLevel},
    session_get_reason, session_put_reason, session_get_description, session_put_description,
    session_get_progress, session_put_progress, session_add_revoked, session_remove_revoked, session_request
};
DEFINE_IINSPECTABLE_(closable, IClosable, struct execution_session, from_closable, closable, &impl->session)
static HRESULT WINAPI closable_Close(IClosable *iface) { return session_close(from_closable(iface)); }
static const IClosableVtbl closable_vtbl = {closable_QueryInterface, closable_AddRef, closable_Release,
    closable_GetIids, closable_GetRuntimeClassName, closable_GetTrustLevel, closable_Close};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = iface; IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return session_GetRuntimeClassName(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return session_GetTrustLevel(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct execution_session *session;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(session = calloc(1, sizeof(*session)))) return E_OUTOFMEMORY;
    session->session.lpVtbl = &session_vtbl.inspectable; session->closable.lpVtbl = &closable_vtbl; session->ref = 1;
    list_init(&session->handlers);
    *out = &session->session;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *extended_execution_factory = &factory;
