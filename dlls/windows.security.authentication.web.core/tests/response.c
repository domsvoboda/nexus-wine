/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG provider_refs = 1;
static ULONG WINAPI provider_addref(IWebAccountProvider *iface) { return InterlockedIncrement(&provider_refs); }
static ULONG WINAPI provider_release(IWebAccountProvider *iface) { return InterlockedDecrement(&provider_refs); }
static const IWebAccountProviderVtbl provider_vtbl = {.AddRef = provider_addref, .Release = provider_release};
static IWebAccountProvider provider = {&provider_vtbl};
BOOL web_auth_is_provider(IWebAccountProvider *value) { return value == &provider; }
HRESULT web_auth_create_provider(IWebAccountProvider **out)
{ if (!out) return E_POINTER; *out = &provider; IWebAccountProvider_AddRef(*out); return S_OK; }
static HSTRING hs(const WCHAR *text) { HSTRING result = NULL; WindowsCreateString(text, lstrlenW(text), &result); return result; }
static int projection(void)
{
    NexusAuthResultV1 source = {sizeof(source),1}; NexusAuthBindingV1 binding = {sizeof(binding),1};
    IWebTokenRequestResult *result = NULL;
    FILETIME ft; ULARGE_INTEGER now;
    GetSystemTimeAsFileTime(&ft); now.LowPart = ft.dwLowDateTime; now.HighPart = ft.dwHighDateTime;
    source.outcome = NexusAuthSuccess; source.account_generation = binding.account_generation = 7;
    source.expires_filetime = binding.expires_filetime = now.QuadPart + 36000000000ull;
    memset(binding.account_handle, 'b', 64);
    strcpy(source.account_id, "nexus-xsts-v1:"); memset(source.account_id + 14, 'a', 64);
    strcpy(source.xbox_user_id, "12345"); strcpy(source.gamertag, "Synthetic"); strcpy(source.age_group, "Adult");
    strcpy(source.environment, "prod"); strcpy(source.sandbox, "RETAIL");
    source.token = "XBL3.0 x=synthetic;synthetic";
    source.signature = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    source.profile_provenance = NEXUS_AUTH_PROFILE_USER_ONLY | NEXUS_AUTH_PROFILE_XSTS | NEXUS_AUTH_PROFILE_MSA_BINDING |
        NEXUS_AUTH_PROFILE_ACCEPTED_DEPLOYMENT | NEXUS_AUTH_PROFILE_PROVIDER_ID;
    if (FAILED(web_auth_project_result(&source, &binding, NULL, &result)) || !result) return 20;
    IWebTokenRequestResult_Release(result); result = NULL;
    source.signature = "";
    if (web_auth_project_result(&source, &binding, NULL, &result) != E_NOTIMPL || result) return 28;
    source.profile_provenance |= NEXUS_AUTH_PROFILE_UNSIGNED_ENDPOINT;
    if (FAILED(web_auth_project_result(&source, &binding, NULL, &result)) || !result) return 29;
    {
        IVectorView_WebTokenResponse *view; IWebTokenResponse *response; IMap_HSTRING_HSTRING *map;
        HSTRING key = hs(L"Signature"), value = NULL;
        if (FAILED(IWebTokenRequestResult_get_ResponseData(result, &view)) ||
            FAILED(IVectorView_WebTokenResponse_GetAt(view, 0, &response)) ||
            FAILED(IWebTokenResponse_get_Properties(response, &map)) ||
            FAILED(IMap_HSTRING_HSTRING_Lookup(map, key, &value)) || !WindowsIsStringEmpty(value)) return 30;
        WindowsDeleteString(key); WindowsDeleteString(value); IMap_HSTRING_HSTRING_Release(map);
        IWebTokenResponse_Release(response); IVectorView_WebTokenResponse_Release(view);
    }
    IWebTokenRequestResult_Release(result); result = NULL;
    source.profile_provenance &= ~NEXUS_AUTH_PROFILE_UNSIGNED_ENDPOINT;
    source.signature = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    /* A genuine optional privilege claim is copied into the WinRT response. */
    if (FAILED(web_auth_project_result(&source, &binding, "185 190", &result)) || !result) return 25;
    {
        IVectorView_WebTokenResponse *view; IWebTokenResponse *response; IMap_HSTRING_HSTRING *map;
        HSTRING key = hs(L"Privileges"), value = NULL;
        if (FAILED(IWebTokenRequestResult_get_ResponseData(result, &view)) ||
            FAILED(IVectorView_WebTokenResponse_GetAt(view, 0, &response)) ||
            FAILED(IWebTokenResponse_get_Properties(response, &map)) ||
            FAILED(IMap_HSTRING_HSTRING_Lookup(map, key, &value)) ||
            wcscmp(WindowsGetStringRawBuffer(value, NULL), L"185 190")) return 26;
        WindowsDeleteString(key); WindowsDeleteString(value); IMap_HSTRING_HSTRING_Release(map);
        IWebTokenResponse_Release(response); IVectorView_WebTokenResponse_Release(view);
    }
    IWebTokenRequestResult_Release(result); result = NULL;
    memset(source.environment, 'x', sizeof(source.environment));
    if (SUCCEEDED(web_auth_project_result(&source, &binding, NULL, &result)) || result) return 27;
    memset(source.environment, 0, sizeof(source.environment)); strcpy(source.environment, "prod");
    source.profile_provenance &= ~NEXUS_AUTH_PROFILE_PROVIDER_ID;
    if (web_auth_project_result(&source, &binding, NULL, &result) != E_NOTIMPL || result) return 21;
    source.profile_provenance |= NEXUS_AUTH_PROFILE_PROVIDER_ID;
    ++binding.account_generation;
    if (web_auth_project_result(&source, &binding, NULL, &result) != E_NOTIMPL || result) return 22;
    --binding.account_generation; source.expires_filetime = now.QuadPart - 1;
    if (web_auth_project_result(&source, &binding, NULL, &result) != E_NOTIMPL || result) return 23;
    return 0;
}
int main(void)
{
    IWebTokenResponse *response, *item;
    IWebTokenRequestResult *result;
    IWebAccount *actual_account, *account;
    IMap_HSTRING_HSTRING *properties, *actual_properties;
    IVectorView_WebTokenResponse *view;
    IIterable_WebTokenResponse *iterable;
    IIterator_WebTokenResponse *iterator;
    HSTRING token = hs(L"synthetic-token"), key = hs(L"Signature"), value = hs(L"synthetic-signature"), actual;
    WebTokenRequestStatus status;
    IWebProviderError *error;
    UINT32 size;
    INT32 order;
    boolean present, replaced;
    char handle[65];
    HSTRING id = hs(L"synthetic-account-id");
    memset(handle, 'b', 64); handle[64] = 0;
    if (FAILED(web_auth_create_account(&provider, id, handle, 7, &account))) return 19;
    if (FAILED(web_auth_create_string_map(&properties))) return 1;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(properties, key, value, &replaced))) return 2;
    if (FAILED(web_auth_create_response(token, account, properties, &response))) return 3;
    if (FAILED(web_auth_create_success_result(response, &result))) return 4;
    IWebTokenResponse_Release(response);
    if (FAILED(IWebTokenRequestResult_get_ResponseStatus(result, &status)) || status != WebTokenRequestStatus_Success) return 5;
    if (FAILED(IWebTokenRequestResult_get_ResponseError(result, &error)) || error) return 6;
    if (FAILED(IWebTokenRequestResult_get_ResponseData(result, &view))) return 7;
    IWebTokenRequestResult_Release(result);
    if (FAILED(IVectorView_WebTokenResponse_get_Size(view, &size)) || size != 1) return 8;
    if (FAILED(IVectorView_WebTokenResponse_GetAt(view, 0, &item))) return 9;
    if (FAILED(IWebTokenResponse_get_Token(item, &actual)) || FAILED(WindowsCompareStringOrdinal(token, actual, &order)) || order) return 10;
    WindowsDeleteString(actual);
    if (FAILED(IWebTokenResponse_get_WebAccount(item, &actual_account)) || actual_account != account) return 11;
    IWebAccount_Release(actual_account);
    if (FAILED(IWebTokenResponse_get_Properties(item, &actual_properties)) ||
        FAILED(IMap_HSTRING_HSTRING_Lookup(actual_properties, key, &actual)) ||
        FAILED(WindowsCompareStringOrdinal(value, actual, &order)) || order) return 12;
    WindowsDeleteString(actual);
    if (FAILED(IMap_HSTRING_HSTRING_Remove(actual_properties, key)) ||
        FAILED(IMap_HSTRING_HSTRING_HasKey(properties, key, &present)) || present) return 13;
    IMap_HSTRING_HSTRING_Release(actual_properties);
    IWebTokenResponse_Release(item);
    if (IVectorView_WebTokenResponse_GetAt(view, 1, &item) != E_BOUNDS) return 14;
    if (FAILED(IVectorView_WebTokenResponse_QueryInterface(view, &IID_IIterable_WebTokenResponse, (void **)&iterable)) ||
        FAILED(IIterable_WebTokenResponse_First(iterable, &iterator))) return 15;
    IIterable_WebTokenResponse_Release(iterable); IVectorView_WebTokenResponse_Release(view);
    if (FAILED(IIterator_WebTokenResponse_get_HasCurrent(iterator, &present)) || !present ||
        FAILED(IIterator_WebTokenResponse_get_Current(iterator, &item))) return 16;
    IWebTokenResponse_Release(item);
    if (FAILED(IIterator_WebTokenResponse_MoveNext(iterator, &present)) || present ||
        IIterator_WebTokenResponse_get_Current(iterator, &item) != E_BOUNDS) return 17;
    IIterator_WebTokenResponse_Release(iterator); IMap_HSTRING_HSTRING_Release(properties);
    IWebAccount_Release(account);
    WindowsDeleteString(token); WindowsDeleteString(key); WindowsDeleteString(value); WindowsDeleteString(id);
    if (projection()) return 24;
    return provider_refs == 1 ? 0 : 18;
}
