/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

struct container_info
{
    IGameSaveContainerInfo iface;
    LONG ref;
    HSTRING name;
    UINT64 size;
    HSTRING display;
    DateTime modified;
    boolean needs_sync;
};

static struct container_info *from_info(IGameSaveContainerInfo *iface)
{return CONTAINING_RECORD(iface,struct container_info,iface);}
static HRESULT WINAPI info_query(IGameSaveContainerInfo *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IGameSaveContainerInfo)) return E_NOINTERFACE;
    *out=iface;IGameSaveContainerInfo_AddRef(iface);return S_OK;
}
static ULONG WINAPI info_addref(IGameSaveContainerInfo *iface)
{return InterlockedIncrement(&from_info(iface)->ref);}
static ULONG WINAPI info_release(IGameSaveContainerInfo *iface)
{
    struct container_info *info=from_info(iface);ULONG ref=InterlockedDecrement(&info->ref);
    if(!ref) {WindowsDeleteString(info->name);WindowsDeleteString(info->display);free(info);}return ref;
}
static HRESULT WINAPI info_iids(IGameSaveContainerInfo *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IGameSaveContainerInfo;*count=1;return S_OK;
}
static HRESULT WINAPI info_class(IGameSaveContainerInfo *iface,HSTRING *out)
{
    static const WCHAR name[]=L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfo";
    if(!out) return E_POINTER;return WindowsCreateString(name,ARRAY_SIZE(name)-1,out);
}
static HRESULT WINAPI info_trust(IGameSaveContainerInfo *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI info_name(IGameSaveContainerInfo *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsDuplicateString(from_info(iface)->name,out);}
static HRESULT WINAPI info_size(IGameSaveContainerInfo *iface,UINT64 *out)
{if(!out) return E_POINTER;*out=from_info(iface)->size;return S_OK;}
static HRESULT WINAPI info_display(IGameSaveContainerInfo *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsDuplicateString(from_info(iface)->display,out);}
static HRESULT WINAPI info_modified(IGameSaveContainerInfo *iface,DateTime *out)
{if(!out) return E_POINTER;*out=from_info(iface)->modified;return S_OK;}
static HRESULT WINAPI info_sync(IGameSaveContainerInfo *iface,boolean *out)
{if(!out) return E_POINTER;*out=from_info(iface)->needs_sync;return S_OK;}
static const IGameSaveContainerInfoVtbl info_vtbl={info_query,info_addref,info_release,info_iids,
    info_class,info_trust,info_name,info_size,info_display,info_modified,info_sync};

HRESULT save_container_info_create(const char *name,const char *display,UINT64 size,INT64 modified,UINT32 needs_sync,IGameSaveContainerInfo **out)
{
    struct container_info *info;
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
    /* XGameSave timestamps are Unix seconds; WinRT DateTime uses 100 ns since 1601. */
    if(modified < -11644473600LL || modified > INT64_MAX / 10000000LL - 11644473600LL)
    {WindowsDeleteString(info->name);free(info);return E_INVALIDARG;}
    length=display ? strnlen(display,65537) : 0;
    if(length>65536 || (length && !(count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,display,length,NULL,0))))
    {WindowsDeleteString(info->name);free(info);return E_INVALIDARG;}
    if(length)
    {
        if(!(wide=malloc(count*sizeof(*wide)))) {WindowsDeleteString(info->name);free(info);return E_OUTOFMEMORY;}
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,display,length,wide,count);
        hr=WindowsCreateString(wide,count,&info->display);free(wide);
        if(FAILED(hr)) {WindowsDeleteString(info->name);free(info);return hr;}
    }
    info->iface.lpVtbl=&info_vtbl;info->ref=1;info->size=size;
    info->modified.UniversalTime=(modified+11644473600LL)*10000000LL;
    info->needs_sync=!!needs_sync;*out=&info->iface;return S_OK;
}
