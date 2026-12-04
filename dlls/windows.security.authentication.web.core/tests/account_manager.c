/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG refs = 1;
static ULONG WINAPI provider_addref(IWebAccountProvider *iface) { return InterlockedIncrement(&refs); }
static ULONG WINAPI provider_release(IWebAccountProvider *iface) { return InterlockedDecrement(&refs); }
static const IWebAccountProviderVtbl provider_vtbl = {.AddRef = provider_addref, .Release = provider_release};
static IWebAccountProvider provider = {&provider_vtbl};
BOOL web_auth_is_provider(IWebAccountProvider *value) { return value == &provider; }
HRESULT web_auth_create_provider(IWebAccountProvider **out)
{ if (!out) return E_POINTER; *out = &provider; IWebAccountProvider_AddRef(*out); return S_OK; }
static HSTRING hs(const WCHAR *text) { HSTRING result = NULL; WindowsCreateString(text, lstrlenW(text), &result); return result; }
static int check(IWebAuthenticationCoreManagerStatics *manager, IWebTokenRequest *request,
        IWebAccount *account, BOOL interactive, WebTokenRequestStatus expected)
{
    IAsyncOperation_WebTokenRequestResult *operation;
    IWebTokenRequestResult *result;
    IAsyncInfo *info;
    AsyncStatus state = Started;
    WebTokenRequestStatus status;
    unsigned int count;
    HRESULT hr;
    SetEnvironmentVariableA("NEXUS_FIXTURE_INTENT", interactive ? "1" : "0");
    SetEnvironmentVariableA("NEXUS_FIXTURE_OUTCOME", interactive ? "5" : "2");
    hr = interactive ? IWebAuthenticationCoreManagerStatics_RequestTokenWithWebAccountAsync(manager, request, account, &operation) :
        IWebAuthenticationCoreManagerStatics_GetTokenSilentlyWithWebAccountAsync(manager, request, account, &operation);
    if (FAILED(hr)) return 1;
    if (FAILED(IAsyncOperation_WebTokenRequestResult_QueryInterface(operation, &IID_IAsyncInfo, (void **)&info))) return 2;
    for (count = 0; count < 500 && state == Started; ++count)
    { if (FAILED(IAsyncInfo_get_Status(info, &state))) return 3; Sleep(10); }
    if (state != Completed || FAILED(IAsyncOperation_WebTokenRequestResult_GetResults(operation, &result))) return 4;
    if (FAILED(IWebTokenRequestResult_get_ResponseStatus(result, &status)) || status != expected) return 5;
    IWebTokenRequestResult_Release(result); IAsyncInfo_Close(info); IAsyncInfo_Release(info);
    IAsyncOperation_WebTokenRequestResult_Release(operation);
    return 0;
}
int main(void)
{
    IWebAuthenticationCoreManagerStatics *manager;
    IWebTokenRequest *request;
    IWebAccount *account, *changed;
    IMap_HSTRING_HSTRING *properties;
    HSTRING id = hs(L"synthetic-id"), key = hs(L"HttpMethod"), value = hs(L"GET"), urlkey = hs(L"Url"), url = hs(L"https://example.invalid");
    char handle[65];
    boolean replaced;
    int ret;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    memset(handle, 'b', 64); handle[64] = 0;
    if (FAILED(web_auth_create_account(&provider, id, handle, 7, &account)) ||
        FAILED(web_auth_create_account(&provider, id, handle, 8, &changed))) return 2;
    if (FAILED(web_auth_create_request(&provider, NULL, NULL, WebTokenRequestPromptType_Default, &request))) return 3;
    if (FAILED(IWebTokenRequest_get_Properties(request, &properties))) return 4;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(properties, key, value, &replaced)) ||
        FAILED(IMap_HSTRING_HSTRING_Insert(properties, urlkey, url, &replaced))) return 5;
    IMap_HSTRING_HSTRING_Release(properties);
    if (FAILED(IActivationFactory_QueryInterface(web_auth_manager_factory(), &IID_IWebAuthenticationCoreManagerStatics, (void **)&manager))) return 6;
    SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", "1");
    if ((ret = check(manager, request, account, FALSE, WebTokenRequestStatus_ProviderError))) return 10 + ret;
    if ((ret = check(manager, request, changed, FALSE, WebTokenRequestStatus_AccountSwitch))) return 20 + ret;
    if ((ret = check(manager, request, account, TRUE, WebTokenRequestStatus_UserInteractionRequired))) return 30 + ret;
    IWebAuthenticationCoreManagerStatics_Release(manager); IWebTokenRequest_Release(request);
    IWebAccount_Release(account); IWebAccount_Release(changed);
    WindowsDeleteString(id); WindowsDeleteString(key); WindowsDeleteString(value); WindowsDeleteString(urlkey); WindowsDeleteString(url);
    RoUninitialize();
    return refs == 1 ? 0 : 40;
}
