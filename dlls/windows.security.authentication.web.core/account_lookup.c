/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include <limits.h>
#include "private.h"

struct account_operation
{
    IAsyncOperation_WebAccount operation;
    IAsyncInfo info;
    LONG ref;
    UINT32 id;
    SRWLOCK lock;
    AsyncStatus status;
    BOOL closed, handler_assigned, notified;
    HRESULT error;
    IWebAccount *result;
    IAsyncOperationCompletedHandler_WebAccount *handler;
    HSTRING requested_id;
};
static LONG next_id;
static struct account_operation *from_operation(IAsyncOperation_WebAccount *iface)
{ return CONTAINING_RECORD(iface, struct account_operation, operation); }
static struct account_operation *from_info(IAsyncInfo *iface)
{ return CONTAINING_RECORD(iface, struct account_operation, info); }
static HRESULT WINAPI operation_query(IAsyncOperation_WebAccount *iface, REFIID iid, void **out)
{
    struct account_operation *op = from_operation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_WebAccount)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IAsyncInfo)) *out = &op->info;
    else return E_NOINTERFACE;
    IAsyncOperation_WebAccount_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI operation_addref(IAsyncOperation_WebAccount *iface)
{ return InterlockedIncrement(&from_operation(iface)->ref); }
static ULONG WINAPI operation_release(IAsyncOperation_WebAccount *iface)
{
    struct account_operation *op = from_operation(iface);
    ULONG ref = InterlockedDecrement(&op->ref);
    if (!ref)
    {
        if (op->result) IWebAccount_Release(op->result);
        if (op->handler) IAsyncOperationCompletedHandler_WebAccount_Release(op->handler);
        WindowsDeleteString(op->requested_id);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_iids(IAsyncOperation_WebAccount *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(2 * sizeof(*result)))) return E_OUTOFMEMORY;
    result[0] = IID_IAsyncOperation_WebAccount; result[1] = IID_IAsyncInfo;
    *count = 2; *iids = result;
    return S_OK;
}
static HRESULT WINAPI operation_name(IAsyncOperation_WebAccount *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI operation_trust(IAsyncOperation_WebAccount *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
/* Called under the lock; the returned handler has a temporary reference. */
static IAsyncOperationCompletedHandler_WebAccount *claim_handler(struct account_operation *op, AsyncStatus *status)
{
    IAsyncOperationCompletedHandler_WebAccount *handler = NULL;
    if (!op->closed && !op->notified && op->status != Started && op->handler)
    {
        op->notified = TRUE;
        handler = op->handler;
        IAsyncOperationCompletedHandler_WebAccount_AddRef(handler);
        IAsyncOperation_WebAccount_AddRef(&op->operation);
        *status = op->status;
    }
    return handler;
}
static void invoke_handler(struct account_operation *op, IAsyncOperationCompletedHandler_WebAccount *handler, AsyncStatus status)
{
    if (!handler) return;
    IAsyncOperationCompletedHandler_WebAccount_Invoke(handler, &op->operation, status);
    IAsyncOperationCompletedHandler_WebAccount_Release(handler);
    IAsyncOperation_WebAccount_Release(&op->operation);
}
static HRESULT WINAPI operation_put_completed(IAsyncOperation_WebAccount *iface,
        IAsyncOperationCompletedHandler_WebAccount *handler)
{
    struct account_operation *op = from_operation(iface);
    IAsyncOperationCompletedHandler_WebAccount *notify = NULL;
    AsyncStatus status = Started;
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->handler_assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->handler_assigned = TRUE;
        op->handler = handler;
        if (handler) IAsyncOperationCompletedHandler_WebAccount_AddRef(handler);
        notify = claim_handler(op, &status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    invoke_handler(op, notify, status);
    return hr;
}
static HRESULT WINAPI operation_get_completed(IAsyncOperation_WebAccount *iface,
        IAsyncOperationCompletedHandler_WebAccount **out)
{
    struct account_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*out = op->handler)) IAsyncOperationCompletedHandler_WebAccount_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static HRESULT WINAPI operation_results(IAsyncOperation_WebAccount *iface, IWebAccount **out)
{
    struct account_operation *op = from_operation(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&op->lock);
    if (op->closed || op->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->status == Canceled) hr = E_ABORT;
    else if (op->status == Error) hr = op->error;
    else if ((*out = op->result)) IWebAccount_AddRef(*out);
    else hr = S_OK;
    ReleaseSRWLockShared(&op->lock);
    return hr;
}
static const IAsyncOperation_WebAccountVtbl operation_vtbl = {operation_query, operation_addref,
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
    struct account_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->id;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *out)
{
    struct account_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->status;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *out)
{
    struct account_operation *op = from_info(iface); HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&op->lock); if (op->closed) hr = E_ILLEGAL_METHOD_CALL; else *out = op->error;
    ReleaseSRWLockShared(&op->lock); return hr;
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface)
{
    struct account_operation *op = from_info(iface);
    IAsyncOperationCompletedHandler_WebAccount *handler = NULL;
    AsyncStatus status = Started;
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (op->status == Started)
    {
        op->status = Canceled; op->error = E_ABORT;
        handler = claim_handler(op, &status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    invoke_handler(op, handler, status);
    return hr;
}
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct account_operation *op = from_info(iface); HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if (op->status == Started) hr = E_ILLEGAL_STATE_CHANGE; else op->closed = TRUE;
    ReleaseSRWLockExclusive(&op->lock);
    return hr;
}
static const IAsyncInfoVtbl info_vtbl = {info_query, info_addref, info_release, info_iids, info_name,
    info_trust, info_id, info_status, info_error, info_cancel, info_close};

static BOOL operation_canceled(struct account_operation *op)
{
    BOOL canceled;
    AcquireSRWLockShared(&op->lock);
    canceled = op->status != Started;
    ReleaseSRWLockShared(&op->lock);
    return canceled;
}

/* Process-local authenticated accounts only. Discovery cannot create an account.
 * The cache contains no tickets, authorization headers, signatures or proof keys. */
struct cached_account
{
    struct web_auth_package_context context;
    IWebAccount *account;
    HSTRING id, privileges;
    UINT64 expires, revision;
};
static SRWLOCK cache_lock = SRWLOCK_INIT;
static struct cached_account accounts[32];
static unsigned next_account;
static UINT64 account_revision;
static UINT64 current_time(void)
{
    FILETIME ft; ULARGE_INTEGER time;
    GetSystemTimeAsFileTime(&ft); time.LowPart = ft.dwLowDateTime; time.HighPart = ft.dwHighDateTime;
    return time.QuadPart;
}
static BOOL same_context(const struct web_auth_package_context *a, const struct web_auth_package_context *b)
{ return a->title_id == b->title_id && !strcmp(a->package_family,b->package_family) && !strcmp(a->client_id,b->client_id); }
void web_auth_remember_account(IWebTokenRequestResult *result, const struct web_auth_package_context *context, UINT64 expires)
{
    IVectorView_WebTokenResponse *view = NULL;
    IWebTokenResponse *response = NULL;
    IWebAccount *account = NULL;
    IWebAccount2 *versioned = NULL;
    struct cached_account previous;
    HSTRING id = NULL, privileges = NULL, privilege_key = NULL;
    IMap_HSTRING_HSTRING *properties = NULL;
    unsigned slot;
    INT32 order;
    if ((*context->client_id && strncmp(context->client_id, "S-1-15-2-", 9)) || expires <= current_time()) return;
    if (FAILED(IWebTokenRequestResult_get_ResponseData(result,&view))) goto done;
    if (FAILED(IVectorView_WebTokenResponse_GetAt(view,0,&response))) goto done;
    if (FAILED(IWebTokenResponse_get_WebAccount(response,&account))) goto done;
    if (FAILED(IWebAccount_QueryInterface(account,&IID_IWebAccount2,(void **)&versioned))) goto done;
    if (FAILED(IWebAccount2_get_Id(versioned,&id))) goto done;
    if (SUCCEEDED(IWebTokenResponse_get_Properties(response,&properties)) &&
        SUCCEEDED(WindowsCreateString(L"Privileges",10,&privilege_key)))
    {
        if (FAILED(IMap_HSTRING_HSTRING_Lookup(properties,privilege_key,&privileges)) || WindowsGetStringLen(privileges)>16384)
        { WindowsDeleteString(privileges);privileges=NULL; }
    }
    AcquireSRWLockExclusive(&cache_lock);
    /* A stable provider ID can acquire a new lease after the same user signs
     * in again. Replace its old binding instead of retaining an earlier match. */
    for (slot = 0; slot < ARRAY_SIZE(accounts); ++slot)
        if (accounts[slot].account && same_context(context, &accounts[slot].context) &&
            SUCCEEDED(WindowsCompareStringOrdinal(id, accounts[slot].id, &order)) && !order) break;
    if (slot == ARRAY_SIZE(accounts)) slot = next_account++ % ARRAY_SIZE(accounts);
    previous = accounts[slot];
    accounts[slot].context = *context; accounts[slot].expires = min(expires, web_auth_account_expiry(account));
    accounts[slot].account = account; account = NULL;
    accounts[slot].id = id; id = NULL;
    accounts[slot].privileges = privileges; privileges = NULL;
    accounts[slot].revision = ++account_revision;
    ReleaseSRWLockExclusive(&cache_lock);
    if (previous.account) IWebAccount_Release(previous.account);
    WindowsDeleteString(previous.id);
    WindowsDeleteString(previous.privileges);
done:
    WindowsDeleteString(id);WindowsDeleteString(privileges);WindowsDeleteString(privilege_key);
    if (properties) IMap_HSTRING_HSTRING_Release(properties);
    if (versioned) IWebAccount2_Release(versioned);
    if (account) IWebAccount_Release(account);
    if (response) IWebTokenResponse_Release(response);
    if (view) IVectorView_WebTokenResponse_Release(view);
}
static HRESULT find_cached_account(struct account_operation *op, IWebAccount **out)
{
    struct web_auth_package_context package;
    struct web_auth_runtime runtime = {0};
    IWebAccount *account = NULL;
    NexusAuthContextV1 context = {sizeof(context),1,"https://xsts.auth.xboxlive.com","",NULL,"",0,0,0};
    char handle[65]; UINT64 generation;
    unsigned i;
    INT32 order;
    HRESULT hr;
    *out = NULL;
    if (FAILED(hr = web_auth_package_context(NULL,&package))) return hr;
    if (FAILED(hr = web_auth_open_runtime(&runtime))) return hr;
    if (FAILED(hr = web_auth_select_context(&runtime, &package, op->id)))
    { web_auth_close_runtime(&runtime); return hr; }
    AcquireSRWLockShared(&cache_lock);
    for (i = 0; i < ARRAY_SIZE(accounts); ++i)
        if (accounts[i].account && accounts[i].expires > current_time() && same_context(&package,&accounts[i].context) &&
            SUCCEEDED(WindowsCompareStringOrdinal(op->requested_id,accounts[i].id,&order)) && !order)
        { account = accounts[i].account; IWebAccount_AddRef(account); break; }
    ReleaseSRWLockShared(&cache_lock);
    if (!account) { web_auth_close_runtime(&runtime); return S_OK; }
    hr = web_auth_account_binding(account,handle,&generation);
    if (SUCCEEDED(hr) && !operation_canceled(op))
    {
        context.package_family = package.package_family; context.title_id = package.title_id;
        context.client_id = package.client_id;
        context.account_handle = handle; context.account_generation = generation;
        hr = web_auth_validate_binding(&runtime,&context,op->id);
    }
    else if (SUCCEEDED(hr)) hr = E_ABORT;
    web_auth_close_runtime(&runtime);
    SecureZeroMemory(handle,sizeof(handle));
    if (hr == E_ACCESSDENIED || hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND) || hr == (HRESULT)0x80040403)
        hr = S_FALSE;
    if (hr == S_OK && web_auth_account_expiry(account) > current_time()) { *out = account; account = NULL; }
    if (account) IWebAccount_Release(account);
    return FAILED(hr) ? hr : S_OK;
}
static DWORD WINAPI account_worker(void *argument)
{
    struct account_operation *op = argument;
    IAsyncOperationCompletedHandler_WebAccount *handler = NULL;
    IWebAccount *account = NULL;
    AsyncStatus status = Started;
    HRESULT apartment = RoInitialize(RO_INIT_MULTITHREADED);
    HRESULT hr = FAILED(apartment) && apartment != RPC_E_CHANGED_MODE ? apartment : find_cached_account(op,&account);
    AcquireSRWLockExclusive(&op->lock);
    if (op->status == Started)
    {
        op->error = hr; op->status = FAILED(hr) ? Error : Completed;
        op->result = account; account = NULL;
        handler = claim_handler(op,&status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    if (account) IWebAccount_Release(account);
    invoke_handler(op,handler,status);
    if (SUCCEEDED(apartment)) RoUninitialize();
    IAsyncOperation_WebAccount_Release(&op->operation);
    return 0;
}
HRESULT web_auth_find_account(IWebAccountProvider *provider, HSTRING id, IAsyncOperation_WebAccount **out)
{
    struct account_operation *op;
    HRESULT hr;
    DWORD error;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!web_auth_is_provider(provider) || WindowsIsStringEmpty(id)) return E_INVALIDARG;
    if (!(op = calloc(1,sizeof(*op)))) return E_OUTOFMEMORY;
    op->operation.lpVtbl = &operation_vtbl; op->info.lpVtbl = &info_vtbl;
    op->ref = 1; op->id = InterlockedIncrement(&next_id); op->status = Started;
    InitializeSRWLock(&op->lock);
    if (FAILED(hr = WindowsDuplicateString(id,&op->requested_id))) { free(op); return hr; }
    IAsyncOperation_WebAccount_AddRef(&op->operation);
    if (!QueueUserWorkItem(account_worker,op,WT_EXECUTEDEFAULT))
    {
        error = GetLastError();
        IAsyncOperation_WebAccount_Release(&op->operation); IAsyncOperation_WebAccount_Release(&op->operation);
        return HRESULT_FROM_WIN32(error ? error : ERROR_NOT_ENOUGH_MEMORY);
    }
    *out = &op->operation;
    return S_OK;
}

static BOOL privilege_string_equals(HSTRING value,const WCHAR *text)
{
    UINT32 length; const WCHAR *raw=WindowsGetStringRawBuffer(value,&length);
    return length==wcslen(text) && !memcmp(raw,text,length*sizeof(*raw));
}
HRESULT WINAPI web_auth_check_cached_privilege(UINT32 privilege,HSTRING scope,HSTRING policy,BOOL *granted)
{
    struct web_auth_package_context package;
    struct web_auth_runtime runtime={0};
    NexusAuthContextV1 context={sizeof(context),1,"https://xsts.auth.xboxlive.com","",NULL,"",0,0,0};
    IWebAccount *account=NULL;
    HSTRING claims=NULL;
    char handle[65];
    UINT64 generation,expires=0,revision=0;
    UINT32 length,i,number;
    const WCHAR *raw;
    unsigned slot;
    BOOL found=FALSE;
    HRESULT hr;
    if (!granted) return E_POINTER;
    *granted=FALSE;
    if (!privilege || privilege>255) return E_INVALIDARG;
    if (!(((privilege_string_equals(scope,L"user.auth.xboxlive.com") ||
           privilege_string_equals(scope,L"open-user.auth.xboxlive.com")) && privilege_string_equals(policy,L"MBI_SSL")) ||
          (privilege_string_equals(scope,L"xboxlive.signin") && privilege_string_equals(policy,L"DELEGATION")))) return E_NOTIMPL;
    if (FAILED(hr=web_auth_package_context(NULL,&package))) return hr;
    if (FAILED(hr=web_auth_open_runtime(&runtime))) return hr;
    if (FAILED(hr=web_auth_select_context(&runtime,&package,GetTickCount64())))
    { web_auth_close_runtime(&runtime); return hr; }
    AcquireSRWLockShared(&cache_lock);
    for (slot=0;slot<ARRAY_SIZE(accounts);slot++)
        if (accounts[slot].account && accounts[slot].expires>current_time() &&
            same_context(&package,&accounts[slot].context) && accounts[slot].revision>revision)
        { revision=accounts[slot].revision; account=accounts[slot].account; claims=accounts[slot].privileges; expires=accounts[slot].expires; }
    if (account) IWebAccount_AddRef(account);
    if (claims) WindowsDuplicateString(claims,&claims);
    ReleaseSRWLockShared(&cache_lock);
    if (!account || !claims) { hr=HRESULT_FROM_WIN32(ERROR_NOT_READY); goto done; }
    hr=web_auth_account_binding(account,handle,&generation);
    if (SUCCEEDED(hr))
    {
        context.package_family=package.package_family;context.title_id=package.title_id;
        context.client_id=package.client_id;
        context.account_handle=handle;context.account_generation=generation;
        hr=web_auth_validate_binding(&runtime,&context,GetTickCount64());
    }
    if (FAILED(hr)) goto done;
    if (expires<=current_time()) { hr=E_ACCESSDENIED; goto done; }
    /* Parse the complete authenticated claim; a matching prefix must never
     * hide malformed trailing data or a privilege absent from the issuer. */
    raw=WindowsGetStringRawBuffer(claims,&length);
    if (length>16384) { hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA); goto done; }
    for (i=0;i<length;)
    {
        if (raw[i]==' ') { i++;continue; }
        number=0;
        do
        {
            if (raw[i]<'0' || raw[i]>'9' || number>(~(UINT32)0-(raw[i]-'0'))/10)
            { hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);goto done; }
            number=number*10+raw[i++]-'0';
        } while(i<length && raw[i]!=' ');
        if (number==privilege) found=TRUE;
    }
    *granted=found;hr=S_OK;
done:
    web_auth_close_runtime(&runtime);
    if (account) IWebAccount_Release(account);
    WindowsDeleteString(claims);
    return hr;
}
