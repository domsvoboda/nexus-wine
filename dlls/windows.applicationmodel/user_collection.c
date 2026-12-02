/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#define WIDL_using_Windows_System
#include "private.h"

struct user_vector { IVectorView_User view; IIterable_User iterable; LONG ref; IUser *item; };
struct user_iterator { IIterator_User iface; LONG ref; IUser *item; BOOL current; };
static struct user_vector *from_view(IVectorView_User *iface)
{ return CONTAINING_RECORD(iface, struct user_vector, view); }
static struct user_vector *from_iterable(IIterable_User *iface)
{ return CONTAINING_RECORD(iface, struct user_vector, iterable); }
static struct user_iterator *from_iterator(IIterator_User *iface)
{ return CONTAINING_RECORD(iface, struct user_iterator, iface); }
static HRESULT WINAPI view_query(IVectorView_User *iface, REFIID iid, void **out)
{
    struct user_vector *vector = from_view(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_User)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_User)) *out = &vector->iterable;
    else return E_NOINTERFACE;
    IVectorView_User_AddRef(iface); return S_OK;
}
static ULONG WINAPI view_addref(IVectorView_User *iface) { return InterlockedIncrement(&from_view(iface)->ref); }
static ULONG WINAPI view_release(IVectorView_User *iface)
{
    struct user_vector *vector = from_view(iface);
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) { if (vector->item) IUser_Release(vector->item); free(vector); }
    return ref;
}
static HRESULT WINAPI view_iids(IVectorView_User *iface, ULONG *count, IID **out)
{
    IID *iids;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iids = CoTaskMemAlloc(2 * sizeof(*iids)))) return E_OUTOFMEMORY;
    iids[0] = IID_IVectorView_User; iids[1] = IID_IIterable_User;
    *count = 2; *out = iids; return S_OK;
}
static HRESULT WINAPI view_name(IVectorView_User *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI view_trust(IVectorView_User *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI view_at(IVectorView_User *iface, UINT32 index, IUser **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (index || !from_view(iface)->item) return E_BOUNDS;
    *out = from_view(iface)->item; IUser_AddRef(*out); return S_OK;
}
static HRESULT WINAPI view_size(IVectorView_User *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = !!from_view(iface)->item; return S_OK; }
static HRESULT WINAPI view_index(IVectorView_User *iface, IUser *value, UINT32 *index, boolean *found)
{ if (!index || !found) return E_POINTER; *index = 0; *found = value && value == from_view(iface)->item; return S_OK; }
static HRESULT WINAPI view_many(IVectorView_User *iface, UINT32 start, UINT32 capacity,
        IUser **items, UINT32 *out)
{
    if (!out || (capacity && !items)) return E_POINTER;
    *out = 0;
    if (start > !!from_view(iface)->item) return E_BOUNDS;
    if (!start && capacity && from_view(iface)->item) { items[0] = from_view(iface)->item; IUser_AddRef(items[0]); *out = 1; }
    return S_OK;
}
static const IVectorView_UserVtbl view_vtbl = {view_query, view_addref, view_release, view_iids,
    view_name, view_trust, view_at, view_size, view_index, view_many};
static HRESULT WINAPI iterator_query(IIterator_User *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IIterator_User)) return E_NOINTERFACE;
    *out = iface; IIterator_User_AddRef(iface); return S_OK;
}
static ULONG WINAPI iterator_addref(IIterator_User *iface) { return InterlockedIncrement(&from_iterator(iface)->ref); }
static ULONG WINAPI iterator_release(IIterator_User *iface)
{
    struct user_iterator *iterator = from_iterator(iface);
    ULONG ref = InterlockedDecrement(&iterator->ref);
    if (!ref) { if (iterator->item) IUser_Release(iterator->item); free(iterator); }
    return ref;
}
static HRESULT WINAPI iterator_iids(IIterator_User *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IIterator_User; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI iterator_name(IIterator_User *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_trust(IIterator_User *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI iterator_current(IIterator_User *iface, IUser **out)
{
    struct user_iterator *iterator = from_iterator(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iterator->current) return E_BOUNDS;
    *out = iterator->item; IUser_AddRef(*out); return S_OK;
}
static HRESULT WINAPI iterator_has(IIterator_User *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_iterator(iface)->current; return S_OK; }
static HRESULT WINAPI iterator_move(IIterator_User *iface, boolean *out)
{ if (!out) return E_POINTER; from_iterator(iface)->current = FALSE; *out = FALSE; return S_OK; }
static HRESULT WINAPI iterator_many(IIterator_User *iface, UINT32 capacity, IUser **items, UINT32 *out)
{
    struct user_iterator *iterator = from_iterator(iface);
    if (!out || (capacity && !items)) return E_POINTER;
    *out = 0;
    if (capacity && iterator->current)
    { items[0] = iterator->item; IUser_AddRef(items[0]); *out = 1; iterator->current = FALSE; }
    return S_OK;
}
static const IIterator_UserVtbl iterator_vtbl = {iterator_query, iterator_addref, iterator_release,
    iterator_iids, iterator_name, iterator_trust, iterator_current, iterator_has, iterator_move, iterator_many};
static HRESULT WINAPI iterable_query(IIterable_User *iface, REFIID iid, void **out)
{ return view_query(&from_iterable(iface)->view, iid, out); }
static ULONG WINAPI iterable_addref(IIterable_User *iface) { return view_addref(&from_iterable(iface)->view); }
static ULONG WINAPI iterable_release(IIterable_User *iface) { return view_release(&from_iterable(iface)->view); }
static HRESULT WINAPI iterable_iids(IIterable_User *iface, ULONG *count, IID **out)
{ return view_iids(&from_iterable(iface)->view, count, out); }
static HRESULT WINAPI iterable_name(IIterable_User *iface, HSTRING *out) { return view_name(&from_iterable(iface)->view, out); }
static HRESULT WINAPI iterable_trust(IIterable_User *iface, TrustLevel *out) { return view_trust(&from_iterable(iface)->view, out); }
static HRESULT WINAPI iterable_first(IIterable_User *iface, IIterator_User **out)
{
    struct user_iterator *iterator;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->iface.lpVtbl = &iterator_vtbl; iterator->ref = 1; iterator->current = !!from_iterable(iface)->item;
    iterator->item = from_iterable(iface)->item; if (iterator->item) IUser_AddRef(iterator->item);
    *out = &iterator->iface; return S_OK;
}
static const IIterable_UserVtbl iterable_vtbl = {iterable_query, iterable_addref, iterable_release,
    iterable_iids, iterable_name, iterable_trust, iterable_first};
HRESULT user_vector_create(IUser *response, IVectorView_User **out)
{
    struct user_vector *vector;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    vector->view.lpVtbl = &view_vtbl; vector->iterable.lpVtbl = &iterable_vtbl; vector->ref = 1;
    vector->item = response; if (response) IUser_AddRef(response);
    *out = &vector->view; return S_OK;
}

/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

/* Provider discovery has no network work. Its result is already complete at
 * creation; token requests use a separate cancellable asynchronous path. */
struct user_list_operation
{
    IAsyncOperation_IVectorView_User IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    SRWLOCK lock;
    BOOL closed, handler_assigned;
    IVectorView_User *provider;
    IAsyncOperationCompletedHandler_IVectorView_User *handler;
};
static LONG next_id;
static struct user_list_operation *from_operation(IAsyncOperation_IVectorView_User *iface)
{ return CONTAINING_RECORD(iface, struct user_list_operation, IAsyncOperation_iface); }
static struct user_list_operation *from_info(IAsyncInfo *iface)
{ return CONTAINING_RECORD(iface, struct user_list_operation, IAsyncInfo_iface); }
static HRESULT WINAPI operation_query(IAsyncOperation_IVectorView_User *iface, REFIID iid, void **out)
{
    struct user_list_operation *op = from_operation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_IVectorView_User)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &op->IAsyncInfo_iface;
    else return E_NOINTERFACE;
    IAsyncOperation_IVectorView_User_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI operation_addref(IAsyncOperation_IVectorView_User *iface)
{ return InterlockedIncrement(&from_operation(iface)->ref); }
static ULONG WINAPI operation_release(IAsyncOperation_IVectorView_User *iface)
{
    struct user_list_operation *op = from_operation(iface);
    ULONG ref = InterlockedDecrement(&op->ref);
    if (!ref)
    {
        if (op->provider) IVectorView_User_Release(op->provider);
        if (op->handler) IAsyncOperationCompletedHandler_IVectorView_User_Release(op->handler);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_iids(IAsyncOperation_IVectorView_User *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(2 * sizeof(*result)))) return E_OUTOFMEMORY;
    result[0] = IID_IAsyncOperation_IVectorView_User; result[1] = IID_IAsyncInfo;
    *count = 2; *iids = result;
    return S_OK;
}
static HRESULT WINAPI operation_name(IAsyncOperation_IVectorView_User *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI operation_trust(IAsyncOperation_IVectorView_User *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI operation_put_completed(IAsyncOperation_IVectorView_User *iface,
        IAsyncOperationCompletedHandler_IVectorView_User *handler)
{
    struct user_list_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->handler_assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->handler_assigned = TRUE;
        op->handler = handler;
        if (handler) IAsyncOperationCompletedHandler_IVectorView_User_AddRef(handler);
    }
    ReleaseSRWLockExclusive(&op->lock);
    if (SUCCEEDED(hr) && handler)
    {
        IAsyncOperation_IVectorView_User_AddRef(iface);
        IAsyncOperationCompletedHandler_IVectorView_User_AddRef(handler);
        IAsyncOperationCompletedHandler_IVectorView_User_Invoke(handler, iface, Completed);
        IAsyncOperationCompletedHandler_IVectorView_User_Release(handler);
        IAsyncOperation_IVectorView_User_Release(iface);
    }
    return hr;
}
static HRESULT WINAPI operation_get_completed(IAsyncOperation_IVectorView_User *iface,
        IAsyncOperationCompletedHandler_IVectorView_User **out)
{
    struct user_list_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->handler)) IAsyncOperationCompletedHandler_IVectorView_User_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI operation_results(IAsyncOperation_IVectorView_User *iface, IVectorView_User **out)
{
    struct user_list_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->provider)) IVectorView_User_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static const IAsyncOperation_IVectorView_UserVtbl operation_vtbl = {operation_query, operation_addref,
    operation_release, operation_iids, operation_name, operation_trust, operation_put_completed,
    operation_get_completed, operation_results};
static HRESULT WINAPI info_query(IAsyncInfo *iface, REFIID iid, void **out)
{ return operation_query(&from_info(iface)->IAsyncOperation_iface, iid, out); }
static ULONG WINAPI info_addref(IAsyncInfo *iface) { return operation_addref(&from_info(iface)->IAsyncOperation_iface); }
static ULONG WINAPI info_release(IAsyncInfo *iface) { return operation_release(&from_info(iface)->IAsyncOperation_iface); }
static HRESULT WINAPI info_iids(IAsyncInfo *iface, ULONG *count, IID **iids)
{ return operation_iids(&from_info(iface)->IAsyncOperation_iface, count, iids); }
static HRESULT WINAPI info_name(IAsyncInfo *iface, HSTRING *out) { return operation_name(&from_info(iface)->IAsyncOperation_iface, out); }
static HRESULT WINAPI info_trust(IAsyncInfo *iface, TrustLevel *out) { return operation_trust(&from_info(iface)->IAsyncOperation_iface, out); }
static HRESULT WINAPI info_id(IAsyncInfo *iface, UINT32 *out)
{
    struct user_list_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->id;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *out)
{
    struct user_list_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = Completed;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *out)
{
    struct user_list_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface)
{
    struct user_list_operation *op = from_info(iface);
    HRESULT hr;
    AcquireSRWLockShared(&op->lock);
    hr = op->closed ? E_ILLEGAL_METHOD_CALL : S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct user_list_operation *op = from_info(iface);
    AcquireSRWLockExclusive(&op->lock);
    op->closed = TRUE;
    ReleaseSRWLockExclusive(&op->lock);
    return S_OK;
}
static const IAsyncInfoVtbl info_vtbl = {info_query, info_addref, info_release, info_iids, info_name,
    info_trust, info_id, info_status, info_error, info_cancel, info_close};

HRESULT user_list_completed(IVectorView_User *provider, IAsyncOperation_IVectorView_User **out)
{
    struct user_list_operation *op;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(op = calloc(1, sizeof(*op)))) return E_OUTOFMEMORY;
    op->IAsyncOperation_iface.lpVtbl = &operation_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &info_vtbl;
    op->ref = 1;
    op->id = InterlockedIncrement(&next_id);
    InitializeSRWLock(&op->lock);
    if ((op->provider = provider)) IVectorView_User_AddRef(provider);
    *out = &op->IAsyncOperation_iface;
    return S_OK;
}
