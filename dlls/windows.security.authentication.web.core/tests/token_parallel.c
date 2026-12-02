/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Actual WAM workers sharing one lease. The closed issuer invalidates older
 * ticket revisions just like the real broker; no account/network is used. */
#include "initguid.h"
#include "../private.h"
#include <stdio.h>

struct NexusAuthSession {LONG cancelled, initialized;};
static HANDLE first_entered,second_entered,resume;
static BOOL hold_request,refresh,unbound,rotate_lease;
static LONG resolves;
static LONG stale_once;
static HRESULT validation = S_OK;
static UINT64 generation = 7;
static UINT32 title = 4660;
static char account_byte = 'b';
static LONG revision,calls,opens,initializations;
static UINT64 expiry;
static int32_t __cdecl open_session(const NexusAuthContextV1 *context,NexusAuthSession **out)
{InterlockedIncrement(&opens);*out=calloc(1,sizeof(**out));return *out ? S_OK : E_OUTOFMEMORY;}
static int32_t __cdecl resolve(const NexusAuthContextV1 *context,UINT64 id,NexusAuthBindingV1 *out)
{
    *out=(NexusAuthBindingV1){sizeof(*out),1,generation,expiry};
    LONG sequence=InterlockedIncrement(&resolves);
    memset(out->account_handle,rotate_lease ? "0123456789abcdef"[sequence%16] : account_byte,64);return S_OK;
}
static int32_t __cdecl validate(const NexusAuthContextV1 *context,UINT64 id)
{return context->account_generation==generation && context->title_id==title ? validation : E_ACCESSDENIED;}
static int32_t __cdecl request_token(NexusAuthSession *session,const NexusAuthRequestV1 *request,NexusAuthResultV1 **out)
{
    static const char signature[]="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    LONG own=InterlockedIncrement(&revision);
    NexusAuthResultV1 *result;
    InterlockedIncrement(&calls);
    if (!session->initialized || request->force_refresh)
    { session->initialized=1; InterlockedIncrement(&initializations); }
    if(hold_request) {SetEvent(first_entered);WaitForSingleObject(resume,5000);}
    if(own==1) {SetEvent(first_entered);WaitForSingleObject(second_entered,700);Sleep(30);}
    else SetEvent(second_entered);
    if(!(result=calloc(1,sizeof(*result)))) return E_OUTOFMEMORY;
    result->size=sizeof(*result);result->version=1;result->account_generation=request->account_generation;
    result->correlation_id=request->correlation_id;result->expires_filetime=expiry;
    result->outcome=session->cancelled ? NexusAuthCancelled : own!=revision ? NexusAuthAccountChanged : NexusAuthSuccess;
    if (InterlockedCompareExchange(&stale_once,0,0)>0)
    { InterlockedDecrement(&stale_once); result->outcome=NexusAuthAccountChanged; }
    result->detail=result->outcome==NexusAuthSuccess ? S_OK : E_ACCESSDENIED;
    if(result->outcome==NexusAuthSuccess)
    {
        result->profile_provenance=NEXUS_AUTH_PROFILE_USER_ONLY | NEXUS_AUTH_PROFILE_XSTS | NEXUS_AUTH_PROFILE_MSA_BINDING |
            NEXUS_AUTH_PROFILE_ACCEPTED_DEPLOYMENT | NEXUS_AUTH_PROFILE_PROVIDER_ID;
        strcpy(result->account_id,"nexus-xsts-v1:");memset(result->account_id+14,'a',64);
        strcpy(result->xbox_user_id,"12345");strcpy(result->gamertag,"Synthetic");strcpy(result->age_group,"Adult");
        strcpy(result->environment,"prod");strcpy(result->sandbox,"RETAIL");
        result->token="XBL3.0 x=synthetic;synthetic";result->signature=signature;
    }
    *out=result;return S_OK;
}
static void __cdecl cancel_session(NexusAuthSession *session) {InterlockedExchange(&session->cancelled,1);}
static void __cdecl invalidate_session(NexusAuthSession *session) {}
static void __cdecl close_session(NexusAuthSession *session) {free(session);}
static void __cdecl free_result(NexusAuthResultV1 *result) {free(result);}
static int32_t __cdecl result_claims(UINT32 version,const NexusAuthResultV1 *result,NexusAuthResultClaimsV1 *claims)
{*claims=(NexusAuthResultClaimsV1){sizeof(*claims),1,NULL};return S_OK;}
HRESULT web_auth_open_runtime(struct web_auth_runtime *runtime)
{
    memset(runtime,0,sizeof(*runtime));
    runtime->api=(NexusAuthApiV1){sizeof(runtime->api),1,open_session,request_token,cancel_session,invalidate_session,close_session,free_result};
    runtime->user_only_api=runtime->api;runtime->resolve_user_only=resolve;runtime->resolve_account=resolve;runtime->validate_user_only=validate;
    runtime->result_claims=result_claims;
    return S_OK;
}
void web_auth_close_runtime(struct web_auth_runtime *runtime) {}
static HSTRING hs(const WCHAR *text) {HSTRING value=NULL;WindowsCreateString(text,wcslen(text),&value);return value;}
static HRESULT start(IAsyncOperation_WebTokenRequestResult **out)
{
    struct web_auth_snapshot snapshot={0};
    struct web_auth_package_context context={0};
    snapshot.method=hs(L"GET");snapshot.url=hs(L"https://example.invalid/path");
    snapshot.target=hs(L"xboxlive.signin");snapshot.policy=hs(L"DELEGATION");
    snapshot.present=WEB_AUTH_HAS_METHOD | WEB_AUTH_HAS_URL | WEB_AUTH_HAS_TARGET | WEB_AUTH_HAS_POLICY;
    if(!unbound) {snapshot.account_generation=generation;snapshot.account_expires=expiry;memset(snapshot.account_handle,account_byte,64);}
    snapshot.force_refresh=refresh;
    strcpy(context.package_family,"Fixture.Package_123");context.title_id=title;
    return web_auth_token_start(&snapshot,&context,out);
}
static int finish_status(IAsyncOperation_WebTokenRequestResult *operation,BOOL canceled,WebTokenRequestStatus expected)
{
    IAsyncInfo *info;IWebTokenRequestResult *result=NULL;
    WebTokenRequestStatus result_status;
    AsyncStatus status=Started;
    HRESULT hr;unsigned i;int error=0;
    if(FAILED(IAsyncOperation_WebTokenRequestResult_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info))) return 1;
    for(i=0;i<500 && status==Started;++i) {IAsyncInfo_get_Status(info,&status);Sleep(10);}
    hr=IAsyncOperation_WebTokenRequestResult_GetResults(operation,&result);
    if(canceled) {if(status!=Canceled || hr!=E_ABORT || result) error=2;}
    else if(status!=Completed || FAILED(hr) || !result) error=3;
    else if(FAILED(IWebTokenRequestResult_get_ResponseStatus(result,&result_status)) || result_status!=expected)
    {fprintf(stderr,"Parallel token returned status %u.\n",result_status);error=4;}
    if(result) IWebTokenRequestResult_Release(result);
    IAsyncInfo_Close(info);IAsyncInfo_Release(info);IAsyncOperation_WebTokenRequestResult_Release(operation);
    return error;
}
static int finish(IAsyncOperation_WebTokenRequestResult *operation,BOOL canceled)
{ return finish_status(operation,canceled,WebTokenRequestStatus_Success); }
static int single(void)
{
    IAsyncOperation_WebTokenRequestResult *operation;
    return FAILED(start(&operation)) ? 1 : finish(operation,FALSE);
}
int main(void)
{
    IAsyncOperation_WebTokenRequestResult *first,*second;
    IAsyncInfo *info;
    FILETIME time;ULARGE_INTEGER now;
    int error=0;
    LONG before_opens,before_initializations;
    RoInitialize(RO_INIT_MULTITHREADED);
    GetSystemTimeAsFileTime(&time);now.LowPart=time.dwLowDateTime;now.HighPart=time.dwHighDateTime;
    expiry=now.QuadPart+36000000000ull;
    first_entered=CreateEventW(NULL,TRUE,FALSE,NULL);second_entered=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(FAILED(start(&first)) || WaitForSingleObject(first_entered,5000)!=WAIT_OBJECT_0 || FAILED(start(&second))) return 10;
    error|=finish(first,FALSE);error|=finish(second,FALSE);
    if(error) return error;
    if(opens!=1 || initializations!=1)
    {
        fprintf(stderr,"Session reuse: expected one open/initialization for two real workers, got %ld/%ld.\n",opens,initializations);
        return 20;
    }
    revision=calls=0;ResetEvent(first_entered);ResetEvent(second_entered);
    if(FAILED(start(&first)) || WaitForSingleObject(first_entered,5000)!=WAIT_OBJECT_0 || FAILED(start(&second))) return 11;
    IAsyncOperation_WebTokenRequestResult_QueryInterface(second,&IID_IAsyncInfo,(void **)&info);
    IAsyncInfo_Cancel(info);IAsyncInfo_Release(info);
    error|=finish(first,FALSE);error|=finish(second,TRUE);
    if(calls!=1) error=12;
    if(error) return error;
    if(single() || opens!=1 || initializations!=1) return 21;
    /* Force refresh is forwarded to the runtime rather than satisfied from
     * retained state; changing the context must open an independent session. */
    refresh=TRUE;
    if(single() || opens!=1 || initializations!=2) return 22;
    refresh=FALSE; ++title;
    if(single() || opens!=2 || initializations!=3) return 23;
    ++generation;account_byte='c';
    if(single() || opens!=3 || initializations!=4) return 24;
    /* A stale ticket revision is recoverable only after the real binding
     * validator agrees, and only one new session may be tried. */
    before_opens=opens;before_initializations=initializations;
    stale_once=1;
    if(single() || opens!=before_opens+1 || initializations!=before_initializations+1) return 25;
    before_opens=opens;stale_once=2;
    if(FAILED(start(&first)) || finish_status(first,FALSE,WebTokenRequestStatus_AccountSwitch) ||
       opens!=before_opens+1 || stale_once) return 30;
    if(single() || opens!=before_opens+2) return 31;
    before_opens=opens;validation=E_ACCESSDENIED;
    if(FAILED(start(&first)) || finish_status(first,FALSE,WebTokenRequestStatus_ProviderError) || opens!=before_opens) return 26;
    validation=S_OK;
    if(single() || opens!=before_opens+1) return 27;
    /* Cancel a reused session while its request is running. The next worker
     * must not inherit the canceled runtime session. */
    before_opens=opens;hold_request=TRUE;
    ResetEvent(first_entered);resume=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(FAILED(start(&first)) || WaitForSingleObject(first_entered,5000)!=WAIT_OBJECT_0) return 28;
    IAsyncOperation_WebTokenRequestResult_QueryInterface(first,&IID_IAsyncInfo,(void **)&info);
    IAsyncInfo_Cancel(info);IAsyncInfo_Release(info);
    SetEvent(resume);hold_request=FALSE;
    if(finish(first,TRUE) || single() || opens!=before_opens+1) return 29;
    /* Anonymous requests must reuse the currently validated account lease.
     * A resolver may issue a new opaque lease on every call for the same user;
     * comparing newly issued lease strings would force a new sign-in each time. */
    unbound=rotate_lease=TRUE;before_opens=opens;before_initializations=initializations;
    LONG before_resolves=resolves;
    if(single() || single() || opens!=before_opens || initializations!=before_initializations || resolves!=before_resolves)
    {
        fprintf(stderr,"ANONYMOUS_TOKEN redundant opens=%ld initializations=%ld resolves=%ld\n",
                opens-before_opens,initializations-before_initializations,resolves-before_resolves);
        return 32;
    }
    /* Reuse cannot hide a change of the actual selected account. Its old lease
     * fails validation, so the anonymous route must resolve and open afresh. */
    ++generation;before_opens=opens;before_resolves=resolves;
    if(single() || opens!=before_opens+1 || resolves!=before_resolves+1) return 33;
    ++title;before_opens=opens;before_resolves=resolves;
    if(single() || opens!=before_opens+1 || resolves!=before_resolves+1) return 34;
    validation=E_ACCESSDENIED;before_opens=opens;
    if(FAILED(start(&first)) || finish_status(first,FALSE,WebTokenRequestStatus_ProviderError) ||
       opens!=before_opens) return 35;
    validation=S_OK;
    if(single() || opens!=before_opens+1) return 36;
    CloseHandle(resume);
    CloseHandle(first_entered);CloseHandle(second_entered);RoUninitialize();
    printf("PARALLEL_TOKEN failures=%d\n",error);return error;
}
