/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include "wine/test.h"

static LONG provider_refs=1;
static UINT32 close_calls;
static HRESULT enumeration_error;
static BOOL empty;
static ULONG WINAPI provider_addref(IGameSaveProvider *iface) {return InterlockedIncrement(&provider_refs);}
static ULONG WINAPI provider_release(IGameSaveProvider *iface) {return InterlockedDecrement(&provider_refs);}
static const IGameSaveProviderVtbl provider_vtbl={.AddRef=provider_addref,.Release=provider_release};
static IGameSaveProvider provider={&provider_vtbl};
static int32_t __cdecl open_container(void *provider,const char *name,void **out) {*out=&close_calls;return S_OK;}
static void __cdecl close_container(void *handle) {++close_calls;}
static int32_t __cdecl enumerate(void *handle,const char *prefix,NexusSaveBlobVisitor visitor,void *context)
{
    static const struct {const char *name;UINT32 size;} blobs[]={{"alpha",7},{"alpine",0},{"beta",42}};
    UINT32 i;
    if(FAILED(enumeration_error)) return enumeration_error;
    for(i=0;!empty && i<ARRAY_SIZE(blobs);++i)
        if(!strncmp(blobs[i].name,prefix,strlen(prefix)) && !visitor(blobs[i].name,blobs[i].size,context)) break;
    return S_OK;
}
static const NexusLegacyGameSaveApiV1 api={.container=open_container,.close_container=close_container,.blobs=enumerate};
const NexusLegacyGameSaveApiV1 *save_provider_api(IGameSaveProvider *iface) {return &api;}
void *save_provider_handle(IGameSaveProvider *iface) {return iface;}
HRESULT save_container_submit(IGameSaveContainer *c,IMapView_HSTRING_IBuffer *u,IIterable_HSTRING *d,HSTRING n,IAsyncOperation_GameSaveOperationResult **o) {return E_NOTIMPL;}
HRESULT save_container_read(IGameSaveContainer *c,IMapView_HSTRING_IBuffer *b,IAsyncOperation_GameSaveOperationResult **o) {return E_NOTIMPL;}
HRESULT save_container_get(IGameSaveContainer *c,IIterable_HSTRING *n,IAsyncOperation_GameSaveBlobGetResult **o) {return E_NOTIMPL;}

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
static IVectorView_GameSaveBlobInfo *results(IAsyncOperation_GameSaveBlobInfoGetResult *operation,GameSaveErrorStatus expected)
{
    IGameSaveBlobInfoGetResult *result=NULL;
    IVectorView_GameSaveBlobInfo *view=NULL;
    GameSaveErrorStatus status;
    IUnknown *typed=NULL;
    HRESULT hr=IAsyncOperation_GameSaveBlobInfoGetResult_QueryInterface(operation,&IID_IAsyncOperation_GameSaveBlobInfoGetResult,(void **)&typed);
    ok(hr==S_OK && typed,"Wrong typed operation identity %#lx.\n",hr);
    if(typed) IUnknown_Release(typed);
    await_operation((IUnknown *)operation,Completed);
    hr=IAsyncOperation_GameSaveBlobInfoGetResult_GetResults(operation,&result);
    ok(hr==S_OK,"GetResults returned %#lx.\n",hr);
    if(FAILED(hr)) return NULL;
    hr=IGameSaveBlobInfoGetResult_get_Status(result,&status);
    ok(hr==S_OK && status==expected,"Status returned %#lx, %#x.\n",hr,status);
    hr=IGameSaveBlobInfoGetResult_get_Value(result,&view);
    ok(hr==S_OK,"get_Value returned %#lx.\n",hr);
    if(expected!=GameSaveErrorStatus_Ok) ok(!view,"Failure returned a success vector.\n");
    if(view)
    {
        hr=IVectorView_GameSaveBlobInfo_QueryInterface(view,&IID_IVectorView_GameSaveBlobInfo,(void **)&typed);
        ok(hr==S_OK && typed,"Wrong typed vector identity %#lx.\n",hr);
        if(typed) IUnknown_Release(typed);
    }
    IGameSaveBlobInfoGetResult_Release(result);return view;
}
static void check_blob(IVectorView_GameSaveBlobInfo *view,UINT32 index,const WCHAR *expected,UINT32 size)
{
    IGameSaveBlobInfo *info;
    HSTRING name=NULL;
    UINT32 actual;
    HRESULT hr=IVectorView_GameSaveBlobInfo_GetAt(view,index,&info);
    ok(hr==S_OK,"GetAt returned %#lx.\n",hr);
    if(FAILED(hr)) return;
    hr=IGameSaveBlobInfo_get_Name(info,&name);
    ok(hr==S_OK && !wcscmp(WindowsGetStringRawBuffer(name,NULL),expected),"Unexpected blob name, hr %#lx.\n",hr);
    hr=IGameSaveBlobInfo_get_Size(info,&actual);
    ok(hr==S_OK && actual==size,"Size returned %#lx, %u vs %u.\n",hr,actual,size);
    WindowsDeleteString(name);IGameSaveBlobInfo_Release(info);
}
static void test_query(void)
{
    IGameSaveContainer *container;
    IGameSaveBlobInfoQuery *query;
    IAsyncOperation_GameSaveBlobInfoGetResult *operation;
    IAsyncOperation_UINT32 *count_operation;
    IVectorView_GameSaveBlobInfo *view;
    UINT32 count;
    HSTRING name,prefix;
    HRESULT hr;
    WindowsCreateString(L"container",9,&name);
    hr=save_container_create(&provider,name,&container);WindowsDeleteString(name);
    ok(hr==S_OK,"Cannot create container %#lx.\n",hr);
    if(FAILED(hr)) return;
    WindowsCreateString(L"al",2,&prefix);
    hr=IGameSaveContainer_CreateBlobInfoQuery(container,prefix,NULL);
    ok(hr==E_POINTER,"NULL query returned %#lx.\n",hr);
    hr=IGameSaveContainer_CreateBlobInfoQuery(container,prefix,&query);WindowsDeleteString(prefix);
    ok(hr==S_OK,"CreateBlobInfoQuery returned %#lx.\n",hr);
    IGameSaveContainer_Release(container);
    if(FAILED(hr)) return;
    ok(!close_calls,"Query did not retain its container.\n");
    hr=IGameSaveBlobInfoQuery_GetItemCountAsync(query,&count_operation);
    ok(hr==S_OK,"Count query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)count_operation,Completed);
        hr=IAsyncOperation_UINT32_GetResults(count_operation,&count);
        ok(hr==S_OK && count==2,"Count returned %#lx, %u.\n",hr,count);
        IAsyncOperation_UINT32_Release(count_operation);
    }
    hr=IGameSaveBlobInfoQuery_GetBlobInfoAsync(query,&operation);
    ok(hr==S_OK,"All blobs query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);
        IAsyncOperation_GameSaveBlobInfoGetResult_Release(operation);
        if(view)
        {
            IVectorView_GameSaveBlobInfo_get_Size(view,&count);ok(count==2,"Got %u blobs.\n",count);
            check_blob(view,0,L"alpha",7);check_blob(view,1,L"alpine",0);
            IVectorView_GameSaveBlobInfo_Release(view);
        }
    }
    hr=IGameSaveBlobInfoQuery_GetBlobInfoWithIndexAndMaxAsync(query,1,1,&operation);
    ok(hr==S_OK,"Paged query returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);IAsyncOperation_GameSaveBlobInfoGetResult_Release(operation);
        if(view)
        {
            IVectorView_GameSaveBlobInfo_get_Size(view,&count);ok(count==1,"Got %u page items.\n",count);
            check_blob(view,0,L"alpine",0);IVectorView_GameSaveBlobInfo_Release(view);
        }
    }
    enumeration_error=E_ACCESSDENIED;
    hr=IGameSaveBlobInfoQuery_GetBlobInfoAsync(query,&operation);
    ok(hr==S_OK,"Failure query returned %#lx.\n",hr);
    if(SUCCEEDED(hr)) {view=results(operation,GameSaveErrorStatus_NoAccess);if(view) IVectorView_GameSaveBlobInfo_Release(view);IAsyncOperation_GameSaveBlobInfoGetResult_Release(operation);}
    hr=IGameSaveBlobInfoQuery_GetItemCountAsync(query,&count_operation);
    ok(hr==S_OK,"Failure count returned %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)count_operation,Error);
        hr=IAsyncOperation_UINT32_GetResults(count_operation,&count);
        ok(hr==E_ACCESSDENIED,"Failure count returned %#lx.\n",hr);
        IAsyncOperation_UINT32_Release(count_operation);
    }
    enumeration_error=S_OK;empty=TRUE;
    hr=IGameSaveBlobInfoQuery_GetBlobInfoAsync(query,&operation);
    ok(hr==S_OK,"Empty query returned %#lx.\n",hr);
    IGameSaveBlobInfoQuery_Release(query);
    if(SUCCEEDED(hr))
    {
        view=results(operation,GameSaveErrorStatus_Ok);IAsyncOperation_GameSaveBlobInfoGetResult_Release(operation);
        if(view) {IVectorView_GameSaveBlobInfo_get_Size(view,&count);ok(!count,"Empty container returned %u blobs.\n",count);IVectorView_GameSaveBlobInfo_Release(view);}
    }
    ok(close_calls==1 && provider_refs==1,"Leaked container/provider: %u, %ld.\n",close_calls,provider_refs);
}
START_TEST(blob_query)
{
    RoInitialize(RO_INIT_MULTITHREADED);test_query();RoUninitialize();
}
