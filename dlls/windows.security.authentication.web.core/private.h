/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef WINE_WEB_AUTH_PRIVATE_H
#define WINE_WEB_AUTH_PRIVATE_H
#include <stdarg.h>
#include <string.h>
#include "nexus_auth_session.h"
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "appmodel.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"
#define WIDL_using_Windows_Security_Authentication_Web_Core
#include "windows.security.authentication.web.core.h"

struct web_auth_package_context
{
    char package_family[257], client_id[257];
    UINT32 title_id;
};
HRESULT web_auth_package_context(HSTRING request_client, struct web_auth_package_context *out);
HRESULT web_auth_parse_context(HSTRING package, HSTRING request_client, const char *bytes, UINT32 size,
        struct web_auth_package_context *out);

struct web_auth_snapshot
{
    HSTRING scope, client_id, target, policy, method, url, headers, package_family;
    WebTokenRequestPromptType prompt;
    BYTE *body;
    SIZE_T body_size;
    BOOL force_refresh, switch_account;
    UINT32 present;
    NexusAuthIntent intent;
    char account_handle[65];
    UINT64 account_generation, account_expires;
};
#define WEB_AUTH_HAS_TARGET  0x01
#define WEB_AUTH_HAS_POLICY  0x02
#define WEB_AUTH_HAS_METHOD  0x04
#define WEB_AUTH_HAS_URL     0x08
#define WEB_AUTH_HAS_HEADERS 0x10
#define WEB_AUTH_HAS_BODY    0x20
HRESULT web_auth_snapshot_request(IWebTokenRequest *request, struct web_auth_snapshot *snapshot);
void web_auth_snapshot_clear(struct web_auth_snapshot *snapshot);
HRESULT web_auth_snapshot_validate_package(const struct web_auth_snapshot *, const char *family);

/* Versioned authentication contract with the pinned XGameRuntime. */
struct web_auth_runtime
{
    HMODULE module;
    NexusAuthApiV1 api, user_only_api;
    BOOL user_only, package_scoped;
    int32_t (NEXUS_AUTH_CALL *result_claims)(uint32_t, const NexusAuthResultV1 *, NexusAuthResultClaimsV1 *);
    int32_t (NEXUS_AUTH_CALL *validate_account)(const NexusAuthContextV1 *, uint64_t);
    int32_t (NEXUS_AUTH_CALL *validate_user_only)(const NexusAuthContextV1 *, uint64_t);
    int32_t (NEXUS_AUTH_CALL *resolve_user_only)(const NexusAuthContextV1 *, uint64_t, NexusAuthBindingV1 *);
    int32_t (NEXUS_AUTH_CALL *resolve_client)(const NexusAuthContextV1 *, uint64_t, NexusAuthClientV1 *);
    int32_t (NEXUS_AUTH_CALL *resolve_account)(const NexusAuthContextV1 *, uint64_t, NexusAuthBindingV1 *);
};
HRESULT web_auth_open_runtime(struct web_auth_runtime *runtime);
void web_auth_close_runtime(struct web_auth_runtime *runtime);
HRESULT web_auth_select_context(struct web_auth_runtime *, struct web_auth_package_context *, UINT64);
HRESULT web_auth_validate_binding(struct web_auth_runtime *, const NexusAuthContextV1 *, UINT64);
IVectorView_WebTokenResponse *web_auth_empty_responses(void);
HRESULT web_auth_single_response(IWebTokenResponse *response, IVectorView_WebTokenResponse **out);
HRESULT web_auth_project_result(const NexusAuthResultV1 *, const NexusAuthBindingV1 *, const char *, IWebTokenRequestResult **);
HRESULT web_auth_create_response(HSTRING token, IWebAccount *account, IMap_HSTRING_HSTRING *properties,
        IWebTokenResponse **out);
HRESULT web_auth_create_success_result(IWebTokenResponse *response, IWebTokenRequestResult **out);
HRESULT web_auth_create_error_result(HRESULT code, IWebTokenRequestResult **out);
HRESULT web_auth_create_provider_result(WebTokenRequestStatus status, HRESULT code, IWebTokenRequestResult **out);
HRESULT web_auth_token_start(struct web_auth_snapshot *snapshot, const struct web_auth_package_context *context,
        IAsyncOperation_WebTokenRequestResult **out);
HRESULT web_auth_token_start_package(struct web_auth_snapshot *snapshot, IAsyncOperation_WebTokenRequestResult **out);
HRESULT web_auth_token_error_completed(IWebTokenRequestResult *result, IAsyncOperation_WebTokenRequestResult **out);
IActivationFactory *web_auth_manager_factory(void);
HRESULT web_auth_provider_completed(IWebAccountProvider *provider, IAsyncOperation_WebAccountProvider **out);
HRESULT web_auth_create_provider(IWebAccountProvider **out);
BOOL web_auth_is_provider(IWebAccountProvider *provider);
/* The caller must supply an authenticated provider-scoped ID and broker binding.
 * Raw MSA pseudonyms or XUIDs are not WebAccount.Id. The optional account-only
 * API supplies a distinct provider-owned opaque ID with explicit provenance. */
HRESULT web_auth_create_account(IWebAccountProvider *provider, HSTRING id, const char *handle,
        UINT64 generation, IWebAccount **out);
void web_auth_account_set_expiry(IWebAccount *, UINT64);
UINT64 web_auth_account_expiry(IWebAccount *);
void web_auth_remember_account(IWebTokenRequestResult *, const struct web_auth_package_context *, UINT64);
HRESULT web_auth_find_account(IWebAccountProvider *, HSTRING, IAsyncOperation_WebAccount **);
HRESULT web_auth_account_binding(IWebAccount *account, char handle[65], UINT64 *generation);
HRESULT web_auth_create_request(IWebAccountProvider *provider, HSTRING scope, HSTRING client_id,
        WebTokenRequestPromptType prompt, IWebTokenRequest **out);
HRESULT web_auth_create_string_map(IMap_HSTRING_HSTRING **out);
#endif

HRESULT WINAPI web_auth_check_cached_privilege(UINT32,HSTRING,HSTRING,BOOL *);
