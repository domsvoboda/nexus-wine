/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Both WinRT query interfaces have the same ABI. Keep enumeration, paging,
 * error projection and ownership shared, with metadata-specific visitors. */
#include "private.h"
struct save_query;
struct query_vtbl
{
    HRESULT (WINAPI *query)(struct save_query *,REFIID,void **);
    ULONG (WINAPI *addref)(struct save_query *);
    ULONG (WINAPI *release)(struct save_query *);
    HRESULT (WINAPI *iids)(struct save_query *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct save_query *,HSTRING *);
    HRESULT (WINAPI *trust)(struct save_query *,TrustLevel *);
    HRESULT (WINAPI *all)(struct save_query *,void **);
    HRESULT (WINAPI *page)(struct save_query *,UINT32,UINT32,void **);
    HRESULT (WINAPI *count)(struct save_query *,IAsyncOperation_UINT32 **);
};
struct save_query
{
    const struct query_vtbl *lpVtbl;
    LONG ref;
    IInspectable *owner;
    BOOL containers;
    char *prefix;
};
static HRESULT WINAPI query_query(struct save_query *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,iface->containers ? &IID_IGameSaveContainerInfoQuery : &IID_IGameSaveBlobInfoQuery)) return E_NOINTERFACE;
    *out=iface;InterlockedIncrement(&iface->ref);return S_OK;
}
static ULONG WINAPI query_addref(struct save_query *iface)
{return InterlockedIncrement(&iface->ref);}
static ULONG WINAPI query_release(struct save_query *iface)
{
    struct save_query *query=iface;ULONG ref=InterlockedDecrement(&query->ref);
    if(!ref) {IInspectable_Release(query->owner);free(query->prefix);free(query);}return ref;
}
static HRESULT WINAPI query_iids(struct save_query *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=iface->containers ? IID_IGameSaveContainerInfoQuery : IID_IGameSaveBlobInfoQuery;*count=1;return S_OK;
}
static HRESULT WINAPI query_class(struct save_query *iface,HSTRING *out)
{
    const WCHAR *name=iface->containers ? L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfoQuery" :
        L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfoQuery";
    if(!out) return E_POINTER;return WindowsCreateString(name,wcslen(name),out);
}
static HRESULT WINAPI query_trust(struct save_query *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}

struct query_task {struct save_query *query;UINT32 start,maximum;BOOL count_only;};
struct query_collection {struct query_task *task;void **items;UINT32 count,seen;HRESULT error;};
static BOOL collect_slot(struct query_collection *collection)
{
    struct query_task *task=collection->task;
    void **items;
    if(collection->seen==UINT32_MAX) {collection->error=E_OUTOFMEMORY;return FALSE;}
    ++collection->seen;
    if(task->count_only || collection->seen-1<task->start || collection->count>=task->maximum) return FALSE;
    if((SIZE_T)collection->count+1>SIZE_MAX/sizeof(*items) ||
       !(items=realloc(collection->items,((SIZE_T)collection->count+1)*sizeof(*items))))
    {collection->error=E_OUTOFMEMORY;return FALSE;}
    collection->items=items;return TRUE;
}
static uint32_t __cdecl collect_blob(const char *name,uint32_t size,void *arg)
{
    struct query_collection *collection=arg;
    IGameSaveBlobInfo *info;
    if(!collect_slot(collection)) return SUCCEEDED(collection->error);
    collection->error=save_blob_info_create(name,size,&info);
    if(SUCCEEDED(collection->error)) collection->items[collection->count++]=info;
    return SUCCEEDED(collection->error);
}
static uint32_t __cdecl collect_container(const char *name,const char *display,uint64_t size,int64_t modified,uint32_t sync,void *arg)
{
    struct query_collection *collection=arg;
    IGameSaveContainerInfo *info;
    if(!collect_slot(collection)) return SUCCEEDED(collection->error);
    collection->error=save_container_info_create(name,display,size,modified,sync,&info);
    if(SUCCEEDED(collection->error)) collection->items[collection->count++]=info;
    return SUCCEEDED(collection->error);
}
static void query_task_destroy(void *arg)
{
    struct query_task *task=arg;query_release(task->query);free(task);
}
static HRESULT query_work(void *arg,struct save_value *out)
{
    struct query_task *task=arg;
    struct save_query *query=task->query;
    const NexusLegacyGameSaveApiV1 *api=query->containers ? save_provider_api((IGameSaveProvider *)query->owner) :
        save_container_api((IGameSaveContainer *)query->owner);
    struct query_collection collection={.task=task};
    IInspectable *view=NULL;
    HRESULT hr,projected;
    if(query->containers)
        hr=api->containers ? api->containers(save_provider_handle((IGameSaveProvider *)query->owner),query->prefix,collect_container,&collection) : E_NOTIMPL;
    else
        hr=api->blobs ? api->blobs(save_container_handle((IGameSaveContainer *)query->owner),query->prefix,collect_blob,&collection) : E_NOTIMPL;
    if(SUCCEEDED(hr)) hr=collection.error;
    if(task->count_only) {out->u32=collection.seen;return hr;}
    if(SUCCEEDED(hr))
    {
        hr=save_vector_create(SAVE_INSPECTABLE,(query->containers ? &IID_IVectorView_GameSaveContainerInfo : &IID_IVectorView_GameSaveBlobInfo),(query->containers ? &IID_IIterable_GameSaveContainerInfo : &IID_IIterable_GameSaveBlobInfo),
                (query->containers ? &IID_IIterator_GameSaveContainerInfo : &IID_IIterator_GameSaveBlobInfo),collection.items,collection.count,(void **)&view);
        collection.items=NULL;collection.count=0;
    }
    projected=save_result_create((query->containers ? &IID_IGameSaveContainerInfoGetResult : &IID_IGameSaveBlobInfoGetResult),
            query->containers ? L"Windows.Gaming.XboxLive.Storage.GameSaveContainerInfoGetResult" :
            L"Windows.Gaming.XboxLive.Storage.GameSaveBlobInfoGetResult",hr,(IInspectable *)view,&out->object);
    if(view) IInspectable_Release(view);
    save_vector_clear(SAVE_INSPECTABLE,collection.items,collection.count);return projected;
}
static HRESULT query_start(struct save_query *iface,UINT32 start,UINT32 maximum,BOOL count,void **out)
{
    struct query_task *task;
    if(!out) return E_POINTER;*out=NULL;
    if(!(task=calloc(1,sizeof(*task)))) return E_OUTOFMEMORY;
    task->query=iface;query_addref(iface);
    task->start=start;task->maximum=maximum;task->count_only=count;
    return save_async_create(count ? &IID_IAsyncOperation_UINT32 : (iface->containers ? &IID_IAsyncOperation_GameSaveContainerInfoGetResult : &IID_IAsyncOperation_GameSaveBlobInfoGetResult),
            count ? SAVE_UINT32 : SAVE_OBJECT,query_work,task,query_task_destroy,out);
}
static HRESULT WINAPI query_all(struct save_query *iface,void **out)
{return query_start(iface,0,UINT32_MAX,FALSE,(void **)out);}
static HRESULT WINAPI query_page(struct save_query *iface,UINT32 start,UINT32 maximum,void **out)
{return query_start(iface,start,maximum,FALSE,(void **)out);}
static HRESULT WINAPI query_count(struct save_query *iface,IAsyncOperation_UINT32 **out)
{return query_start(iface,0,0,TRUE,(void **)out);}
static const struct query_vtbl query_vtbl={query_query,query_addref,query_release,query_iids,
    query_class,query_trust,query_all,query_page,query_count};

static HRESULT query_create(IInspectable *owner,BOOL containers,HSTRING prefix,void **out)
{
    struct save_query *query;
    const WCHAR *raw;
    UINT32 length;
    int count=0;
    if(!out) return E_POINTER;*out=NULL;
    raw=WindowsGetStringRawBuffer(prefix,&length);
    if(wcslen(raw)!=length || (length && !(count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,NULL,0,NULL,NULL))))
        return E_INVALIDARG;
    if(!(query=calloc(1,sizeof(*query)))) return E_OUTOFMEMORY;
    if(!(query->prefix=calloc((SIZE_T)count+1,1))) {free(query);return E_OUTOFMEMORY;}
    if(count) WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,query->prefix,count,NULL,NULL);
    query->lpVtbl=&query_vtbl;query->ref=1;query->containers=containers;
    query->owner=owner;IInspectable_AddRef(owner);*out=query;return S_OK;
}

HRESULT save_blob_query_create(IGameSaveContainer *container,HSTRING prefix,IGameSaveBlobInfoQuery **out)
{return query_create((IInspectable *)container,FALSE,prefix,(void **)out);}
HRESULT save_container_query_create(IGameSaveProvider *provider,HSTRING prefix,IGameSaveContainerInfoQuery **out)
{return query_create((IInspectable *)provider,TRUE,prefix,(void **)out);}
