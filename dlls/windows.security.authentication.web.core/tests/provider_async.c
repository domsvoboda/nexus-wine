/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG handler_refs = 1, calls;
static HRESULT WINAPI handler_query(IAsyncOperationCompletedHandler_WebAccountProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IAsyncOperationCompletedHandler_WebAccountProvider)) return E_NOINTERFACE;
    *out = iface; InterlockedIncrement(&handler_refs); return S_OK;
}
static ULONG WINAPI handler_addref(IAsyncOperationCompletedHandler_WebAccountProvider *iface) { return InterlockedIncrement(&handler_refs); }
static ULONG WINAPI handler_release(IAsyncOperationCompletedHandler_WebAccountProvider *iface) { return InterlockedDecrement(&handler_refs); }
static HRESULT WINAPI handler_invoke(IAsyncOperationCompletedHandler_WebAccountProvider *iface,
        IAsyncOperation_WebAccountProvider *op, AsyncStatus status)
{
    IWebAccountProvider *provider = (void *)1;
    if (status != Completed || FAILED(IAsyncOperation_WebAccountProvider_GetResults(op, &provider)) || provider) return E_FAIL;
    InterlockedIncrement(&calls); return S_OK;
}
static const IAsyncOperationCompletedHandler_WebAccountProviderVtbl handler_vtbl =
    {handler_query, handler_addref, handler_release, handler_invoke};
static IAsyncOperationCompletedHandler_WebAccountProvider handler = {&handler_vtbl};

int main(void)
{
    IAsyncOperation_WebAccountProvider *op;
    IAsyncOperationCompletedHandler_WebAccountProvider *returned;
    IWebAccountProvider *provider = (void *)1;
    IAsyncInfo *info;
    AsyncStatus status;
    HRESULT error;
    UINT32 id;
    int ret = 0;
    if (FAILED(web_auth_provider_completed(NULL, &op))) return 1;
    if (FAILED(IAsyncOperation_WebAccountProvider_QueryInterface(op, &IID_IAsyncInfo, (void **)&info))) return 2;
    if (FAILED(IAsyncInfo_get_Id(info, &id)) || !id) ret = 3;
    if (FAILED(IAsyncInfo_get_Status(info, &status)) || status != Completed) ret = 4;
    if (FAILED(IAsyncInfo_get_ErrorCode(info, &error)) || FAILED(error)) ret = 5;
    if (FAILED(IAsyncOperation_WebAccountProvider_GetResults(op, &provider)) || provider) ret = 6;
    if (FAILED(IAsyncOperation_WebAccountProvider_put_Completed(op, &handler)) || calls != 1 || handler_refs != 2) ret = 7;
    if (IAsyncOperation_WebAccountProvider_put_Completed(op, &handler) != E_ILLEGAL_DELEGATE_ASSIGNMENT) ret = 8;
    if (FAILED(IAsyncOperation_WebAccountProvider_get_Completed(op, &returned)) || returned != &handler) ret = 9;
    else IAsyncOperationCompletedHandler_WebAccountProvider_Release(returned);
    if (FAILED(IAsyncInfo_Cancel(info)) || FAILED(IAsyncInfo_Close(info))) ret = 10;
    if (IAsyncOperation_WebAccountProvider_GetResults(op, &provider) != E_ILLEGAL_METHOD_CALL) ret = 11;
    IAsyncInfo_Release(info); IAsyncOperation_WebAccountProvider_Release(op);
    if (handler_refs != 1) ret = 12;
    return ret;
}
