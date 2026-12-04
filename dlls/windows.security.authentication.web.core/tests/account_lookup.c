/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
static LONG refs = 1;
static ULONG WINAPI addref(IWebAccountProvider *iface) { return InterlockedIncrement(&refs); }
static ULONG WINAPI release(IWebAccountProvider *iface) { return InterlockedDecrement(&refs); }
static const IWebAccountProviderVtbl provider_vtbl = {.AddRef=addref,.Release=release};
static IWebAccountProvider provider = {&provider_vtbl};
BOOL web_auth_is_provider(IWebAccountProvider *value) { return value == &provider; }
HRESULT web_auth_create_provider(IWebAccountProvider **out) { *out=&provider; addref(&provider); return S_OK; }
static struct web_auth_package_context package = {"Fixture.Package_123","",4660};
static HRESULT validation = S_OK;
static LONG validations;
static UINT64 expected_generation = 7;
static HANDLE entered, resume;
HRESULT web_auth_package_context(HSTRING client, struct web_auth_package_context *out) { *out=package; return S_OK; }
static int32_t NEXUS_AUTH_CALL validate(const NexusAuthContextV1 *context, uint64_t correlation)
{
    ++validations;
    if (context->account_generation != expected_generation || context->title_id != 4660 || *context->client_id ||
        strcmp(context->package_family,"Fixture.Package_123")) return E_ACCESSDENIED;
    if (entered) { SetEvent(entered); WaitForSingleObject(resume,5000); }
    return validation;
}
static int32_t NEXUS_AUTH_CALL resolve(const NexusAuthContextV1 *context, uint64_t correlation,
        NexusAuthBindingV1 *binding)
{
    return E_UNEXPECTED; /* The fixture only validates cached bindings. */
}
HRESULT web_auth_open_runtime(struct web_auth_runtime *runtime)
{
    memset(runtime,0,sizeof(*runtime));
    runtime->resolve_user_only=resolve;
    runtime->validate_user_only=validate;
    return S_OK;
}
void web_auth_close_runtime(struct web_auth_runtime *runtime) { memset(runtime,0,sizeof(*runtime)); }
static HSTRING hs(const WCHAR *text) { HSTRING out; WindowsCreateString(text,lstrlenW(text),&out); return out; }
static int lookup(HSTRING id, IWebAccount *expected, HRESULT expected_error, BOOL cancel)
{
    IAsyncOperation_WebAccount *operation;
    IAsyncInfo *info;
    IWebAccount *account=NULL;
    AsyncStatus status=Started;
    unsigned i;
    HRESULT hr;
    if (FAILED(web_auth_find_account(&provider,id,&operation))) return 1;
    if (FAILED(IAsyncOperation_WebAccount_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info))) return 2;
    if (cancel)
    {
        if (WaitForSingleObject(entered,5000)!=WAIT_OBJECT_0) return 3;
        if (FAILED(IAsyncInfo_Cancel(info))) return 4;
        SetEvent(resume);
    }
    for (i=0;i<500 && status==Started;++i) { Sleep(10); IAsyncInfo_get_Status(info,&status); }
    hr=IAsyncOperation_WebAccount_GetResults(operation,&account);
    if (hr!=expected_error || account!=expected) return 5;
    if (account) IWebAccount_Release(account);
    IAsyncInfo_Close(info); IAsyncInfo_Release(info); IAsyncOperation_WebAccount_Release(operation);
    return 0;
}
int main(void)
{
    IWebAccount *account;
    IWebTokenResponse *response;
    IWebTokenRequestResult *result;
    IMap_HSTRING_HSTRING *properties;
    HSTRING id=hs(L"synthetic-provider-account"), token=hs(L"synthetic-token"), missing=hs(L"missing");
    char handle[65];
    HSTRING privilege_key=hs(L"Privileges"), claims=hs(L"205 209"), scope=hs(L"user.auth.xboxlive.com"), policy=hs(L"MBI_SSL");
    boolean replaced;
    BOOL granted;
    FILETIME ft; ULARGE_INTEGER now;
    unsigned checks=0;
    RoInitialize(RO_INIT_MULTITHREADED);
    memset(handle,'b',64);handle[64]=0;
    GetSystemTimeAsFileTime(&ft);now.LowPart=ft.dwLowDateTime;now.HighPart=ft.dwHighDateTime;
    if (FAILED(web_auth_create_account(&provider,id,handle,7,&account))) return 10;
    web_auth_account_set_expiry(account,now.QuadPart+36000000000ull);
    if (FAILED(web_auth_create_string_map(&properties)) || FAILED(web_auth_create_response(token,account,properties,&response)) ||
        FAILED(web_auth_create_success_result(response,&result))) return 11;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(properties,privilege_key,claims,&replaced))) return 30;
    web_auth_remember_account(result,&package,now.QuadPart+36000000000ull);
    if (web_auth_check_cached_privilege(205,scope,policy,&granted)!=S_OK || !granted) return 31;
    if (web_auth_check_cached_privilege(254,scope,policy,&granted)!=S_OK || granted) return 32;
    validation=E_ACCESSDENIED;
    if (web_auth_check_cached_privilege(205,scope,policy,&granted)!=E_ACCESSDENIED || granted) return 33;
    validation=E_FAIL;
    if (web_auth_check_cached_privilege(205,scope,policy,&granted)!=E_FAIL || granted) return 34;
    validation=S_OK;
    WindowsDeleteString(claims);claims=hs(L"205x");
    IMap_HSTRING_HSTRING_Insert(properties,privilege_key,claims,&replaced);
    web_auth_remember_account(result,&package,now.QuadPart+36000000000ull);
    if (web_auth_check_cached_privilege(205,scope,policy,&granted)!=HRESULT_FROM_WIN32(ERROR_INVALID_DATA) || granted) return 35;
    WindowsDeleteString(claims);claims=hs(L"205 209");
    IMap_HSTRING_HSTRING_Insert(properties,privilege_key,claims,&replaced);
    web_auth_remember_account(result,&package,now.QuadPart+36000000000ull);
    WindowsDeleteString(privilege_key);WindowsDeleteString(claims);WindowsDeleteString(scope);WindowsDeleteString(policy);
    validations=0;

    if (lookup(id,account,S_OK,FALSE)) return 12;
    ++checks;
    if (lookup(missing,NULL,S_OK,FALSE) || validations!=1) return 13;
    ++checks;
    package.title_id=4661;
    if (lookup(id,NULL,S_OK,FALSE) || validations!=1) return 14;
    package.title_id=4660; ++checks;
    validation=E_ACCESSDENIED;
    if (lookup(id,NULL,S_OK,FALSE)) return 15;
    ++checks;
    validation=E_FAIL;
    if (lookup(id,NULL,E_FAIL,FALSE)) return 16;
    ++checks;
    validation=S_OK; entered=CreateEventW(NULL,TRUE,FALSE,NULL);resume=CreateEventW(NULL,TRUE,FALSE,NULL);
    if (lookup(id,NULL,E_ABORT,TRUE)) return 17;
    ++checks;
    /* Cancellation can complete while the held validator is still unwinding. */
    Sleep(50); CloseHandle(entered);CloseHandle(resume);entered=resume=NULL;
    /* Relogin preserves the provider ID, but revokes the old broker binding. */
    IWebTokenRequestResult_Release(result); IWebTokenResponse_Release(response);
    IWebAccount_Release(account);
    expected_generation = 8; memset(handle,'c',64);
    if (FAILED(web_auth_create_account(&provider,id,handle,8,&account))) return 20;
    web_auth_account_set_expiry(account,now.QuadPart+36000000000ull);
    if (FAILED(web_auth_create_response(token,account,properties,&response)) ||
        FAILED(web_auth_create_success_result(response,&result))) return 21;
    web_auth_remember_account(result,&package,now.QuadPart+36000000000ull);
    if (lookup(id,account,S_OK,FALSE)) return 22;
    ++checks;
    web_auth_account_set_expiry(account,now.QuadPart-1);
    if (lookup(id,NULL,S_OK,FALSE)) return 18;
    ++checks;
    IWebTokenRequestResult_Release(result); IWebTokenResponse_Release(response);
    IMap_HSTRING_HSTRING_Release(properties); IWebAccount_Release(account);
    WindowsDeleteString(id);WindowsDeleteString(token);WindowsDeleteString(missing);
    RoUninitialize();
    return checks==8 ? 0 : 19;
}
