/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include "wine/test.h"
#undef open

static UINT32 close_calls;
static HRESULT enumeration_error;
static BOOL empty;
static int32_t __cdecl open_provider(const char *scid,void **out) {*out=&close_calls;return S_OK;}
static void __cdecl close_provider(void *handle) {++close_calls;}
static int32_t __cdecl enumerate(void *handle,const char *prefix,NexusSaveContainerVisitor visitor,void *context)
{
    static const struct {const char *name;UINT64 size;} containers[]={{"alpha",0x100000007ULL},{"alpine",0},{"beta",42}};
    UINT32 i;
    if(FAILED(enumeration_error)) return enumeration_error;
    for(i=0;!empty && i<ARRAY_SIZE(containers);++i)
        if(!strncmp(containers[i].name,prefix,strlen(prefix)) &&
           !visitor(containers[i].name,"Display",containers[i].size,1700000000,TRUE,context)) break;
    return S_OK;
}
HRESULT save_runtime_open(struct save_runtime *runtime)
{
    memset(runtime,0,sizeof(*runtime));runtime->api.open=open_provider;
    runtime->api.close=close_provider;runtime->api.containers=enumerate;return S_OK;
}
void save_runtime_close(struct save_runtime *runtime) {}
const NexusLegacyGameSaveApiV1 *save_container_api(IGameSaveContainer *c) {return NULL;}
void *save_container_handle(IGameSaveContainer *c) {return NULL;}
HRESULT save_container_create(IGameSaveProvider *p,HSTRING n,IGameSaveContainer **out) {return E_NOTIMPL;}

static void await_operation(IUnknown *operation,AsyncStatus expected)
{
    IAsyncInfo *info;
    AsyncStatus status=Started;
    UINT32 i;
    HRESULT hr=IUnknown_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info);
    ok(hr==S_OK,"Missing async information %#lx.\n",hr);
    if(FAILED(hr)) return;
    for(i=0;i<500 && status==Started;++i) {IAsyncInfo_get_Status(info,&status);Sleep(10);}
    ok(status==expected,"Unexpected async status %u, expected %u.\n",status,expected);
    IAsyncInfo_Release(info);
}
static IVectorView_GameSaveContainerInfo *results(IAsyncOperation_GameSaveContainerInfoGetResult *operation,GameSaveErrorStatus expected)
{
    IGameSaveContainerInfoGetResult *result=NULL;
    IVectorView_GameSaveContainerInfo *view=NULL;
    GameSaveErrorStatus status;
    IUnknown *typed=NULL;
    HRESULT hr=IAsyncOperation_GameSaveContainerInfoGetResult_QueryInterface(operation,&IID_IAsyncOperation_GameSaveContainerInfoGetResult,(void **)&typed);
    ok(hr==S_OK && typed,"Wrong typed operation identity %#lx.\n",hr);
    if(typed) IUnknown_Release(typed);
    await_operation((IUnknown *)operation,Completed);
    hr=IAsyncOperation_GameSaveContainerInfoGetResult_GetResults(operation,&result);
    ok(hr==S_OK,"GetResults returned %#lx.\n",hr);
    if(FAILED(hr)) return NULL;
    hr=IGameSaveContainerInfoGetResult_get_Status(result,&status);
    ok(hr==S_OK && status==expected,"Status returned %#lx, %#x.\n",hr,status);
    hr=IGameSaveContainerInfoGetResult_get_Value(result,&view);
    ok(hr==S_OK,"get_Value returned %#lx.\n",hr);
    if(expected!=GameSaveErrorStatus_Ok) ok(!view,"Failure returned a success vector.\n");
    if(view)
    {
        hr=IVectorView_GameSaveContainerInfo_QueryInterface(view,&IID_IVectorView_GameSaveContainerInfo,(void **)&typed);
        ok(hr==S_OK && typed,"Wrong typed vector identity %#lx.\n",hr);
        if(typed) IUnknown_Release(typed);
    }
    IGameSaveContainerInfoGetResult_Release(result);return view;
}
static void check_container(IVectorView_GameSaveContainerInfo *view,UINT32 index,const WCHAR *expected,UINT64 size)
{
    IGameSaveContainerInfo *info;
    HSTRING name=NULL;
    UINT64 actual;
    DateTime modified;
    boolean sync;
    HRESULT hr=IVectorView_GameSaveContainerInfo_GetAt(view,index,&info);
    ok(hr==S_OK,"GetAt returned %#lx.\n",hr);
    if(FAILED(hr)) return;
    hr=IGameSaveContainerInfo_get_Name(info,&name);
    ok(hr==S_OK && !wcscmp(WindowsGetStringRawBuffer(name,NULL),expected),"Unexpected blob name, hr %#lx.\n",hr);
    hr=IGameSaveContainerInfo_get_TotalSize(info,&actual);
    ok(hr==S_OK && actual==size,"Size returned %#lx.\n",hr);
    WindowsDeleteString(name);name=NULL;
    hr=IGameSaveContainerInfo_get_DisplayName(info,&name);
    ok(hr==S_OK && !wcscmp(WindowsGetStringRawBuffer(name,NULL),L"Display"),"Wrong display name.\n");
    hr=IGameSaveContainerInfo_get_LastModifiedTime(info,&modified);
    ok(hr==S_OK && modified.UniversalTime==133444736000000000LL,"Wrong timestamp.\n");
    hr=IGameSaveContainerInfo_get_NeedsSync(info,&sync);
    ok(hr==S_OK && sync,"Wrong sync flag.\n");
    WindowsDeleteString(name);IGameSaveContainerInfo_Release(info);
}
static void test_query(void)
{
    IGameSaveProvider *provider=NULL;
    IAsyncOperation_GameSaveProviderGetResult *open_operation;
    IGameSaveProviderGetResult *open_result;
    IGameSaveContainerInfoQuery *query;
    IAsyncOperation_GameSaveContainerInfoGetResult *operation;
    IAsyncOperation_UINT32 *count_operation;
    IVectorView_GameSaveContainerInfo *view;
    UINT32 count;
    HSTRING name,prefix;
    HRESULT hr;
    WindowsCreateString(L"00000000-0000-0000-0000-000000000001",36,&name);
    hr=save_provider_create_async(NULL,name,FALSE,&open_operation);WindowsDeleteString(name);
    ok(hr==S_OK,"Cannot open provider %#lx.\n",hr);
    if(FAILED(hr)) return;
    await_operation((IUnknown *)open_operation,Completed);
    hr=IAsyncOperation_GameSaveProviderGetResult_GetResults(open_operation,&open_result);
    IAsyncOperation_GameSaveProviderGetResult_Release(open_operation);
    ok(hr==S_OK,"Cannot get provider result %#lx.\n",hr);
    if(FAILED(hr)) return;
    hr=IGameSaveProviderGetResult_get_Value(open_result,&provider);
    IGameSaveProviderGetResult_Release(open_result);
    ok(hr==S_OK && provider,"Cannot get provider %#lx.\n",hr);
    if(!provider) return;
    hr=IGameSaveProvider_CreateContainerInfoQuery(provider,&query);
    ok(hr==S_OK,"Unfiltered query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        hr=IGameSaveContainerInfoQuery_GetItemCountAsync(query,&count_operation);
        ok(hr==S_OK,"Unfiltered count returned %#lx.\n",hr);
        if(SUCCEEDED(hr))
        {
            await_operation((IUnknown *)count_operation,Completed);
            hr=IAsyncOperation_UINT32_GetResults(count_operation,&count);
            ok(hr==S_OK && count==3,"Unfiltered count returned %#lx, %u.\n",hr,count);
            IAsyncOperation_UINT32_Release(count_operation);
        }
        IGameSaveContainerInfoQuery_Release(query);
    }
    WindowsCreateString(L"al",2,&prefix);
    hr=IGameSaveProvider_CreateContainerInfoQueryWithName(provider,prefix,NULL);
    ok(hr==E_POINTER,"NULL query returned %#lx.\n",hr);
    hr=IGameSaveProvider_CreateContainerInfoQueryWithName(provider,prefix,&query);WindowsDeleteString(prefix);
    ok(hr==S_OK,"CreateContainerInfoQueryWithName returned %#lx.\n",hr);
    IGameSaveProvider_Release(provider);
    if(FAILED(hr)) return;
    ok(!close_calls,"Query did not retain its container.\n");
    hr=IGameSaveContainerInfoQuery_GetItemCountAsync(query,&count_operation);
    ok(hr==S_OK,"Count query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)count_operation,Completed);
        hr=IAsyncOperation_UINT32_GetResults(count_operation,&count);
        ok(hr==S_OK && count==2,"Count returned %#lx, %u.\n",hr,count);
        IAsyncOperation_UINT32_Release(count_operation);
    }
    hr=IGameSaveContainerInfoQuery_GetContainerInfoAsync(query,&operation);
    ok(hr==S_OK,"All blobs query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);
        IAsyncOperation_GameSaveContainerInfoGetResult_Release(operation);
        if(view)
        {
            IVectorView_GameSaveContainerInfo_get_Size(view,&count);ok(count==2,"Got %u blobs.\n",count);
            check_container(view,0,L"alpha",0x100000007ULL);check_container(view,1,L"alpine",0);
            IVectorView_GameSaveContainerInfo_Release(view);
        }
    }
    hr=IGameSaveContainerInfoQuery_GetContainerInfoWithIndexAndMaxAsync(query,1,1,&operation);
    ok(hr==S_OK,"Paged query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);IAsyncOperation_GameSaveContainerInfoGetResult_Release(operation);
        if(view)
        {
            IVectorView_GameSaveContainerInfo_get_Size(view,&count);ok(count==1,"Got %u page items.\n",count);
            check_container(view,0,L"alpine",0);IVectorView_GameSaveContainerInfo_Release(view);
        }
    }
    enumeration_error=E_ACCESSDENIED;
    hr=IGameSaveContainerInfoQuery_GetContainerInfoAsync(query,&operation);
    ok(hr==S_OK,"Failure query returned %#lx.\n",hr);
    if(SUCCEEDED(hr)) {view=results(operation,GameSaveErrorStatus_NoAccess);if(view) IVectorView_GameSaveContainerInfo_Release(view);IAsyncOperation_GameSaveContainerInfoGetResult_Release(operation);}
    hr=IGameSaveContainerInfoQuery_GetItemCountAsync(query,&count_operation);
    ok(hr==S_OK,"Failure count returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)count_operation,Error);
        hr=IAsyncOperation_UINT32_GetResults(count_operation,&count);
        ok(hr==E_ACCESSDENIED,"Failure count returned %#lx.\n",hr);
        IAsyncOperation_UINT32_Release(count_operation);
    }
    enumeration_error=S_OK;empty=TRUE;
    hr=IGameSaveContainerInfoQuery_GetContainerInfoAsync(query,&operation);
    ok(hr==S_OK,"Empty query returned %#lx.\n",hr);
    IGameSaveContainerInfoQuery_Release(query);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);IAsyncOperation_GameSaveContainerInfoGetResult_Release(operation);
        if(view) {IVectorView_GameSaveContainerInfo_get_Size(view,&count);ok(!count,"Empty container returned %u blobs.\n",count);IVectorView_GameSaveContainerInfo_Release(view);}
    }
    ok(close_calls==1,"Leaked container/provider: %u.\n",close_calls);
}
START_TEST(container_query)
{
    RoInitialize(RO_INIT_MULTITHREADED);test_query();RoUninitialize();
}
