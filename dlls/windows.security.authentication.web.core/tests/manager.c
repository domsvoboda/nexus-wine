/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include <stdlib.h>
static HSTRING hs(const WCHAR *text) { HSTRING result = NULL; WindowsCreateString(text, lstrlenW(text), &result); return result; }
int main(int argc, char **argv)
{
    IWebAuthenticationCoreManagerStatics *manager;
    IAsyncOperation_WebAccountProvider *op;
    IWebAccountProvider *provider;
    IWebTokenRequestFactory *request_factory;
    IWebTokenRequest *request;
    IAsyncOperation_WebTokenRequestResult *token_op;
    IWebTokenRequestResult *token_result;
    IWebProviderError *provider_error;
    IVectorView_WebTokenResponse *responses;
    WebTokenRequestStatus token_status;
    IAsyncInfo *info;
    HSTRING cls = hs(L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager");
    HSTRING unknown = hs(L"https://example.invalid"), xbox = hs(L"https://xsts.auth.xboxlive.com"), id;
    HSTRING request_class = hs(L"Windows.Security.Authentication.Web.Core.WebTokenRequest");
    HRESULT hr;
    int ret = 0, available = argc > 1 && atoi(argv[1]);
    BOOL interactive = argc > 4 && !strcmp(argv[4], "interactive");
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(RoGetActivationFactory(cls, &IID_IWebAuthenticationCoreManagerStatics, (void **)&manager))) return 2;
    if (FAILED(IWebAuthenticationCoreManagerStatics_FindAccountProviderAsync(manager, unknown, &op))) return 3;
    if (FAILED(IAsyncOperation_WebAccountProvider_GetResults(op, &provider)) || provider) ret = 4;
    if (FAILED(IAsyncOperation_WebAccountProvider_QueryInterface(op, &IID_IAsyncInfo, (void **)&info))) ret = 5;
    else { IAsyncInfo_Close(info); IAsyncInfo_Release(info); }
    IAsyncOperation_WebAccountProvider_Release(op);
    hr = IWebAuthenticationCoreManagerStatics_FindAccountProviderAsync(manager, xbox, &op);
    if (!available) { if (SUCCEEDED(hr)) ret = 6; }
    else if (FAILED(hr)) ret = 7;
    else
    {
        if (FAILED(IAsyncOperation_WebAccountProvider_GetResults(op, &provider)) || !provider) ret = 8;
        else
        {
            INT32 order;
            UINT32 error_code;
            UINT32 package_length = 0;
            LONG package_status = GetCurrentPackagePath(&package_length, NULL);
            HRESULT expected_error = package_status == ERROR_INSUFFICIENT_BUFFER ? E_NOTIMPL : HRESULT_FROM_WIN32(package_status);
            if (argc > 2 && !strcmp(argv[2], "missing-client")) expected_error = E_ACCESSDENIED;
            if (argc > 3 && !strcmp(argv[3], "allow-policy")) expected_error = E_NOTIMPL;
            if (FAILED(IWebAccountProvider_get_Id(provider, &id))) ret = 9;
            else { if (FAILED(WindowsCompareStringOrdinal(id, xbox, &order)) || order) ret = 10; WindowsDeleteString(id); }
            if (FAILED(RoGetActivationFactory(request_class, &IID_IWebTokenRequestFactory, (void **)&request_factory))) ret = 11;
            else
            {
                if (FAILED(IWebTokenRequestFactory_CreateWithProvider(request_factory, provider, &request))) ret = 12;
                else
                {
                    IMap_HSTRING_HSTRING *properties;
                    HSTRING method_key = hs(L"HttpMethod"), method = hs(L"GET"), url_key = hs(L"Url"), url = hs(L"https://example.invalid");
                    boolean replaced;
                    if (FAILED(IWebTokenRequest_get_Properties(request, &properties))) return 23;
                    if (FAILED(IMap_HSTRING_HSTRING_Insert(properties, method_key, method, &replaced)) ||
                        FAILED(IMap_HSTRING_HSTRING_Insert(properties, url_key, url, &replaced))) return 24;
                    IMap_HSTRING_HSTRING_Release(properties);
                    WindowsDeleteString(method_key); WindowsDeleteString(method); WindowsDeleteString(url_key); WindowsDeleteString(url);
                    if (interactive)
                    {
                        SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", "1");
                        SetEnvironmentVariableA("NEXUS_FIXTURE_INTENT", "1");
                        SetEnvironmentVariableA("NEXUS_FIXTURE_OUTCOME", "5");
                        hr = IWebAuthenticationCoreManagerStatics_RequestTokenAsync(manager, request, &token_op);
                    }
                    else hr = IWebAuthenticationCoreManagerStatics_GetTokenSilentlyAsync(manager, request, &token_op);
                    if (FAILED(hr)) ret = 13;
                    else
                    {
                        IAsyncInfo *token_info;
                        AsyncStatus async_status = Started;
                        unsigned int attempts;
                        if (FAILED(IAsyncOperation_WebTokenRequestResult_QueryInterface(token_op, &IID_IAsyncInfo, (void **)&token_info))) return 20;
                        for (attempts = 0; attempts < 500 && async_status == Started; ++attempts)
                        { if (FAILED(IAsyncInfo_get_Status(token_info, &async_status))) return 21; Sleep(10); }
                        IAsyncInfo_Release(token_info);
                        if (async_status != Completed) return 22;
                        if (FAILED(IAsyncOperation_WebTokenRequestResult_GetResults(token_op, &token_result))) ret = 14;
                        else
                        {
                            UINT32 response_count;
                            if (FAILED(IWebTokenRequestResult_get_ResponseStatus(token_result, &token_status)) ||
                                token_status != (interactive ? WebTokenRequestStatus_UserInteractionRequired : WebTokenRequestStatus_ProviderError)) ret = 15;
                            if (FAILED(IWebTokenRequestResult_get_ResponseData(token_result, &responses))) ret = 18;
                            else { if (FAILED(IVectorView_WebTokenResponse_get_Size(responses, &response_count)) || response_count) ret = 19; IVectorView_WebTokenResponse_Release(responses); }
                            if (FAILED(IWebTokenRequestResult_get_ResponseError(token_result, &provider_error))) ret = 16;
                            else if (interactive) { if (provider_error) ret = 17; }
                            else if (!provider_error) ret = 17;
                            else { if (FAILED(IWebProviderError_get_ErrorCode(provider_error, &error_code)) || error_code != (UINT32)expected_error) ret = 17; IWebProviderError_Release(provider_error); }
                            IWebTokenRequestResult_Release(token_result);
                        }
                        IAsyncOperation_WebTokenRequestResult_Release(token_op);
                    }
                    IWebTokenRequest_Release(request);
                }
                IWebTokenRequestFactory_Release(request_factory);
            }
            IWebAccountProvider_Release(provider);
        }
        IAsyncOperation_WebAccountProvider_Release(op);
    }
    IWebAuthenticationCoreManagerStatics_Release(manager);
    WindowsDeleteString(cls); WindowsDeleteString(unknown); WindowsDeleteString(xbox); WindowsDeleteString(request_class);
    RoUninitialize();
    return ret;
}
