/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

struct provider
{
    IGameSaveProvider iface;
    LONG ref;
    IUser *user;
    struct save_runtime runtime;
    void *handle;
};
static struct provider *from_provider(IGameSaveProvider *iface) {return CONTAINING_RECORD(iface,struct provider,iface);}
static HRESULT WINAPI provider_query(IGameSaveProvider *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IGameSaveProvider)) return E_NOINTERFACE;
    *out=iface;IGameSaveProvider_AddRef(iface);return S_OK;
}
static ULONG WINAPI provider_addref(IGameSaveProvider *iface) {return InterlockedIncrement(&from_provider(iface)->ref);}
static ULONG WINAPI provider_release(IGameSaveProvider *iface)
{
    struct provider *provider=from_provider(iface);
    ULONG ref=InterlockedDecrement(&provider->ref);
    if(!ref)
    {
        provider->runtime.api.close(provider->handle);save_runtime_close(&provider->runtime);
        IUser_Release(provider->user);free(provider);
    }
    return ref;
}
static HRESULT WINAPI provider_iids(IGameSaveProvider *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IGameSaveProvider;*count=1;return S_OK;
}
static HRESULT WINAPI provider_name(IGameSaveProvider *iface,HSTRING *out)
{
    static const WCHAR name[]=L"Windows.Gaming.XboxLive.Storage.GameSaveProvider";
    if(!out) return E_POINTER;return WindowsCreateString(name,ARRAY_SIZE(name)-1,out);
}
static HRESULT WINAPI provider_trust(IGameSaveProvider *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI provider_user(IGameSaveProvider *iface,IUser **out)
{if(!out) return E_POINTER;*out=from_provider(iface)->user;IUser_AddRef(*out);return S_OK;}
static HRESULT WINAPI provider_container(IGameSaveProvider *iface,HSTRING name,IGameSaveContainer **out)
{return save_container_create(iface,name,out);}
struct provider_task {struct provider *provider;char *name;BOOL quota;};
static void provider_task_destroy(void *arg)
{
    struct provider_task *task=arg;
    IGameSaveProvider_Release(&task->provider->iface);free(task->name);free(task);
}
static HRESULT provider_work(void *arg,struct save_value *out)
{
    struct provider_task *task=arg;
    struct provider *provider=task->provider;
    HRESULT hr;
    if(task->quota) return provider->runtime.api.quota(provider->handle,&out->i64);
    hr=provider->runtime.api.delete_container(provider->handle,task->name);
    return save_result_create(&IID_IGameSaveOperationResult,L"Windows.Gaming.XboxLive.Storage.GameSaveOperationResult",
                              hr,NULL,&out->object);
}
static HRESULT provider_task_create(IGameSaveProvider *iface,HSTRING name,BOOL quota,void **out)
{
    struct provider_task *task;
    const WCHAR *raw;
    UINT32 length;
    int count;
    if(!out) return E_POINTER;*out=NULL;
    if(!(task=calloc(1,sizeof(*task)))) return E_OUTOFMEMORY;
    task->provider=from_provider(iface);task->quota=quota;IGameSaveProvider_AddRef(iface);
    if(!quota)
    {
        raw=WindowsGetStringRawBuffer(name,&length);
        count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,NULL,0,NULL,NULL);
        if(!length || !count || wcslen(raw)!=length) {provider_task_destroy(task);return E_INVALIDARG;}
        if(!(task->name=calloc(count+1,1))) {provider_task_destroy(task);return E_OUTOFMEMORY;}
        WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,task->name,count,NULL,NULL);
    }
    return save_async_create(quota ? &IID_IAsyncOperation_INT64 : &IID_IAsyncOperation_GameSaveOperationResult,
        quota ? SAVE_INT64 : SAVE_OBJECT,provider_work,task,provider_task_destroy,out);
}
static HRESULT WINAPI provider_delete(IGameSaveProvider *iface,HSTRING name,IAsyncOperation_GameSaveOperationResult **out)
{return provider_task_create(iface,name,FALSE,(void **)out);}
static HRESULT WINAPI provider_query_all(IGameSaveProvider *iface,IGameSaveContainerInfoQuery **out)
{
    return save_container_query_create(iface,NULL,out);
}
static HRESULT WINAPI provider_query_name(IGameSaveProvider *iface,HSTRING prefix,IGameSaveContainerInfoQuery **out)
{
    return save_container_query_create(iface,prefix,out);
}
static HRESULT WINAPI provider_quota(IGameSaveProvider *iface,IAsyncOperation_INT64 **out)
{return provider_task_create(iface,NULL,TRUE,(void **)out);}
struct changed_names {void **items;UINT32 count;HRESULT error;};
static uint32_t __cdecl changed_name(const char *name,void *arg)
{
    struct changed_names *names=arg;
    WCHAR *wide;void **items;HSTRING text;
    SIZE_T length=strnlen(name,65537);
    int count;
    if(!length || length>65536 || !(count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,NULL,0)))
    {names->error=E_INVALIDARG;return FALSE;}
    if(!(wide=malloc(count*sizeof(*wide)))) {names->error=E_OUTOFMEMORY;return FALSE;}
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,wide,count);
    names->error=WindowsCreateString(wide,count,&text);free(wide);
    if(FAILED(names->error)) return FALSE;
    if(names->count==UINT32_MAX || (SIZE_T)names->count+1>SIZE_MAX/sizeof(*items) ||
       !(items=realloc(names->items,((SIZE_T)names->count+1)*sizeof(*items))))
    {WindowsDeleteString(text);names->error=E_OUTOFMEMORY;return FALSE;}
    names->items=items;names->items[names->count++]=text;return TRUE;
}
static HRESULT WINAPI provider_changed(IGameSaveProvider *iface,IVectorView_HSTRING **out)
{
    struct provider *provider=from_provider(iface);
    struct changed_names names={0};
    HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    hr=provider->runtime.api.changed(provider->handle,changed_name,&names);
    if(SUCCEEDED(hr)) hr=names.error;
    if(FAILED(hr)) {save_vector_clear(SAVE_STRING,names.items,names.count);return hr;}
    return save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,
                              names.items,names.count,(void **)out);
}
static const IGameSaveProviderVtbl provider_vtbl={provider_query,provider_addref,provider_release,provider_iids,
    provider_name,provider_trust,provider_user,provider_container,provider_delete,provider_query_all,
    provider_query_name,provider_quota,provider_changed};
struct open_task {IUser *user;char scid[37];};
static void open_destroy(void *arg)
{struct open_task *task=arg;IUser_Release(task->user);free(task);}
static HRESULT open_work(void *arg,struct save_value *out)
{
    struct open_task *task=arg;
    struct provider *provider;
    HRESULT hr;
    if(!(provider=calloc(1,sizeof(*provider)))) return E_OUTOFMEMORY;
    provider->iface.lpVtbl=&provider_vtbl;provider->ref=1;
    hr=save_runtime_open(&provider->runtime);
    if(FAILED(hr)) {free(provider);return hr;}
    hr=provider->runtime.api.open(task->scid,&provider->handle);
    if(SUCCEEDED(hr) && !provider->handle) hr=E_UNEXPECTED;
    if(FAILED(hr))
    {
        if(provider->handle) provider->runtime.api.close(provider->handle);
        save_runtime_close(&provider->runtime);free(provider);
        return save_result_create(&IID_IGameSaveProviderGetResult,L"Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult",
                                  hr,NULL,&out->object);
    }
    provider->user=task->user;IUser_AddRef(provider->user);
    hr=save_result_create(&IID_IGameSaveProviderGetResult,L"Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult",
                          S_OK,(IInspectable *)&provider->iface,&out->object);
    IGameSaveProvider_Release(&provider->iface);return hr;
}
static HRESULT local_user(IUser *requested,IUser **out)
{
    TOKEN_USER *token_user=NULL;
    IUserStatics *factory=NULL;
    HSTRING name=NULL,id=NULL,actual=NULL;
    WCHAR *sid=NULL;
    HANDLE token;
    DWORD size=0;
    INT32 order;
    HRESULT hr;
    *out=NULL;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return HRESULT_FROM_WIN32(GetLastError());
    GetTokenInformation(token,TokenUser,NULL,0,&size);
    if(!(token_user=malloc(size))) {CloseHandle(token);return E_OUTOFMEMORY;}
    if(!GetTokenInformation(token,TokenUser,token_user,size,&size) || !ConvertSidToStringSidW(token_user->User.Sid,&sid))
    {hr=HRESULT_FROM_WIN32(GetLastError());goto done;}
    if(FAILED(hr=WindowsCreateString(sid,wcslen(sid),&id))) goto done;
    if(requested)
    {
        if(FAILED(hr=IUser_get_NonRoamableId(requested,&actual))) goto done;
        if(FAILED(hr=WindowsCompareStringOrdinal(id,actual,&order))) goto done;
        if(order) {hr=E_ACCESSDENIED;goto done;}
        *out=requested;IUser_AddRef(requested);
    }
    else
    {
        if(FAILED(hr=WindowsCreateString(L"Windows.System.User",19,&name)) ||
           FAILED(hr=RoGetActivationFactory(name,&IID_IUserStatics,(void **)&factory)) ||
           FAILED(hr=IUserStatics_GetFromId(factory,id,out))) goto done;
        if(!*out) hr=E_ACCESSDENIED;
    }
done:
    if(factory) IUserStatics_Release(factory);
    WindowsDeleteString(name);WindowsDeleteString(id);WindowsDeleteString(actual);
    LocalFree(sid);free(token_user);CloseHandle(token);return hr;
}
HRESULT save_provider_create_async(IUser *user,HSTRING scid,BOOL on_demand,IAsyncOperation_GameSaveProviderGetResult **out)
{
    struct open_task *task;
    const WCHAR *raw;
    UINT32 length,i;
    HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    raw=WindowsGetStringRawBuffer(scid,&length);
    if(length!=36) return E_INVALIDARG;
    if(!(task=calloc(1,sizeof(*task)))) return E_OUTOFMEMORY;
    for(i=0;i<36;++i)
    {
        if((i==8 || i==13 || i==18 || i==23) ? raw[i]!='-' :
            !((raw[i]>='0' && raw[i]<='9') || (raw[i]>='a' && raw[i]<='f') || (raw[i]>='A' && raw[i]<='F')))
        {free(task);return E_INVALIDARG;}
        task->scid[i]=raw[i];
    }
    if(FAILED(hr=local_user(user,&task->user))) {free(task);return hr;}
    /* The shared save engine currently synchronizes the full listing for both
     * entry points; returned data is backed by that actual synchronization. */
    return save_async_create(&IID_IAsyncOperation_GameSaveProviderGetResult,SAVE_OBJECT,open_work,task,open_destroy,(void **)out);
}
const NexusLegacyGameSaveApiV1 *save_provider_api(IGameSaveProvider *iface) {return &from_provider(iface)->runtime.api;}
void *save_provider_handle(IGameSaveProvider *iface) {return from_provider(iface)->handle;}
