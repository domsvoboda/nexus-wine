/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

static HRESULT utf8(const char *value, SIZE_T limit, HSTRING *out)
{
    WCHAR *wide;
    SIZE_T length;
    int count;
    HRESULT hr;
    *out = NULL;
    if (!value || !(length = strnlen(value, limit)) || length == limit) return E_UNEXPECTED;
    if (!(count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, length, NULL, 0))) return E_UNEXPECTED;
    if (!(wide = malloc(count * sizeof(*wide)))) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, length, wide, count);
    hr = WindowsCreateString(wide, count, out);
    SecureZeroMemory(wide, count * sizeof(*wide)); free(wide);
    return hr;
}
static HRESULT property(IMap_HSTRING_HSTRING *map, const WCHAR *name, const char *value, SIZE_T limit)
{
    HSTRING key = NULL, text = NULL;
    boolean replaced;
    HRESULT hr;
    hr = WindowsCreateString(name, wcslen(name), &key);
    if (SUCCEEDED(hr)) hr = utf8(value, limit, &text);
    if (SUCCEEDED(hr)) hr = IMap_HSTRING_HSTRING_Insert(map, key, text, &replaced);
    WindowsDeleteString(text); WindowsDeleteString(key);
    return hr;
}

HRESULT web_auth_project_result(const NexusAuthResultV1 *source, const NexusAuthBindingV1 *binding,
        const char *privileges, IWebTokenRequestResult **out)
{
    const UINT32 required = NEXUS_AUTH_PROFILE_XSTS |
        NEXUS_AUTH_PROFILE_MSA_BINDING | NEXUS_AUTH_PROFILE_ACCEPTED_DEPLOYMENT | NEXUS_AUTH_PROFILE_PROVIDER_ID;
    IWebAccountProvider *provider = NULL;
    IWebAccount *account = NULL;
    IWebTokenResponse *response = NULL;
    IMap_HSTRING_HSTRING *properties = NULL;
    HSTRING id = NULL, token = NULL, signature_key = NULL;
    boolean replaced;
    FILETIME now;
    ULARGE_INTEGER time;
    SIZE_T i;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    GetSystemTimeAsFileTime(&now); time.LowPart = now.dwLowDateTime; time.HighPart = now.dwHighDateTime;
    if (!source || !binding || source->size != sizeof(*source) || source->version != NEXUS_AUTH_VERSION ||
        binding->size != sizeof(*binding) || binding->version != NEXUS_AUTH_VERSION || source->outcome != NexusAuthSuccess ||
        (source->profile_provenance & required) != required ||
        (!!(source->profile_provenance & NEXUS_AUTH_PROFILE_USER_ONLY) ==
         !!(source->profile_provenance & NEXUS_AUTH_PROFILE_SISU)) ||
        source->account_generation != binding->account_generation || !binding->account_generation ||
        source->expires_filetime <= time.QuadPart || binding->expires_filetime <= time.QuadPart ||
        strnlen(binding->account_handle, sizeof(binding->account_handle)) != 64 ||
        strnlen(source->account_id, sizeof(source->account_id)) != 78 ||
        strncmp(source->account_id, "nexus-xsts-v1:", 14) ||
        !source->token || strncmp(source->token, "XBL3.0 x=", 9) ||
        !source->signature || ((source->profile_provenance & NEXUS_AUTH_PROFILE_UNSIGNED_ENDPOINT) ?
            *source->signature != 0 : strnlen(source->signature, 105) != 104) ||
        strnlen(source->environment, sizeof(source->environment)) != 4 || memcmp(source->environment, "prod", 4) ||
        strnlen(source->sandbox, sizeof(source->sandbox)) != 6 || memcmp(source->sandbox, "RETAIL", 6)) return E_NOTIMPL;
    for (i = 14; i < 78; ++i)
        if (!((source->account_id[i] >= '0' && source->account_id[i] <= '9') ||
              (source->account_id[i] >= 'a' && source->account_id[i] <= 'f'))) return E_UNEXPECTED;
    hr = utf8(source->account_id, sizeof(source->account_id), &id);
    if (SUCCEEDED(hr)) hr = utf8(source->token, 65536, &token);
    if (SUCCEEDED(hr)) hr = web_auth_create_provider(&provider);
    if (SUCCEEDED(hr)) hr = web_auth_create_account(provider, id, binding->account_handle, binding->account_generation, &account);
    if (SUCCEEDED(hr)) web_auth_account_set_expiry(account, min(source->expires_filetime, binding->expires_filetime));
    if (SUCCEEDED(hr)) hr = web_auth_create_string_map(&properties);
    if (SUCCEEDED(hr)) hr = property(properties, L"XboxUserId", source->xbox_user_id, sizeof(source->xbox_user_id));
    if (SUCCEEDED(hr)) hr = property(properties, L"Gamertag", source->gamertag, sizeof(source->gamertag));
    if (SUCCEEDED(hr)) hr = property(properties, L"AgeGroup", source->age_group, sizeof(source->age_group));
    if (SUCCEEDED(hr)) hr = property(properties, L"Environment", source->environment, sizeof(source->environment));
    if (SUCCEEDED(hr)) hr = property(properties, L"Sandbox", source->sandbox, sizeof(source->sandbox));
    if (SUCCEEDED(hr) && (source->profile_provenance & NEXUS_AUTH_PROFILE_UNSIGNED_ENDPOINT))
    {
        hr = WindowsCreateString(L"Signature", 9, &signature_key);
        if (SUCCEEDED(hr)) hr = IMap_HSTRING_HSTRING_Insert(properties, signature_key, NULL, &replaced);
    }
    else if (SUCCEEDED(hr)) hr = property(properties, L"Signature", source->signature, 105);
    if (SUCCEEDED(hr) && privileges) hr = property(properties, L"Privileges", privileges, 16385);
    if (SUCCEEDED(hr)) hr = web_auth_create_response(token, account, properties, &response);
    if (SUCCEEDED(hr)) hr = web_auth_create_success_result(response, out);
    if (response) IWebTokenResponse_Release(response);
    if (properties) IMap_HSTRING_HSTRING_Release(properties);
    if (account) IWebAccount_Release(account);
    if (provider) IWebAccountProvider_Release(provider);
    WindowsDeleteString(signature_key); WindowsDeleteString(token); WindowsDeleteString(id);
    return hr;
}
