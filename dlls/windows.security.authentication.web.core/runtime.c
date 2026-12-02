/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <wchar.h>
#include "private.h"

HRESULT web_auth_open_runtime(struct web_auth_runtime *runtime)
{
    static const WCHAR dll_name[] = L"\\xgameruntime.dll";
    typedef int32_t (NEXUS_AUTH_CALL *get_api_fn)(uint32_t, NexusAuthApiV1 *);
    get_api_fn get_api, get_user_only_api;
    WCHAR path[MAX_PATH], loaded_path[MAX_PATH];
    UINT length;
    HRESULT hr;

    if (!runtime) return E_POINTER;
    memset(runtime, 0, sizeof(*runtime));
    length = GetSystemDirectoryW(path, ARRAY_SIZE(path));
    if (!length) { DWORD error = GetLastError(); return HRESULT_FROM_WIN32(error ? error : ERROR_PATH_NOT_FOUND); }
    if (length >= ARRAY_SIZE(path) || ARRAY_SIZE(path) - length < ARRAY_SIZE(dll_name))
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    wcscpy(path + length, dll_name);
    runtime->module = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    if (!runtime->module) { DWORD error = GetLastError(); return HRESULT_FROM_WIN32(error ? error : ERROR_MOD_NOT_FOUND); }
    length = GetModuleFileNameW(runtime->module, loaded_path, ARRAY_SIZE(loaded_path));
    if (!length || length >= ARRAY_SIZE(loaded_path) || lstrcmpiW(path, loaded_path))
    { hr = HRESULT_FROM_WIN32(ERROR_INVALID_DLL); goto failed; }
    get_api = (get_api_fn)GetProcAddress(runtime->module, "NexusAuthGetApi");
    runtime->resolve_account = (void *)GetProcAddress(runtime->module, "NexusAuthResolveAccount");
    runtime->validate_account = (void *)GetProcAddress(runtime->module, "NexusAuthValidateAccount");
    runtime->resolve_client = (void *)GetProcAddress(runtime->module, "NexusAuthResolveClient");
    if (!get_api || !runtime->resolve_account) { hr = E_NOINTERFACE; goto failed; }
    runtime->api.size = sizeof(runtime->api);
    hr = get_api(NEXUS_AUTH_VERSION, &runtime->api);
    if (FAILED(hr)) goto failed;
    if (runtime->api.size != sizeof(runtime->api) || runtime->api.version != NEXUS_AUTH_VERSION ||
        !runtime->api.open || !runtime->api.request || !runtime->api.cancel || !runtime->api.invalidate ||
        !runtime->api.close || !runtime->api.free_result)
    { hr = E_NOINTERFACE; goto failed; }
    get_user_only_api = (get_api_fn)GetProcAddress(runtime->module, "NexusAuthGetUserOnlyApi");
    runtime->resolve_user_only = (void *)GetProcAddress(runtime->module, "NexusAuthResolveUserOnlyAccount");
    runtime->validate_user_only = (void *)GetProcAddress(runtime->module, "NexusAuthValidateUserOnlyAccount");
    runtime->result_claims = (void *)GetProcAddress(runtime->module, "NexusAuthGetResultClaims");
    if (get_user_only_api && runtime->resolve_user_only && runtime->validate_user_only && runtime->result_claims)
    {
        runtime->user_only_api.size = sizeof(runtime->user_only_api);
        hr = get_user_only_api(NEXUS_AUTH_VERSION, &runtime->user_only_api);
        if (FAILED(hr)) goto failed;
        if (runtime->user_only_api.size != sizeof(runtime->user_only_api) ||
            runtime->user_only_api.version != NEXUS_AUTH_VERSION || !runtime->user_only_api.open ||
            !runtime->user_only_api.request || !runtime->user_only_api.cancel || !runtime->user_only_api.invalidate ||
            !runtime->user_only_api.close || !runtime->user_only_api.free_result)
        { hr = E_NOINTERFACE; goto failed; }
    }
    else runtime->resolve_user_only = NULL;
    return S_OK;
failed:
    FreeLibrary(runtime->module);
    memset(runtime, 0, sizeof(*runtime));
    return hr;
}

void web_auth_close_runtime(struct web_auth_runtime *runtime)
{
    if (!runtime) return;
    if (runtime->module) FreeLibrary(runtime->module);
    memset(runtime, 0, sizeof(*runtime));
}

/* Resolve package clients before selecting the account-only compatibility API.
 * The backend owns the authorized package/title/client tuple. */
HRESULT web_auth_select_context(struct web_auth_runtime *runtime,
        struct web_auth_package_context *package, UINT64 correlation)
{
    static const char provider[] = "https://xsts.auth.xboxlive.com";
    HRESULT hr = S_OK;
    if (!*package->client_id)
    {
        NexusAuthContextV1 context = {sizeof(context), NEXUS_AUTH_VERSION, provider, "", package->package_family,
            "", 0, package->title_id, 0};
        NexusAuthClientV1 client = {sizeof(client), NEXUS_AUTH_VERSION, {0}};
        hr = runtime->resolve_client ? runtime->resolve_client(&context, correlation, &client) : E_NOTIMPL;
        if (SUCCEEDED(hr))
        {
            SIZE_T i, length = strnlen(client.client_id, sizeof(client.client_id));
            if (client.size != sizeof(client) || client.version != NEXUS_AUTH_VERSION ||
                !length || length == sizeof(client.client_id)) hr = E_UNEXPECTED;
            for (i = 0; SUCCEEDED(hr) && i < length; ++i)
            {
                unsigned char c = client.client_id[i];
                if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '.' || c == '_' || c == '-' || c == '{' || c == '}')) hr = E_UNEXPECTED;
            }
            if (SUCCEEDED(hr)) memcpy(package->client_id, client.client_id, length + 1);
        }
        if (SUCCEEDED(hr))
        {
            runtime->package_scoped = !strncmp(package->client_id, "S-1-15-2-", 9);
            if (runtime->package_scoped && !runtime->validate_account) hr = E_NOTIMPL;
        }
        else if ((hr == E_ACCESSDENIED || hr == E_NOTIMPL) && runtime->resolve_user_only)
        {
            runtime->api = runtime->user_only_api;
            runtime->resolve_account = runtime->resolve_user_only;
            runtime->user_only = TRUE;
            hr = S_OK;
        }
    }

    runtime->package_scoped = !strncmp(package->client_id, "S-1-15-2-", 9);
    if (runtime->package_scoped && (!runtime->validate_account || !runtime->result_claims)) return E_NOTIMPL;
    return hr;
}
HRESULT web_auth_validate_binding(struct web_auth_runtime *runtime,
        const NexusAuthContextV1 *context, UINT64 correlation)
{
    if (runtime->user_only)
        return runtime->validate_user_only ? runtime->validate_user_only(context, correlation) : E_NOTIMPL;
    return runtime->validate_account ? runtime->validate_account(context, correlation) : E_NOTIMPL;
}
