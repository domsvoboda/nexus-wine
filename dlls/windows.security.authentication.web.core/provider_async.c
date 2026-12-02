/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

/* Provider discovery has no network work. Its result is already complete at
 * creation; token requests use a separate cancellable asynchronous path. */
struct provider_operation
{
    IAsyncOperation_WebAccountProvider IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    SRWLOCK lock;
    BOOL closed, handler_assigned;
    IWebAccountProvider *provider;
    IAsyncOperationCompletedHandler_WebAccountProvider *handler;
};
static LONG next_id;
static struct provider_operation *from_operation(IAsyncOperation_WebAccountProvider *iface)
{ return CONTAINING_RECORD(iface, struct provider_operation, IAsyncOperation_iface); }
static struct provider_operation *from_info(IAsyncInfo *iface)
{ return CONTAINING_RECORD(iface, struct provider_operation, IAsyncInfo_iface); }
static HRESULT WINAPI operation_query(IAsyncOperation_WebAccountProvider *iface, REFIID iid, void **out)
{
    struct provider_operation *op = from_operation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_WebAccountProvider)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &op->IAsyncInfo_iface;
    else return E_NOINTERFACE;
    IAsyncOperation_WebAccountProvider_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI operation_addref(IAsyncOperation_WebAccountProvider *iface)
{ return InterlockedIncrement(&from_operation(iface)->ref); }
static ULONG WINAPI operation_release(IAsyncOperation_WebAccountProvider *iface)
{
    struct provider_operation *op = from_operation(iface);
    ULONG ref = InterlockedDecrement(&op->ref);
    if (!ref)
    {
        if (op->provider) IWebAccountProvider_Release(op->provider);
        if (op->handler) IAsyncOperationCompletedHandler_WebAccountProvider_Release(op->handler);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_iids(IAsyncOperation_WebAccountProvider *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(2 * sizeof(*result)))) return E_OUTOFMEMORY;
    result[0] = IID_IAsyncOperation_WebAccountProvider; result[1] = IID_IAsyncInfo;
    *count = 2; *iids = result;
    return S_OK;
}
static HRESULT WINAPI operation_name(IAsyncOperation_WebAccountProvider *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI operation_trust(IAsyncOperation_WebAccountProvider *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI operation_put_completed(IAsyncOperation_WebAccountProvider *iface,
        IAsyncOperationCompletedHandler_WebAccountProvider *handler)
{
    struct provider_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->handler_assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->handler_assigned = TRUE;
        op->handler = handler;
        if (handler) IAsyncOperationCompletedHandler_WebAccountProvider_AddRef(handler);
    }
    ReleaseSRWLockExclusive(&op->lock);
    if (SUCCEEDED(hr) && handler)
    {
        IAsyncOperation_WebAccountProvider_AddRef(iface);
        IAsyncOperationCompletedHandler_WebAccountProvider_AddRef(handler);
        IAsyncOperationCompletedHandler_WebAccountProvider_Invoke(handler, iface, Completed);
        IAsyncOperationCompletedHandler_WebAccountProvider_Release(handler);
        IAsyncOperation_WebAccountProvider_Release(iface);
    }
    return hr;
}
static HRESULT WINAPI operation_get_completed(IAsyncOperation_WebAccountProvider *iface,
        IAsyncOperationCompletedHandler_WebAccountProvider **out)
{
    struct provider_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->handler)) IAsyncOperationCompletedHandler_WebAccountProvider_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI operation_results(IAsyncOperation_WebAccountProvider *iface, IWebAccountProvider **out)
{
    struct provider_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->provider)) IWebAccountProvider_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static const IAsyncOperation_WebAccountProviderVtbl operation_vtbl = {operation_query, operation_addref,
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
    struct provider_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->id;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *out)
{
    struct provider_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = Completed;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *out)
{
    struct provider_operation *op = from_info(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface)
{
    struct provider_operation *op = from_info(iface);
    HRESULT hr;
    AcquireSRWLockShared(&op->lock);
    hr = op->closed ? E_ILLEGAL_METHOD_CALL : S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct provider_operation *op = from_info(iface);
    AcquireSRWLockExclusive(&op->lock);
    op->closed = TRUE;
    ReleaseSRWLockExclusive(&op->lock);
    return S_OK;
}
static const IAsyncInfoVtbl info_vtbl = {info_query, info_addref, info_release, info_iids, info_name,
    info_trust, info_id, info_status, info_error, info_cancel, info_close};

HRESULT web_auth_provider_completed(IWebAccountProvider *provider, IAsyncOperation_WebAccountProvider **out)
{
    struct provider_operation *op;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(op = calloc(1, sizeof(*op)))) return E_OUTOFMEMORY;
    op->IAsyncOperation_iface.lpVtbl = &operation_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &info_vtbl;
    op->ref = 1;
    op->id = InterlockedIncrement(&next_id);
    InitializeSRWLock(&op->lock);
    if ((op->provider = provider)) IWebAccountProvider_AddRef(provider);
    *out = &op->IAsyncOperation_iface;
    return S_OK;
}
