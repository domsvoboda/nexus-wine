/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

struct blob_info
{
    IGameSaveBlobInfo iface;
    LONG ref;
    HSTRING name;
    UINT32 size;
};

static struct blob_info *from_info(IGameSaveBlobInfo *iface)
{return CONTAINING_RECORD(iface,struct blob_info,iface);}
static HRESULT WINAPI info_query(IGameSaveBlobInfo *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IGameSaveBlobInfo)) return E_NOINTERFACE;
    *out=iface;IGameSaveBlobInfo_AddRef(iface);return S_OK;
}
static ULONG WINAPI info_addref(IGameSaveBlobInfo *iface)
{return InterlockedIncrement(&from_info(iface)->ref);}
static ULONG WINAPI info_release(IGameSaveBlobInfo *iface)
{
    struct blob_info *info=from_info(iface);ULONG ref=InterlockedDecrement(&info->ref);
    if(!ref) {WindowsDeleteString(info->name);free(info);}return ref;
}
static HRESULT WINAPI info_iids(IGameSaveBlobInfo *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IGameSaveBlobInfo;*count=1;return S_OK;
}
static HRESULT WINAPI info_class(IGameSaveBlobInfo *iface,HSTRING *out)
{
    static const WCHAR name[]=L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfo";
    if(!out) return E_POINTER;return WindowsCreateString(name,ARRAY_SIZE(name)-1,out);
}
static HRESULT WINAPI info_trust(IGameSaveBlobInfo *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI info_name(IGameSaveBlobInfo *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsDuplicateString(from_info(iface)->name,out);}
static HRESULT WINAPI info_size(IGameSaveBlobInfo *iface,UINT32 *out)
{if(!out) return E_POINTER;*out=from_info(iface)->size;return S_OK;}
static const IGameSaveBlobInfoVtbl info_vtbl={info_query,info_addref,info_release,info_iids,
    info_class,info_trust,info_name,info_size};

HRESULT save_blob_info_create(const char *name,UINT32 size,IGameSaveBlobInfo **out)
{
    struct blob_info *info;
    WCHAR *wide;
    SIZE_T length;
    int count;
    HRESULT hr;
    *out=NULL;
    if(!name || !(length=strnlen(name,65537)) || length>65536 ||
       !(count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,NULL,0))) return E_INVALIDARG;
    if(!(info=calloc(1,sizeof(*info)))) return E_OUTOFMEMORY;
    if(!(wide=malloc(count*sizeof(*wide)))) {free(info);return E_OUTOFMEMORY;}
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,wide,count);
    hr=WindowsCreateString(wide,count,&info->name);free(wide);
    if(FAILED(hr)) {free(info);return hr;}
    info->iface.lpVtbl=&info_vtbl;info->ref=1;info->size=size;*out=&info->iface;return S_OK;
}
