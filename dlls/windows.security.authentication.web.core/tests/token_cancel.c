/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG handler_refs = 1, calls;
static HRESULT WINAPI handler_query(IAsyncOperationCompletedHandler_WebTokenRequestResult *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IAsyncOperationCompletedHandler_WebTokenRequestResult)) return E_NOINTERFACE;
    *out = iface; InterlockedIncrement(&handler_refs); return S_OK;
}
static ULONG WINAPI handler_addref(IAsyncOperationCompletedHandler_WebTokenRequestResult *iface) { return InterlockedIncrement(&handler_refs); }
static ULONG WINAPI handler_release(IAsyncOperationCompletedHandler_WebTokenRequestResult *iface) { return InterlockedDecrement(&handler_refs); }
static HRESULT WINAPI handler_invoke(IAsyncOperationCompletedHandler_WebTokenRequestResult *iface,
        IAsyncOperation_WebTokenRequestResult *op, AsyncStatus status)
{
    if (status != Canceled) return E_FAIL;
    InterlockedIncrement(&calls); return S_OK;
}
static const IAsyncOperationCompletedHandler_WebTokenRequestResultVtbl handler_vtbl =
    {handler_query, handler_addref, handler_release, handler_invoke};
static IAsyncOperationCompletedHandler_WebTokenRequestResult handler = {&handler_vtbl};

int main(void)
{
    struct web_auth_snapshot snapshot = {0};
    struct web_auth_package_context context = {0};
    IAsyncOperation_WebTokenRequestResult *op;
    IWebTokenRequestResult *result;
    IAsyncInfo *info;
    AsyncStatus status;
    HANDLE entered;
#ifdef TEST_CANCEL_REQUEST
    HANDLE runtime_canceled;
#endif
    HRESULT error;
    int ret = 0;
    strcpy(context.package_family, "Fixture.Package_123"); context.title_id = 4660;
#ifdef TEST_CANCEL_REQUEST
    strcpy(context.client_id, "fixture-client");
    WindowsCreateString(L"GET", 3, &snapshot.method);
    WindowsCreateString(L"https://example.invalid", 23, &snapshot.url);
    snapshot.present = WEB_AUTH_HAS_METHOD | WEB_AUTH_HAS_URL;
    if (!(entered = CreateEventW(NULL, TRUE, FALSE, L"Local\\NexusWineFixtureRequestEntered"))) return 1;
    if (!(runtime_canceled = CreateEventW(NULL, TRUE, FALSE, L"Local\\NexusWineFixtureRuntimeCanceled"))) return 1;
    SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", "1");
    SetEnvironmentVariableA("NEXUS_FIXTURE_DELAY_REQUEST", "1");
#else
    if (!(entered = CreateEventW(NULL, TRUE, FALSE, L"Local\\NexusWineFixtureResolverEntered"))) return 1;
    SetEnvironmentVariableA("NEXUS_FIXTURE_DELAY", "1");
    SetEnvironmentVariableA("NEXUS_FIXTURE_POLICY", "1");
#endif
    if (FAILED(web_auth_token_start(&snapshot, &context, &op))) return 2;
    if (FAILED(IAsyncOperation_WebTokenRequestResult_QueryInterface(op, &IID_IAsyncInfo, (void **)&info))) return 3;
    if (FAILED(IAsyncOperation_WebTokenRequestResult_put_Completed(op, &handler))) return 4;
    if (WaitForSingleObject(entered, 10000) != WAIT_OBJECT_0) return 5;
    if (IAsyncOperation_WebTokenRequestResult_GetResults(op, &result) != E_ILLEGAL_METHOD_CALL) ret = 6;
    if (FAILED(IAsyncInfo_Cancel(info))) ret = 7;
#ifdef TEST_CANCEL_REQUEST
    if (WaitForSingleObject(runtime_canceled, 5000) != WAIT_OBJECT_0) ret = 14;
#endif
    if (FAILED(IAsyncInfo_get_Status(info, &status)) || status != Canceled || calls != 1) ret = 8;
    if (FAILED(IAsyncInfo_get_ErrorCode(info, &error)) || error != E_ABORT) ret = 9;
    if (IAsyncOperation_WebTokenRequestResult_GetResults(op, &result) != E_ABORT) ret = 10;
    if (FAILED(IAsyncInfo_Close(info))) ret = 11;
    Sleep(800);
    if (calls != 1) ret = 12;
    IAsyncInfo_Release(info); IAsyncOperation_WebTokenRequestResult_Release(op);
    if (handler_refs != 1) ret = 13;
    CloseHandle(entered);
#ifdef TEST_CANCEL_REQUEST
    CloseHandle(runtime_canceled);
    SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", NULL);
    SetEnvironmentVariableA("NEXUS_FIXTURE_DELAY_REQUEST", NULL);
#else
    SetEnvironmentVariableA("NEXUS_FIXTURE_DELAY", NULL);
    SetEnvironmentVariableA("NEXUS_FIXTURE_POLICY", NULL);
#endif
    return ret;
}
