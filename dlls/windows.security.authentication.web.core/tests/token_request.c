/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include <stdlib.h>
static HSTRING hs(const WCHAR *text) { HSTRING result = NULL; WindowsCreateString(text, lstrlenW(text), &result); return result; }
int main(int argc, char **argv)
{
    static const BYTE body[] = {0, 0xff, 0x80, 0};
    struct web_auth_snapshot snapshot = {0};
    struct web_auth_package_context context = {0};
    IAsyncOperation_WebTokenRequestResult *op;
    IWebTokenRequestResult *result;
    IWebProviderError *error;
    IAsyncInfo *info;
    AsyncStatus async_status = Started;
    WebTokenRequestStatus status;
    UINT32 code;
    unsigned int attempts;
    int ret = 0, outcome = argc > 1 ? atoi(argv[1]) : 0;
    WebTokenRequestStatus expected = WebTokenRequestStatus_ProviderError;
    snapshot.target = hs(L"xboxlive.signin"); snapshot.policy = hs(L"DELEGATION");
    snapshot.method = hs(L"POST"); snapshot.url = hs(L"https://example.invalid/path");
    snapshot.headers = hs(L"X-Test: value\r\n"); snapshot.force_refresh = TRUE;
    if (argc > 2) snapshot.intent = atoi(argv[2]);
    if (argc > 3)
    {
        memset(snapshot.account_handle, 'b', 64);
        snapshot.account_handle[64] = 0;
        snapshot.account_generation = 7;
        if (!strcmp(argv[3], "different"))
        {
            snapshot.account_generation = 8;
            expected = WebTokenRequestStatus_AccountSwitch;
        }
        else if (!strcmp(argv[3], "handle"))
        {
            snapshot.account_handle[0] = 'a';
            expected = WebTokenRequestStatus_AccountSwitch;
        }
    }
    snapshot.present = WEB_AUTH_HAS_TARGET | WEB_AUTH_HAS_POLICY | WEB_AUTH_HAS_METHOD |
        WEB_AUTH_HAS_URL | WEB_AUTH_HAS_HEADERS | WEB_AUTH_HAS_BODY;
    snapshot.body = malloc(sizeof(body)); if (!snapshot.body) return 1;
    memcpy(snapshot.body, body, sizeof(body)); snapshot.body_size = sizeof(body);
    strcpy(context.package_family, "Fixture.Package_123"); strcpy(context.client_id, "fixture-client"); context.title_id = 4660;
    SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", "1");
    SetEnvironmentVariableA("NEXUS_FIXTURE_EXPECT", "1");
    SetEnvironmentVariableA("NEXUS_FIXTURE_INTENT", argc > 2 ? argv[2] : "0");
    if (outcome == 1) SetEnvironmentVariableA("NEXUS_FIXTURE_SUCCESS", "1");
    if (outcome >= 2)
    {
        SetEnvironmentVariableA("NEXUS_FIXTURE_OUTCOME", argv[1]);
        if (outcome == NexusAuthInteractionRequired) expected = WebTokenRequestStatus_UserInteractionRequired;
        else if (outcome == NexusAuthCancelled) expected = WebTokenRequestStatus_UserCancel;
        else if (outcome == NexusAuthAccountChanged) expected = WebTokenRequestStatus_AccountSwitch;
    }
    if (FAILED(web_auth_token_start(&snapshot, &context, &op))) return 2;
    if (snapshot.body || snapshot.target) return 3;
    if (FAILED(IAsyncOperation_WebTokenRequestResult_QueryInterface(op, &IID_IAsyncInfo, (void **)&info))) return 4;
    for (attempts = 0; attempts < 500 && async_status == Started; ++attempts)
    { if (FAILED(IAsyncInfo_get_Status(info, &async_status))) return 5; Sleep(10); }
    if (async_status != Completed) ret = 6;
    else if (FAILED(IAsyncOperation_WebTokenRequestResult_GetResults(op, &result))) ret = 7;
    else
    {
        if (FAILED(IWebTokenRequestResult_get_ResponseStatus(result, &status)) || status != expected) ret = 8;
        if (FAILED(IWebTokenRequestResult_get_ResponseError(result, &error))) ret = 9;
        else if (expected != WebTokenRequestStatus_ProviderError) { if (error) ret = 10; }
        else if (!error) ret = 10;
        else { if (FAILED(IWebProviderError_get_ErrorCode(error, &code)) || code != (UINT32)E_NOTIMPL) ret = 10; IWebProviderError_Release(error); }
        IWebTokenRequestResult_Release(result);
    }
    IAsyncInfo_Close(info); IAsyncInfo_Release(info); IAsyncOperation_WebTokenRequestResult_Release(op);
    SetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", NULL); SetEnvironmentVariableA("NEXUS_FIXTURE_EXPECT", NULL);
    SetEnvironmentVariableA("NEXUS_FIXTURE_SUCCESS", NULL);
    SetEnvironmentVariableA("NEXUS_FIXTURE_OUTCOME", NULL);
    SetEnvironmentVariableA("NEXUS_FIXTURE_INTENT", NULL);
    return ret;
}
