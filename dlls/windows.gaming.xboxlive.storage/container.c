/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
struct container
{
    IGameSaveContainer iface;
    LONG ref;
    IGameSaveProvider *provider;
    const NexusLegacyGameSaveApiV1 *api;
    void *handle;
    HSTRING name;
};
static struct container *from_container(IGameSaveContainer *iface) {return CONTAINING_RECORD(iface,struct container,iface);}
static HRESULT WINAPI container_query(IGameSaveContainer *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IGameSaveContainer)) return E_NOINTERFACE;
    *out=iface;IGameSaveContainer_AddRef(iface);return S_OK;
}
static ULONG WINAPI container_addref(IGameSaveContainer *iface) {return InterlockedIncrement(&from_container(iface)->ref);}
static ULONG WINAPI container_release(IGameSaveContainer *iface)
{
    struct container *container=from_container(iface);ULONG ref=InterlockedDecrement(&container->ref);
    if(!ref)
    {
        container->api->close_container(container->handle);IGameSaveProvider_Release(container->provider);
        WindowsDeleteString(container->name);free(container);
    }
    return ref;
}
static HRESULT WINAPI container_iids(IGameSaveContainer *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IGameSaveContainer;*count=1;return S_OK;
}
static HRESULT WINAPI container_name(IGameSaveContainer *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsDuplicateString(from_container(iface)->name,out);}
static HRESULT WINAPI container_class(IGameSaveContainer *iface,HSTRING *out)
{
    static const WCHAR name[]=L"Windows.Gaming.XboxLive.Storage.GameSaveContainer";
    if(!out) return E_POINTER;return WindowsCreateString(name,ARRAY_SIZE(name)-1,out);
}
static HRESULT WINAPI container_trust(IGameSaveContainer *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI container_provider(IGameSaveContainer *iface,IGameSaveProvider **out)
{if(!out) return E_POINTER;*out=from_container(iface)->provider;IGameSaveProvider_AddRef(*out);return S_OK;}
static HRESULT WINAPI container_submit(IGameSaveContainer *iface,IMapView_HSTRING_IBuffer *updates,IIterable_HSTRING *deletes,
        HSTRING display,IAsyncOperation_GameSaveOperationResult **out)
{return save_container_submit(iface,updates,deletes,display,out);}
static HRESULT WINAPI container_read(IGameSaveContainer *iface,IMapView_HSTRING_IBuffer *buffers,IAsyncOperation_GameSaveOperationResult **out)
{return save_container_read(iface,buffers,out);}
static HRESULT WINAPI container_get(IGameSaveContainer *iface,IIterable_HSTRING *names,IAsyncOperation_GameSaveBlobGetResult **out)
{return save_container_get(iface,names,out);}
static HRESULT WINAPI container_properties(IGameSaveContainer *iface,IPropertySet *updates,IIterable_HSTRING *deletes,
        HSTRING display,IAsyncOperation_GameSaveOperationResult **out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI container_query_blobs(IGameSaveContainer *iface,HSTRING prefix,IGameSaveBlobInfoQuery **out)
{return save_blob_query_create(iface,prefix,out);}
static const IGameSaveContainerVtbl container_vtbl={container_query,container_addref,container_release,container_iids,
    container_class,container_trust,container_name,container_provider,container_submit,container_read,container_get,
    container_properties,container_query_blobs};
HRESULT save_container_create(IGameSaveProvider *provider,HSTRING name,IGameSaveContainer **out)
{
    struct container *container;
    const WCHAR *raw;
    UINT32 length;
    int count;
    char *utf8;
    HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    raw=WindowsGetStringRawBuffer(name,&length);
    if(!length || wcslen(raw)!=length || !(count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,NULL,0,NULL,NULL)))
        return E_INVALIDARG;
    if(!(utf8=calloc(count+1,1))) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,utf8,count,NULL,NULL);
    if(!(container=calloc(1,sizeof(*container)))) {free(utf8);return E_OUTOFMEMORY;}
    container->iface.lpVtbl=&container_vtbl;container->ref=1;container->api=save_provider_api(provider);
    hr=container->api->container(save_provider_handle(provider),utf8,&container->handle);free(utf8);
    if(SUCCEEDED(hr) && !container->handle) hr=E_UNEXPECTED;
    if(SUCCEEDED(hr)) hr=WindowsDuplicateString(name,&container->name);
    if(FAILED(hr)) {if(container->handle) container->api->close_container(container->handle);free(container);return hr;}
    container->provider=provider;IGameSaveProvider_AddRef(provider);*out=&container->iface;return S_OK;
}

const NexusLegacyGameSaveApiV1 *save_container_api(IGameSaveContainer *iface) {return from_container(iface)->api;}
void *save_container_handle(IGameSaveContainer *iface) {return from_container(iface)->handle;}
