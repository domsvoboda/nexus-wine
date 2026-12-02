/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "../nexus_auth_session.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static int32_t NEXUS_AUTH_CALL mock_open(const NexusAuthContextV1 *c, NexusAuthSession **s)
{
    char flag[8];
    if (!c || !s) return E_POINTER;
    *s = NULL;
    if (!GetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", flag, sizeof(flag))) return E_NOTIMPL;
    if (!c->account_generation || !c->account_handle || strlen(c->account_handle) != 64) return E_INVALIDARG;
    *s = (NexusAuthSession *)1;
    return S_OK;
}
static int32_t NEXUS_AUTH_CALL mock_request(NexusAuthSession *s, const NexusAuthRequestV1 *r, NexusAuthResultV1 **out)
{
    static const unsigned char body[] = {0, 0xff, 0x80, 0};
    char flag[8];
    NexusAuthResultV1 *result;
    HANDLE event;
    if (!s || !r || !out) return E_POINTER;
    *out = NULL;
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_EXPECT", flag, sizeof(flag)) &&
        (!r->target || strcmp(r->target, "xboxlive.signin") || !r->policy || strcmp(r->policy, "DELEGATION") ||
         !r->method || strcmp(r->method, "POST") || !r->url || strcmp(r->url, "https://example.invalid/path") ||
         !r->headers || strcmp(r->headers, "X-Test: value\r\n") || r->body_size != sizeof(body) ||
         !r->body || memcmp(r->body, body, sizeof(body)) || !r->force_refresh)) return E_INVALIDARG;
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_INTENT", flag, sizeof(flag)) && r->intent != atoi(flag)) return E_INVALIDARG;
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_DELAY_REQUEST", flag, sizeof(flag)))
    {
        if ((event = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\NexusWineFixtureRequestEntered")))
        { SetEvent(event); CloseHandle(event); }
        Sleep(500);
    }
    if (!(result = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*result)))) return E_OUTOFMEMORY;
    result->size = sizeof(*result); result->version = 1; result->outcome = NexusAuthUnsupported;
    result->detail = E_NOTIMPL; result->correlation_id = r->correlation_id; result->account_generation = r->account_generation;
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_SUCCESS", flag, sizeof(flag)))
    {
        result->outcome = NexusAuthSuccess;
        result->token = "synthetic-not-a-legacy-token";
    }
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_OUTCOME", flag, sizeof(flag)))
        result->outcome = atoi(flag);
    *out = result; return S_OK;
}
static void NEXUS_AUTH_CALL mock_cancel(NexusAuthSession *s)
{
    HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\NexusWineFixtureRuntimeCanceled");
    if (event) { SetEvent(event); CloseHandle(event); }
}
static void NEXUS_AUTH_CALL mock_session(NexusAuthSession *s) { }
static void NEXUS_AUTH_CALL mock_result(NexusAuthResultV1 *r) { if (r) HeapFree(GetProcessHeap(), 0, r); }
__declspec(dllexport) int32_t NEXUS_AUTH_CALL NexusAuthGetApi(uint32_t version, NexusAuthApiV1 *api)
{
    if (version != 1 || !api || api->size != sizeof(*api)) return E_INVALIDARG;
    *api = (NexusAuthApiV1){sizeof(*api), 1, mock_open, mock_request, mock_cancel, mock_session, mock_session, mock_result};
#ifdef TEST_BAD_API
    api->request = NULL;
#endif
    return S_OK;
}
__declspec(dllexport) int32_t NEXUS_AUTH_CALL NexusAuthResolveAccount(const NexusAuthContextV1 *c, uint64_t id, NexusAuthBindingV1 *out)
{
    char flag[8];
    if (!c || !out || out->size != sizeof(*out) || out->version != 1) return E_INVALIDARG;
    if (!GetEnvironmentVariableA("NEXUS_FIXTURE_SESSION", flag, sizeof(flag))) return E_NOTIMPL;
    memset(out->account_handle, 'b', 64); out->account_handle[64] = 0;
    out->account_generation = 7; out->expires_filetime = 1;
    return S_OK;
}
__declspec(dllexport) int32_t NEXUS_AUTH_CALL NexusAuthResolveClient(const NexusAuthContextV1 *c, uint64_t id, NexusAuthClientV1 *out)
{
    char value[8];
    HANDLE entered;
    if (!c || !out || out->size != sizeof(*out) || out->version != 1) return E_INVALIDARG;
    if (GetEnvironmentVariableA("NEXUS_FIXTURE_DELAY", value, sizeof(value)))
    {
        if ((entered = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\NexusWineFixtureResolverEntered")))
        { SetEvent(entered); CloseHandle(entered); }
        Sleep(500);
    }
    if (!GetEnvironmentVariableA("NEXUS_FIXTURE_POLICY", value, sizeof(value))) return E_ACCESSDENIED;
    strcpy(out->client_id, "fixture-client");
    return S_OK;
}
