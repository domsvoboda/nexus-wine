/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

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
