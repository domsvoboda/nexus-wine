/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include "wine/test.h"

static const BYTE original[] = {0, 0xff, 'a', 0, 0x80, 'b'};
static BYTE committed[64], pending[64];
static UINT32 committed_size, pending_size;
static BOOL committed_exists, pending_exists;
static HANDLE gate;
static HRESULT update_failure,write_failure,submit_failure;
static LONG provider_refs = 1;

static ULONG WINAPI provider_addref(IGameSaveProvider *iface) {return InterlockedIncrement(&provider_refs);}
static ULONG WINAPI provider_release(IGameSaveProvider *iface) {return InterlockedDecrement(&provider_refs);}
static const IGameSaveProviderVtbl provider_vtbl = {.AddRef=provider_addref, .Release=provider_release};
static IGameSaveProvider provider = {&provider_vtbl};
static int32_t __cdecl open_container(void *provider, const char *name, void **out) {*out=committed;return S_OK;}
static void __cdecl close_handle(void *handle) {}
static int32_t __cdecl update(void *container, const char *display, void **out)
{
    *out=NULL;
    if(FAILED(update_failure)) return update_failure;
    WaitForSingleObject(gate, INFINITE);
    pending_size=committed_size;pending_exists=committed_exists;
    memcpy(pending,committed,committed_size);*out=pending;return S_OK;
}
static int32_t __cdecl write_blob(void *handle, const char *name, const void *bytes, uint32_t size)
{
    if(FAILED(write_failure)) return write_failure;
    if(size>sizeof(pending)) return E_INVALIDARG;
    memcpy(pending,bytes,size);pending_size=size;pending_exists=TRUE;return S_OK;
}
static int32_t __cdecl submit(void *handle)
{if(FAILED(submit_failure)) return submit_failure;
    memcpy(committed,pending,pending_size);committed_size=pending_size;committed_exists=pending_exists;return S_OK;}
static int32_t __cdecl remove_blob(void *handle,const char *name)
{pending_exists=FALSE;pending_size=0;return S_OK;}
static int32_t __cdecl read_many(void *handle, const char *const *names, uint32_t count,
                               NexusSaveDataVisitor visitor, void *context)
{
    UINT32 i;
    if(!committed_exists) return (int32_t)0x80830008;
    for(i=0;i<count;++i) if(!visitor(names[i],committed,committed_size,context)) break;
    return S_OK;
}
static const NexusLegacyGameSaveApiV1 api = {.container=open_container, .close_container=close_handle,
    .update=update, .write=write_blob, .remove=remove_blob, .submit=submit, .close_update=close_handle, .read_many=read_many};
const NexusLegacyGameSaveApiV1 *save_provider_api(IGameSaveProvider *iface) {return &api;}
void *save_provider_handle(IGameSaveProvider *iface) {return iface;}

static void await_operation(IUnknown *operation)
{
    IAsyncInfo *info;
    AsyncStatus status=Started;
    UINT32 i;
    HRESULT hr=IUnknown_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info);
    ok(hr==S_OK,"Missing async information %#lx.\n",hr);
    if(FAILED(hr)) return;
    for(i=0;i<500 && status==Started;++i) {IAsyncInfo_get_Status(info,&status);Sleep(10);}
    ok(status==Completed,"Unexpected asynchronous status %u.\n",status);
    IAsyncInfo_Release(info);
}

static void test_roundtrip(void)
{
    IGameSaveContainer *container;
    IAsyncOperation_GameSaveOperationResult *operation;
    IAsyncOperation_GameSaveBlobGetResult *read;
    IGameSaveOperationResult *result;
    IGameSaveBlobGetResult *blobs;
    IBufferFactory *factory;
    IBuffer *buffer, *loaded;
    IBufferByteAccess *access;
    IMapView_HSTRING_IBuffer *map, *values;
    IVectorView_HSTRING *view;
    IIterable_HSTRING *names;
    HSTRING name, display, class_name, *keys;
    BYTE *bytes;
    UINT32 length;
    GameSaveErrorStatus status;
    HRESULT hr;

    WindowsCreateString(L"container",9,&name);
    hr=save_container_create(&provider,name,&container);
    ok(hr==S_OK,"Cannot create container %#lx.\n",hr);
    WindowsDeleteString(name);
    if(FAILED(hr)) return;
    WindowsCreateString(L"Windows.Storage.Streams.Buffer",30,&class_name);
    hr=RoGetActivationFactory(class_name,&IID_IBufferFactory,(void **)&factory);
    WindowsDeleteString(class_name);
    ok(hr==S_OK,"Cannot activate buffers %#lx.\n",hr);
    if(FAILED(hr)) {IGameSaveContainer_Release(container);return;}
    IBufferFactory_Create(factory,sizeof(original),&buffer);IBufferFactory_Release(factory);
    IBuffer_put_Length(buffer,sizeof(original));
    IBuffer_QueryInterface(buffer,&IID_IBufferByteAccess,(void **)&access);
    IBufferByteAccess_Buffer(access,&bytes);memcpy(bytes,original,sizeof(original));
    WindowsCreateString(L"checkpoint",10,&name);
    save_blob_map_create(&name,&buffer,1,&map);
    WindowsCreateString(L"Saved progress",14,&display);
    ResetEvent(gate);
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,NULL,display,&operation);
    ok(hr==S_OK,"SubmitUpdatesAsync failed %#lx.\n",hr);
    /* Callers can change and release their input after the operation starts. */
    memset(bytes,0xcc,sizeof(original));IBuffer_put_Length(buffer,1);
    IBufferByteAccess_Release(access);IBuffer_Release(buffer);
    IMapView_HSTRING_IBuffer_Release(map);WindowsDeleteString(display);
    SetEvent(gate);
    if(FAILED(hr)) {WindowsDeleteString(name);IGameSaveContainer_Release(container);return;}
    await_operation((IUnknown *)operation);
    hr=IAsyncOperation_GameSaveOperationResult_GetResults(operation,&result);
    ok(hr==S_OK,"Cannot get update result %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        IGameSaveOperationResult_get_Status(result,&status);
        ok(status==GameSaveErrorStatus_Ok,"Update status %#x.\n",status);
        IGameSaveOperationResult_Release(result);
    }
    IAsyncOperation_GameSaveOperationResult_Release(operation);
    keys=calloc(1,sizeof(*keys));keys[0]=name;
    save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,
                       (void **)keys,1,(void **)&view);
    IVectorView_HSTRING_QueryInterface(view,&IID_IIterable_HSTRING,(void **)&names);
    hr=IGameSaveContainer_GetAsync(container,names,&read);
    ok(hr==S_OK,"GetAsync failed %#lx.\n",hr);
    IIterable_HSTRING_Release(names);IVectorView_HSTRING_Release(view);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)read);
        hr=IAsyncOperation_GameSaveBlobGetResult_GetResults(read,&blobs);
        ok(hr==S_OK,"Cannot get blobs %#lx.\n",hr);
        if(SUCCEEDED(hr))
        {
            IGameSaveBlobGetResult_get_Value(blobs,&values);
            WindowsCreateString(L"checkpoint",10,&name);
            hr=IMapView_HSTRING_IBuffer_Lookup(values,name,&loaded);
            WindowsDeleteString(name);
            ok(hr==S_OK,"Cannot reload checkpoint %#lx.\n",hr);
            if(SUCCEEDED(hr))
            {
                IBuffer_get_Length(loaded,&length);
                ok(length==sizeof(original),"Saved length changed to %u.\n",length);
                IBuffer_QueryInterface(loaded,&IID_IBufferByteAccess,(void **)&access);
                IBufferByteAccess_Buffer(access,&bytes);
                ok(length==sizeof(original) && !memcmp(bytes,original,sizeof(original)),"Saved binary snapshot changed.\n");
                IBufferByteAccess_Release(access);IBuffer_Release(loaded);
            }
            IMapView_HSTRING_IBuffer_Release(values);IGameSaveBlobGetResult_Release(blobs);
        }
        IAsyncOperation_GameSaveBlobGetResult_Release(read);
    }
    IGameSaveContainer_Release(container);
}
static void test_delete(void)
{
    IGameSaveContainer *container;
    IAsyncOperation_GameSaveOperationResult *operation;
    IGameSaveOperationResult *result;
    IAsyncOperation_GameSaveBlobGetResult *read;
    IGameSaveBlobGetResult *blobs;
    IVectorView_HSTRING *view;
    IIterable_HSTRING *names;
    HSTRING name,*keys;
    GameSaveErrorStatus status;
    HRESULT hr;

    WindowsCreateString(L"container",9,&name);
    hr=save_container_create(&provider,name,&container);WindowsDeleteString(name);
    ok(hr==S_OK,"Cannot reopen container %#lx.\n",hr);
    if(FAILED(hr)) return;
    keys=calloc(1,sizeof(*keys));WindowsCreateString(L"checkpoint",10,keys);
    save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,
                       (void **)keys,1,(void **)&view);
    IVectorView_HSTRING_QueryInterface(view,&IID_IIterable_HSTRING,(void **)&names);
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,NULL,names,NULL,&operation);
    ok(hr==S_OK,"Delete submission failed %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        await_operation((IUnknown *)operation);
        hr=IAsyncOperation_GameSaveOperationResult_GetResults(operation,&result);
        ok(hr==S_OK,"Cannot get delete result %#lx.\n",hr);
        if(SUCCEEDED(hr))
        {
            IGameSaveOperationResult_get_Status(result,&status);
            ok(status==GameSaveErrorStatus_Ok,"Delete status %#x.\n",status);
            IGameSaveOperationResult_Release(result);
        }
        IAsyncOperation_GameSaveOperationResult_Release(operation);
        hr=IGameSaveContainer_GetAsync(container,names,&read);
        ok(hr==S_OK,"Deleted blob read failed %#lx.\n",hr);
        if(SUCCEEDED(hr))
        {
            await_operation((IUnknown *)read);
            hr=IAsyncOperation_GameSaveBlobGetResult_GetResults(read,&blobs);
            ok(hr==S_OK,"Cannot get deleted blob result %#lx.\n",hr);
            if(SUCCEEDED(hr))
            {
                IGameSaveBlobGetResult_get_Status(blobs,&status);
                ok(status==GameSaveErrorStatus_BlobNotFound,"Deleted checkpoint still readable: %#x.\n",status);
                IGameSaveBlobGetResult_Release(blobs);
            }
            IAsyncOperation_GameSaveBlobGetResult_Release(read);
        }
    }
    IIterable_HSTRING_Release(names);IVectorView_HSTRING_Release(view);IGameSaveContainer_Release(container);
}
static void test_invalid_updates(void)
{
    IGameSaveContainer *container;
    IAsyncOperation_GameSaveOperationResult *operation;
    IBufferFactory *factory;
    IBuffer *buffer;
    IMapView_HSTRING_IBuffer *map;
    IVectorView_HSTRING *view;
    IIterable_HSTRING *deletes;
    HSTRING name,display,class_name,*keys;
    WCHAR long_name[65],long_display[129];
    HRESULT hr;
    UINT32 i;

    WindowsCreateString(L"container",9,&name);save_container_create(&provider,name,&container);WindowsDeleteString(name);
    WindowsCreateString(L"Windows.Storage.Streams.Buffer",30,&class_name);
    RoGetActivationFactory(class_name,&IID_IBufferFactory,(void **)&factory);WindowsDeleteString(class_name);
    IBufferFactory_Create(factory,1,&buffer);IBuffer_put_Length(buffer,1);
    for(i=0;i<64;++i) long_name[i]='a';long_name[64]=0;
    WindowsCreateString(long_name,64,&name);save_blob_map_create(&name,&buffer,1,&map);WindowsDeleteString(name);
    operation=(void *)0xdeadbeef;
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,NULL,NULL,&operation);
    ok(hr==E_INVALIDARG && !operation,"Overlong blob name accepted: %#lx, %p.\n",hr,operation);
    if(SUCCEEDED(hr)) {await_operation((IUnknown *)operation);IAsyncOperation_GameSaveOperationResult_Release(operation);}
    IMapView_HSTRING_IBuffer_Release(map);

    WindowsCreateString(L"checkpoint",10,&name);save_blob_map_create(&name,&buffer,1,&map);
    keys=calloc(1,sizeof(*keys));WindowsDuplicateString(name,keys);
    save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,
                       (void **)keys,1,(void **)&view);
    IVectorView_HSTRING_QueryInterface(view,&IID_IIterable_HSTRING,(void **)&deletes);
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,deletes,NULL,&operation);
    ok(hr==E_INVALIDARG && !operation,"Conflicting write/delete accepted: %#lx.\n",hr);
    if(SUCCEEDED(hr)) {await_operation((IUnknown *)operation);IAsyncOperation_GameSaveOperationResult_Release(operation);}
    IIterable_HSTRING_Release(deletes);IVectorView_HSTRING_Release(view);
    for(i=0;i<128;++i) long_display[i]='b';long_display[128]=0;
    WindowsCreateString(long_display,128,&display);
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,NULL,display,&operation);
    ok(hr==E_INVALIDARG && !operation,"Overlong display name accepted: %#lx.\n",hr);
    if(SUCCEEDED(hr)) {await_operation((IUnknown *)operation);IAsyncOperation_GameSaveOperationResult_Release(operation);}
    WindowsDeleteString(display);IMapView_HSTRING_IBuffer_Release(map);IBuffer_Release(buffer);

    IBufferFactory_Create(factory,16*1024*1024+1,&buffer);IBufferFactory_Release(factory);
    IBuffer_put_Length(buffer,16*1024*1024+1);save_blob_map_create(&name,&buffer,1,&map);
    hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,NULL,NULL,&operation);
    ok(hr==E_INVALIDARG && !operation,"Oversized transaction accepted: %#lx.\n",hr);
    if(SUCCEEDED(hr)) {await_operation((IUnknown *)operation);IAsyncOperation_GameSaveOperationResult_Release(operation);}
    IMapView_HSTRING_IBuffer_Release(map);IBuffer_Release(buffer);WindowsDeleteString(name);
    IGameSaveContainer_Release(container);
}
static void test_runtime_errors(void)
{
    static const HRESULT errors[]={E_ACCESSDENIED,E_ABORT,(HRESULT)GameSaveErrorStatus_OutOfLocalStorage};
    static const GameSaveErrorStatus statuses[]={GameSaveErrorStatus_NoAccess,GameSaveErrorStatus_Abort,GameSaveErrorStatus_OutOfLocalStorage};
    IGameSaveContainer *container;
    IAsyncOperation_GameSaveOperationResult *operation;
    IGameSaveOperationResult *result;
    IBufferFactory *factory;
    IBuffer *buffer;
    IMapView_HSTRING_IBuffer *map;
    HSTRING name,class_name;
    GameSaveErrorStatus status;
    UINT32 i;
    HRESULT hr;
    WindowsCreateString(L"container",9,&name);save_container_create(&provider,name,&container);WindowsDeleteString(name);
    WindowsCreateString(L"Windows.Storage.Streams.Buffer",30,&class_name);
    RoGetActivationFactory(class_name,&IID_IBufferFactory,(void **)&factory);WindowsDeleteString(class_name);
    IBufferFactory_Create(factory,1,&buffer);IBufferFactory_Release(factory);IBuffer_put_Length(buffer,1);
    WindowsCreateString(L"checkpoint",10,&name);save_blob_map_create(&name,&buffer,1,&map);
    WindowsDeleteString(name);IBuffer_Release(buffer);
    for(i=0;i<ARRAY_SIZE(errors);++i)
    {
        update_failure=i==0 ? errors[i] : S_OK;
        write_failure=i==1 ? errors[i] : S_OK;
        submit_failure=i==2 ? errors[i] : S_OK;
        hr=IGameSaveContainer_SubmitUpdatesAsync(container,map,NULL,NULL,&operation);
        ok(hr==S_OK,"Cannot start failing update %#lx.\n",hr);
        if(FAILED(hr)) continue;
        await_operation((IUnknown *)operation);
        hr=IAsyncOperation_GameSaveOperationResult_GetResults(operation,&result);
        ok(hr==S_OK,"Runtime failure became an async error %#lx.\n",hr);
        if(SUCCEEDED(hr))
        {
            IGameSaveOperationResult_get_Status(result,&status);
            ok(status==statuses[i],"Runtime error %#lx became %#x.\n",errors[i],status);
            IGameSaveOperationResult_Release(result);
        }
        IAsyncOperation_GameSaveOperationResult_Release(operation);
    }
    update_failure=write_failure=submit_failure=S_OK;
    IMapView_HSTRING_IBuffer_Release(map);IGameSaveContainer_Release(container);
}
START_TEST(submit)
{
    RoInitialize(RO_INIT_MULTITHREADED);
    gate=CreateEventW(NULL,TRUE,FALSE,NULL);
    test_roundtrip();
    test_delete();
    test_invalid_updates();
    test_runtime_errors();
    CloseHandle(gate);
    RoUninitialize();
}
