/* Completed WinRT operations used by URI discovery and unavailable push services.
 * Successful results can hold a 32-bit enum or an HSTRING. Failed operations never
 * write a result and can be used with any WinRT IAsyncOperation result ABI.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "private.h"
#include <stdlib.h>

struct completed_operation
{
    IAsyncOperation_IInspectable operation;
    IAsyncInfo info;
    LONG ref;
    SRWLOCK lock;
    IAsyncOperationCompletedHandler_IInspectable *handler;
    UINT32 result;
    HSTRING string_result;
    BOOL is_string;
    HRESULT error;
    IID iid;
    UINT32 id;
    BOOL assigned, closed;
};
static struct completed_operation *impl_from_operation( IAsyncOperation_IInspectable *iface )
{
    return CONTAINING_RECORD(iface, struct completed_operation, operation);
}
static HRESULT WINAPI operation_QueryInterface( IAsyncOperation_IInspectable *iface, REFIID iid, void **out )
{
    struct completed_operation *op = impl_from_operation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &op->iid)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &op->info;
    else return E_NOINTERFACE;
    IAsyncOperation_IInspectable_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI operation_AddRef( IAsyncOperation_IInspectable *iface )
{
    return InterlockedIncrement(&impl_from_operation(iface)->ref);
}
static ULONG WINAPI operation_Release( IAsyncOperation_IInspectable *iface )
{
    struct completed_operation *op = impl_from_operation(iface);
    ULONG ref = InterlockedDecrement(&op->ref);
    if (!ref)
    {
        if (op->handler) IAsyncOperationCompletedHandler_IInspectable_Release(op->handler);
        WindowsDeleteString(op->string_result);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_GetIids( IAsyncOperation_IInspectable *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = impl_from_operation(iface)->iid;
    (*iids)[1] = IID_IAsyncInfo;
    *count = 2;
    return S_OK;
}
static HRESULT WINAPI operation_GetRuntimeClassName( IAsyncOperation_IInspectable *iface, HSTRING *name )
{
    if (!name) return E_POINTER;
    *name = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI operation_GetTrustLevel( IAsyncOperation_IInspectable *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI operation_put_Completed( IAsyncOperation_IInspectable *iface,
        IAsyncOperationCompletedHandler_IInspectable *handler )
{
    struct completed_operation *op = impl_from_operation(iface);
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->assigned = TRUE;
        op->handler = handler;
        if (handler)
        {
            IAsyncOperationCompletedHandler_IInspectable_AddRef(handler);
            IAsyncOperationCompletedHandler_IInspectable_AddRef(handler);
            operation_AddRef(iface);
        }
    }
    ReleaseSRWLockExclusive(&op->lock);
    if (SUCCEEDED(hr) && handler)
    {
        IAsyncOperationCompletedHandler_IInspectable_Invoke(handler, iface, FAILED(op->error) ? Error : Completed);
        IAsyncOperationCompletedHandler_IInspectable_Release(handler);
        operation_Release(iface);
    }
    return hr;
}
static HRESULT WINAPI operation_get_Completed( IAsyncOperation_IInspectable *iface,
        IAsyncOperationCompletedHandler_IInspectable **handler )
{
    struct completed_operation *op = impl_from_operation(iface);
    HRESULT hr = S_OK;
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*handler = op->handler)) IAsyncOperationCompletedHandler_IInspectable_AddRef(*handler);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI operation_GetResults( IAsyncOperation_IInspectable *iface, IInspectable **result )
{
    struct completed_operation *op = impl_from_operation(iface);
    HRESULT hr = S_OK;
    if (!result) return E_POINTER;

    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (FAILED(op->error)) hr = op->error;
    else if (op->is_string) hr = WindowsDuplicateString(op->string_result, (HSTRING *)result);
    else *(UINT32 *)result = op->result;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static const IAsyncOperation_IInspectableVtbl operation_vtbl =
{
    operation_QueryInterface, operation_AddRef, operation_Release, operation_GetIids,
    operation_GetRuntimeClassName, operation_GetTrustLevel, operation_put_Completed,
    operation_get_Completed, operation_GetResults
};
DEFINE_IINSPECTABLE_( info, IAsyncInfo, struct completed_operation, impl_from_info, info, &impl->operation )
static HRESULT info_check_open( IAsyncInfo *iface )
{
    struct completed_operation *op = impl_from_info(iface);
    HRESULT hr;
    AcquireSRWLockShared(&op->lock);
    hr = op->closed ? E_ILLEGAL_METHOD_CALL : S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = impl_from_info(iface)->id;
    return info_check_open(iface);
}
static HRESULT WINAPI info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    if (!status) return E_POINTER;
    *status = FAILED(impl_from_info(iface)->error) ? Error : Completed;
    return info_check_open(iface);
}
static HRESULT WINAPI info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error )
{
    if (!error) return E_POINTER;
    *error = impl_from_info(iface)->error;
    return info_check_open(iface);
}
static HRESULT WINAPI info_Cancel( IAsyncInfo *iface )
{
    return info_check_open(iface);
}
static HRESULT WINAPI info_Close( IAsyncInfo *iface )
{
    struct completed_operation *op = impl_from_info(iface);
    IAsyncOperationCompletedHandler_IInspectable *handler;
    AcquireSRWLockExclusive(&op->lock);
    op->closed = TRUE;
    handler = op->handler;
    op->handler = NULL;
    ReleaseSRWLockExclusive(&op->lock);
    if (handler) IAsyncOperationCompletedHandler_IInspectable_Release(handler);
    return S_OK;
}
static const IAsyncInfoVtbl info_vtbl =
{
    info_QueryInterface, info_AddRef, info_Release, info_GetIids, info_GetRuntimeClassName,
    info_GetTrustLevel, info_get_Id, info_get_Status, info_get_ErrorCode, info_Cancel, info_Close
};

static HRESULT create_completed_operation( REFIID iid, HRESULT error, UINT32 result,
                                           BOOL is_string, HSTRING string, IInspectable **out )
{
    static LONG next_id;
    struct completed_operation *op;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(op = calloc(1, sizeof(*op)))) return E_OUTOFMEMORY;
    op->operation.lpVtbl = &operation_vtbl;
    op->info.lpVtbl = &info_vtbl;
    op->ref = 1;
    op->result = result;
    op->is_string = is_string;
    if (is_string && FAILED(hr = WindowsDuplicateString(string, &op->string_result)))
    {
        free(op);
        return hr;
    }
    op->iid = *iid;
    op->error = error;
    op->id = InterlockedIncrement(&next_id);
    *out = (IInspectable *)&op->operation;
    return S_OK;
}


HRESULT completed_async_create( REFIID iid, HRESULT error, UINT32 result, IInspectable **out )
{
    return create_completed_operation( iid, error, result, FALSE, NULL, out );
}

HRESULT completed_async_hstring_create( HRESULT error, HSTRING result, IAsyncOperation_HSTRING **out )
{
    return create_completed_operation( &IID_IAsyncOperation_HSTRING, error, 0, TRUE, result,
                                       (IInspectable **)out );
}
