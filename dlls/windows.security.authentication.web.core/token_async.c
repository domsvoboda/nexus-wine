/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include <limits.h>
#include "private.h"

struct token_operation
{
    IAsyncOperation_WebTokenRequestResult operation;
    IAsyncInfo info;
    LONG ref;
    UINT32 id;
    SRWLOCK lock;
    AsyncStatus status;
    BOOL closed, handler_assigned, notified, derive_context;
    HRESULT error;
    IWebTokenRequestResult *result;
    IAsyncOperationCompletedHandler_WebTokenRequestResult *handler;
    struct web_auth_snapshot snapshot;
    struct web_auth_package_context context;
    NexusAuthSession *active_session;
    void (NEXUS_AUTH_CALL *cancel_session)(NexusAuthSession *);
};
static LONG next_id;
/* Each issuance advances the broker's ticket revision for its lease.
 * Serialize the selected-account route through publication by the runtime;
 * overlapping renewals would invalidate each other's in-flight credentials.
 * This lock also owns the bounded session cache below. Cancellation still
 * completes immediately and is checked again after a queued wait. */
static SRWLOCK selected_account_ticket_lock = SRWLOCK_INIT;

/* Keep one selected-account session, including its signing key and authenticated
 * claim cache. DllCanUnloadNow returns S_FALSE; this state lives with the WAM
 * module, and its runtime reference pins the API until replacement. Never share
 * it between API modes or different account/package/title/client contexts. */
static struct
{
    NexusAuthSession *session;
    struct web_auth_runtime runtime;
    struct web_auth_package_context context;
    NexusAuthBindingV1 binding;
} cached_session;

static void discard_cached_session(void)
{
    if (cached_session.session) cached_session.runtime.api.close(cached_session.session);
    web_auth_close_runtime(&cached_session.runtime);
    memset(&cached_session, 0, sizeof(cached_session));
}

static BOOL cached_context_matches(struct web_auth_runtime *runtime,
        const struct web_auth_package_context *context)
{
    FILETIME ft;
    ULARGE_INTEGER now;
    GetSystemTimeAsFileTime(&ft);
    now.LowPart = ft.dwLowDateTime; now.HighPart = ft.dwHighDateTime;
    return cached_session.session && cached_session.runtime.api.request == runtime->api.request &&
        cached_session.binding.expires_filetime > now.QuadPart &&
        cached_session.context.title_id == context->title_id &&
        !strcmp(cached_session.context.package_family, context->package_family) &&
        !strcmp(cached_session.context.client_id, context->client_id);
}


static BOOL cached_session_matches(struct web_auth_runtime *runtime,
        const struct web_auth_package_context *context, const NexusAuthBindingV1 *binding)
{
    return cached_context_matches(runtime, context) &&
        cached_session.binding.account_generation == binding->account_generation &&
        !memcmp(cached_session.binding.account_handle, binding->account_handle, sizeof(binding->account_handle));
}


static struct token_operation *from_operation(IAsyncOperation_WebTokenRequestResult *iface)
{ return CONTAINING_RECORD(iface, struct token_operation, operation); }
static struct token_operation *from_info(IAsyncInfo *iface)
{ return CONTAINING_RECORD(iface, struct token_operation, info); }
static HRESULT WINAPI operation_query(IAsyncOperation_WebTokenRequestResult *iface, REFIID iid, void **out)
{
    struct token_operation *op = from_operation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_WebTokenRequestResult)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &op->info;
    else return E_NOINTERFACE;
    IAsyncOperation_WebTokenRequestResult_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI operation_addref(IAsyncOperation_WebTokenRequestResult *iface)
{ return InterlockedIncrement(&from_operation(iface)->ref); }
static ULONG WINAPI operation_release(IAsyncOperation_WebTokenRequestResult *iface)
{
    struct token_operation *op = from_operation(iface);
    ULONG ref = InterlockedDecrement(&op->ref);
    if (!ref)
    {
        if (op->result) IWebTokenRequestResult_Release(op->result);
        if (op->handler) IAsyncOperationCompletedHandler_WebTokenRequestResult_Release(op->handler);
        web_auth_snapshot_clear(&op->snapshot);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_iids(IAsyncOperation_WebTokenRequestResult *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(2 * sizeof(*result)))) return E_OUTOFMEMORY;
    result[0] = IID_IAsyncOperation_WebTokenRequestResult; result[1] = IID_IAsyncInfo;
    *count = 2; *iids = result;
    return S_OK;
}
static HRESULT WINAPI operation_name(IAsyncOperation_WebTokenRequestResult *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI operation_trust(IAsyncOperation_WebTokenRequestResult *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
/* Called under the lock; the returned handler has a temporary reference. */
static IAsyncOperationCompletedHandler_WebTokenRequestResult *claim_handler(struct token_operation *op, AsyncStatus *status)
{
    IAsyncOperationCompletedHandler_WebTokenRequestResult *handler = NULL;
    if (!op->closed && !op->notified && op->status != Started && op->handler)
    {
        op->notified = TRUE;
        handler = op->handler;
        IAsyncOperationCompletedHandler_WebTokenRequestResult_AddRef(handler);
        IAsyncOperation_WebTokenRequestResult_AddRef(&op->operation);
        *status = op->status;
    }
    return handler;
}
static void invoke_handler(struct token_operation *op, IAsyncOperationCompletedHandler_WebTokenRequestResult *handler, AsyncStatus status)
{
    if (!handler) return;
    IAsyncOperationCompletedHandler_WebTokenRequestResult_Invoke(handler, &op->operation, status);
    IAsyncOperationCompletedHandler_WebTokenRequestResult_Release(handler);
    IAsyncOperation_WebTokenRequestResult_Release(&op->operation);
}
static HRESULT WINAPI operation_put_completed(IAsyncOperation_WebTokenRequestResult *iface,
        IAsyncOperationCompletedHandler_WebTokenRequestResult *handler)
{
    struct token_operation *op = from_operation(iface);
    IAsyncOperationCompletedHandler_WebTokenRequestResult *notify = NULL;
    AsyncStatus status = Started;
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->handler_assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->handler_assigned = TRUE;
        op->handler = handler;
        if (handler) IAsyncOperationCompletedHandler_WebTokenRequestResult_AddRef(handler);
        notify = claim_handler(op, &status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    invoke_handler(op, notify, status);
    return hr;
}
static HRESULT WINAPI operation_get_completed(IAsyncOperation_WebTokenRequestResult *iface,
        IAsyncOperationCompletedHandler_WebTokenRequestResult **out)
{
    struct token_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->handler)) IAsyncOperationCompletedHandler_WebTokenRequestResult_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI operation_results(IAsyncOperation_WebTokenRequestResult *iface, IWebTokenRequestResult **out)
{
    struct token_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed || op->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->status == Canceled) hr = E_ABORT;
    else if (op->status == Error) hr = op->error;
    else if ((*out = op->result)) IWebTokenRequestResult_AddRef(*out);
    else hr = E_UNEXPECTED;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static const IAsyncOperation_WebTokenRequestResultVtbl operation_vtbl = {operation_query, operation_addref,
    operation_release, operation_iids, operation_name, operation_trust, operation_put_completed,
    operation_get_completed, operation_results};
static HRESULT WINAPI info_query(IAsyncInfo *iface, REFIID iid, void **out) { return operation_query(&from_info(iface)->operation, iid, out); }
static ULONG WINAPI info_addref(IAsyncInfo *iface) { return operation_addref(&from_info(iface)->operation); }
static ULONG WINAPI info_release(IAsyncInfo *iface) { return operation_release(&from_info(iface)->operation); }
static HRESULT WINAPI info_iids(IAsyncInfo *iface, ULONG *count, IID **iids) { return operation_iids(&from_info(iface)->operation, count, iids); }
static HRESULT WINAPI info_name(IAsyncInfo *iface, HSTRING *out) { return operation_name(&from_info(iface)->operation, out); }
static HRESULT WINAPI info_trust(IAsyncInfo *iface, TrustLevel *out) { return operation_trust(&from_info(iface)->operation, out); }
static HRESULT WINAPI info_id(IAsyncInfo *iface, UINT32 *out)
{
    struct token_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->id;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *out)
{
    struct token_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->status;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *out)
{
    struct token_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->error;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface)
{
    struct token_operation *op = from_info(iface);
    IAsyncOperationCompletedHandler_WebTokenRequestResult *handler = NULL;
    AsyncStatus status = Started;
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->status == Started)
    {
        op->status = Canceled; op->error = E_ABORT;
        if (op->active_session && op->cancel_session) op->cancel_session(op->active_session);
        handler = claim_handler(op, &status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    invoke_handler(op, handler, status);
    return hr;
}
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct token_operation *op = from_info(iface); HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->status == Started) hr = E_ILLEGAL_STATE_CHANGE; else op->closed = TRUE;
    ReleaseSRWLockExclusive(&op->lock);
    return hr;
}
static const IAsyncInfoVtbl info_vtbl = {info_query, info_addref, info_release, info_iids, info_name,
    info_trust, info_id, info_status, info_error, info_cancel, info_close};

static BOOL operation_canceled(struct token_operation *op)
{
    BOOL canceled;
    AcquireSRWLockShared(&op->lock);
    canceled = op->status != Started;
    ReleaseSRWLockShared(&op->lock);
    return canceled;
}

static HRESULT utf8_string(HSTRING value, BOOL present, SIZE_T limit, char **out)
{
    const WCHAR *text;
    UINT32 length;
    int count;
    BOOL embedded;
    *out = NULL;
    if (!present) return S_OK;
    if (FAILED(WindowsStringHasEmbeddedNull(value, &embedded)) || embedded) return E_INVALIDARG;
    text = WindowsGetStringRawBuffer(value, &length);
    if (length > INT_MAX || length > limit) return E_INVALIDARG;
    if (!length)
    {
        if (!(*out = malloc(1))) return E_OUTOFMEMORY;
        **out = 0;
        return S_OK;
    }
    count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, NULL, 0, NULL, NULL);
    if (!count || (SIZE_T)count > limit) return E_INVALIDARG;
    if (!(*out = malloc((SIZE_T)count + 1))) return E_OUTOFMEMORY;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, *out, count, NULL, NULL) != count)
    { free(*out); *out = NULL; return E_INVALIDARG; }
    (*out)[count] = 0;
    return S_OK;
}

static void free_sensitive(char *text)
{
    if (text) { SecureZeroMemory(text, strlen(text)); free(text); }
}

static HRESULT runtime_request(struct token_operation *op, struct web_auth_runtime *runtime,
        NexusAuthResultV1 **result, BOOL *account_changed, NexusAuthBindingV1 *selected_binding)
{
    static const char provider[] = "https://xsts.auth.xboxlive.com";
    NexusAuthContextV1 context = {sizeof(context), NEXUS_AUTH_VERSION, provider, "", op->context.package_family,
        op->context.client_id, 0, op->context.title_id, 0};
    NexusAuthBindingV1 binding = {sizeof(binding), NEXUS_AUTH_VERSION, 0, 0, {0}, {0}};
    NexusAuthRequestV1 request = {0};
    NexusAuthSession *session = NULL;
    char *scope = NULL, *client = NULL, *target = NULL, *policy = NULL, *method = NULL, *url = NULL, *headers = NULL;
    HRESULT hr;
    SIZE_T i;
    unsigned int attempt;
    BOOL reused = FALSE, cached_binding = FALSE;
    BOOL cacheable = runtime->user_only || runtime->package_scoped;
    int32_t (NEXUS_AUTH_CALL *validate)(const NexusAuthContextV1 *, uint64_t) =
        runtime->user_only ? runtime->validate_user_only : runtime->validate_account;
    *result = NULL;
    *account_changed = FALSE;
    if (operation_canceled(op)) return E_ABORT;
    if (FAILED(hr = utf8_string(op->snapshot.scope, !WindowsIsStringEmpty(op->snapshot.scope), 4096, &scope)) ||
        FAILED(hr = utf8_string(op->snapshot.client_id, !WindowsIsStringEmpty(op->snapshot.client_id), 256, &client)) ||
        FAILED(hr = utf8_string(op->snapshot.target, op->snapshot.present & WEB_AUTH_HAS_TARGET, 4096, &target)) ||
        FAILED(hr = utf8_string(op->snapshot.policy, op->snapshot.present & WEB_AUTH_HAS_POLICY, 4096, &policy)) ||
        FAILED(hr = utf8_string(op->snapshot.method, op->snapshot.present & WEB_AUTH_HAS_METHOD, 64, &method)) ||
        FAILED(hr = utf8_string(op->snapshot.url, op->snapshot.present & WEB_AUTH_HAS_URL, 65536, &url)) ||
        FAILED(hr = utf8_string(op->snapshot.headers, op->snapshot.present & WEB_AUTH_HAS_HEADERS, 65536, &headers))) goto done;
    if (!method || !*method || !url || !*url || op->snapshot.body_size > UINT32_MAX) { hr = E_INVALIDARG; goto done; }
    if (cacheable && op->snapshot.account_generation)
    {
        binding.account_generation = op->snapshot.account_generation;
        binding.expires_filetime = op->snapshot.account_expires;
        memcpy(binding.account_handle, op->snapshot.account_handle, sizeof(binding.account_handle));
        hr = S_OK;
    }
    else
    {
        /* Anonymous requests have no caller-owned account binding. Reuse a
         * matching lease only after the broker validates its actual selected
         * account; resolving anew can mint a different opaque lease and miss
         * the session cache even when the selected user is unchanged. */
        if (cacheable && cached_context_matches(runtime, &op->context))
        {
            NexusAuthContextV1 previous = context;
            previous.account_handle = cached_session.binding.account_handle;
            previous.account_generation = cached_session.binding.account_generation;
            if (SUCCEEDED(validate(&previous, op->id)))
            { binding = cached_session.binding; cached_binding = TRUE; }
            else discard_cached_session();
        }
        hr = cached_binding ? S_OK : runtime->resolve_account(&context, op->id, &binding);
    }
    if (FAILED(hr) || operation_canceled(op)) { if (SUCCEEDED(hr)) hr = E_ABORT; goto done; }
    if (binding.size != sizeof(binding) || binding.version != NEXUS_AUTH_VERSION || !binding.account_generation ||
        !binding.expires_filetime ||
        strnlen(binding.account_handle, sizeof(binding.account_handle)) != 64)
    { hr = E_UNEXPECTED; goto done; }
    for (i = 0; i < 64; ++i)
        if (!((binding.account_handle[i] >= '0' && binding.account_handle[i] <= '9') ||
              (binding.account_handle[i] >= 'a' && binding.account_handle[i] <= 'f')))
        { hr = E_UNEXPECTED; goto done; }
    if (op->snapshot.account_generation &&
        (op->snapshot.account_generation != binding.account_generation ||
         memcmp(op->snapshot.account_handle, binding.account_handle, sizeof(binding.account_handle))))
    { *account_changed = TRUE; hr = S_OK; goto done; }
    *selected_binding = binding;
    context.account_handle = binding.account_handle;
    context.account_generation = binding.account_generation;
    if (cacheable)
    {
        if (!cached_session_matches(runtime, &op->context, &binding)) discard_cached_session();
        /* Validate the actual selected account on every operation, even when a
         * caller supplies a previously projected account object. */
        if (FAILED(hr = validate(&context, op->id)))
        { discard_cached_session(); goto done; }
        session = cached_session.session;
        reused = !!session;
    }
    request.size = sizeof(request); request.version = NEXUS_AUTH_VERSION;
    request.correlation_id = op->id; request.account_generation = binding.account_generation;
    request.intent = op->snapshot.intent; request.force_refresh = op->snapshot.force_refresh;
    request.scope = scope; request.client_id = client; request.target = target; request.policy = policy;
    request.method = method; request.url = url; request.headers = headers;
    request.body = op->snapshot.body; request.body_size = (UINT32)op->snapshot.body_size;
    for (attempt = 0; attempt < 2; ++attempt)
    {
        if (operation_canceled(op)) { hr = E_ABORT; break; }
        if (!session && FAILED(hr = runtime->api.open(&context, &session))) break;
        if (!session) { hr = E_UNEXPECTED; break; }
        AcquireSRWLockExclusive(&op->lock);
        if (op->status == Started)
        {
            op->active_session = session;
            op->cancel_session = runtime->api.cancel;
        }
        else hr = E_ABORT;
        ReleaseSRWLockExclusive(&op->lock);
        if (FAILED(hr)) break;
        hr = runtime->api.request(session, &request, result);
        AcquireSRWLockExclusive(&op->lock);
        op->active_session = NULL; op->cancel_session = NULL;
        ReleaseSRWLockExclusive(&op->lock);
        if (SUCCEEDED(hr) && (!*result || (*result)->size != sizeof(**result) || (*result)->version != NEXUS_AUTH_VERSION ||
            (*result)->correlation_id != op->id || (*result)->account_generation != binding.account_generation)) hr = E_UNEXPECTED;
        /* Another consumer (e.g. GameSave) may renew this lease's tickets. A
         * cached revision is then unusable, but the account itself may still
         * be current. Revalidate that binding before one fresh-session retry.
         * Never publish the old result or retry a newly opened session. */
        if (!reused || FAILED(hr) || operation_canceled(op) ||
            ((*result)->outcome != NexusAuthAccountChanged && (*result)->outcome != NexusAuthExpired) ||
            FAILED(validate(&context, op->id))) break;
        runtime->api.free_result(*result); *result = NULL;
        discard_cached_session(); session = NULL; reused = FALSE;
    }
done:
    if (session && cacheable)
    {
        if (SUCCEEDED(hr) && *result && (*result)->outcome == NexusAuthSuccess && !operation_canceled(op))
        {
            if (!cached_session.session)
            {
                HMODULE module = NULL;
                if (!runtime->module || GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                        (const WCHAR *)runtime->api.request, &module))
                {
                    cached_session.session = session;
                    cached_session.runtime = *runtime;
                    cached_session.runtime.module = module;
                    cached_session.context = op->context;
                    cached_session.binding = binding;
                }
            }
            if (cached_session.session == session) session = NULL;
        }
        else if (cached_session.session == session)
        { discard_cached_session(); session = NULL; }
    }
    if (session) runtime->api.close(session);
    free_sensitive(scope); free_sensitive(client); free_sensitive(target); free_sensitive(policy);
    free_sensitive(method); free_sensitive(url); free_sensitive(headers);
    return hr;
}

static DWORD WINAPI token_worker(void *argument)
{
    struct token_operation *op = argument;
    IAsyncOperationCompletedHandler_WebTokenRequestResult *handler = NULL;
    IWebTokenRequestResult *result = NULL;
    NexusAuthResultV1 *runtime_result = NULL;
    NexusAuthBindingV1 binding = {0};
    struct web_auth_runtime runtime = {0};
    WebTokenRequestStatus result_status = WebTokenRequestStatus_ProviderError;
    AsyncStatus status = Started;
    BOOL account_changed = FALSE;
    HRESULT hr = S_OK, detail = E_NOTIMPL;
    HRESULT apartment = E_FAIL;

    if (operation_canceled(op)) goto done;
    apartment = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE) { hr = apartment; goto done; }
    if (op->derive_context)
    {
        hr = web_auth_package_context(op->snapshot.client_id, &op->context);
        if (FAILED(hr))
        {
            if (hr == E_INVALIDARG || hr == HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE) ||
                hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
            { detail = hr; hr = S_OK; goto publish_result; }
            goto done;
        }
        if (operation_canceled(op)) goto done;
    }
    hr = web_auth_snapshot_validate_package(&op->snapshot, op->context.package_family);
    if (FAILED(hr)) goto publish;
    hr = web_auth_open_runtime(&runtime);
    if (FAILED(hr)) goto publish;
    hr = web_auth_select_context(&runtime, &op->context, op->id);
    if (SUCCEEDED(hr))
    {
        if (runtime.user_only || runtime.package_scoped) AcquireSRWLockExclusive(&selected_account_ticket_lock);
        hr = runtime_request(op, &runtime, &runtime_result, &account_changed, &binding);
        if (runtime.user_only || runtime.package_scoped) ReleaseSRWLockExclusive(&selected_account_ticket_lock);
    }
    if (SUCCEEDED(hr) && account_changed) result_status = WebTokenRequestStatus_AccountSwitch;
    else if (SUCCEEDED(hr))
    {
        detail = runtime_result->detail;
        switch (runtime_result->outcome)
        {
        case NexusAuthSuccess:
            if (runtime.user_only || runtime.package_scoped)
            {
                NexusAuthResultClaimsV1 claims = {sizeof(claims), 1, NULL};
                hr = runtime.result_claims ? runtime.result_claims(1, runtime_result, &claims) : E_NOTIMPL;
                if (SUCCEEDED(hr) && (claims.size != sizeof(claims) || claims.version != 1)) hr = E_UNEXPECTED;
                if (SUCCEEDED(hr)) hr = web_auth_project_result(runtime_result, &binding, claims.privileges, &result);
            }
            else detail = E_NOTIMPL;
            break;
        case NexusAuthInteractionRequired: result_status = WebTokenRequestStatus_UserInteractionRequired; break;
        case NexusAuthCancelled: result_status = WebTokenRequestStatus_UserCancel; break;
        case NexusAuthAccountChanged: result_status = WebTokenRequestStatus_AccountSwitch; break;
        case NexusAuthUnsupported: case NexusAuthBackendRequired: case NexusAuthClaimsUnavailable:
            if (SUCCEEDED(detail)) detail = E_NOTIMPL;
            break;
        case NexusAuthExpired: case NexusAuthProviderError: break;
        default: hr = E_UNEXPECTED; break;
        }
    }
publish:
    if (hr == E_NOTIMPL || hr == E_ACCESSDENIED || hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND) ||
        hr == HRESULT_FROM_WIN32(ERROR_NOT_READY)) { detail = hr; hr = S_OK; }
    else if (hr == (HRESULT)0x80040401) { result_status = WebTokenRequestStatus_UserInteractionRequired; hr = S_OK; }
publish_result:
    if (SUCCEEDED(hr) && !result) hr = web_auth_create_provider_result(result_status, detail, &result);
done:
    AcquireSRWLockExclusive(&op->lock);
    if (op->status == Started)
    {
        op->error = hr;
        op->status = FAILED(hr) ? Error : Completed;
        if (result && runtime_result && runtime_result->outcome == NexusAuthSuccess && (runtime.user_only || runtime.package_scoped))
            web_auth_remember_account(result, &op->context, runtime_result->expires_filetime);
        op->result = result;
        result = NULL;
        handler = claim_handler(op, &status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    if (result) IWebTokenRequestResult_Release(result);
    if (runtime_result) runtime.api.free_result(runtime_result);
    web_auth_close_runtime(&runtime);
    invoke_handler(op, handler, status);
    if (SUCCEEDED(apartment)) RoUninitialize();
    IAsyncOperation_WebTokenRequestResult_Release(&op->operation);
    return 0;
}

static HRESULT token_start(struct web_auth_snapshot *snapshot, const struct web_auth_package_context *context,
        IAsyncOperation_WebTokenRequestResult **out)
{
    struct token_operation *op;
    DWORD error;
    if (!snapshot || !out) return E_POINTER;
    *out = NULL;
    if (!(op = calloc(1, sizeof(*op)))) return E_OUTOFMEMORY;
    op->operation.lpVtbl = &operation_vtbl;
    op->info.lpVtbl = &info_vtbl;
    op->ref = 1;
    op->id = InterlockedIncrement(&next_id);
    op->status = Started;
    if (context) op->context = *context;
    else op->derive_context = TRUE;
    op->snapshot = *snapshot;
    SecureZeroMemory(snapshot, sizeof(*snapshot));
    InitializeSRWLock(&op->lock);
    IAsyncOperation_WebTokenRequestResult_AddRef(&op->operation);
    if (!QueueUserWorkItem(token_worker, op, WT_EXECUTEDEFAULT))
    {
        error = GetLastError();
        IAsyncOperation_WebTokenRequestResult_Release(&op->operation);
        IAsyncOperation_WebTokenRequestResult_Release(&op->operation);
        return HRESULT_FROM_WIN32(error ? error : ERROR_NOT_ENOUGH_MEMORY);
    }
    *out = &op->operation;
    return S_OK;
}

HRESULT web_auth_token_start(struct web_auth_snapshot *snapshot, const struct web_auth_package_context *context,
        IAsyncOperation_WebTokenRequestResult **out)
{
    if (!context) return E_POINTER;
    return token_start(snapshot, context, out);
}

HRESULT web_auth_token_start_package(struct web_auth_snapshot *snapshot, IAsyncOperation_WebTokenRequestResult **out)
{
    return token_start(snapshot, NULL, out);
}

HRESULT web_auth_token_error_completed(IWebTokenRequestResult *result, IAsyncOperation_WebTokenRequestResult **out)
{
    struct token_operation *op;
    if (!result || !out) return E_POINTER;
    *out = NULL;
    if (!(op = calloc(1, sizeof(*op)))) return E_OUTOFMEMORY;
    op->operation.lpVtbl = &operation_vtbl;
    op->info.lpVtbl = &info_vtbl;
    op->ref = 1;
    op->id = InterlockedIncrement(&next_id);
    op->status = Completed;
    op->result = result;
    IWebTokenRequestResult_AddRef(result);
    InitializeSRWLock(&op->lock);
    *out = &op->operation;
    return S_OK;
}
