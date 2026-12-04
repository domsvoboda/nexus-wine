/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(gamesave);

struct update_blob {char *name;BYTE *bytes;UINT32 size;BOOL remove;};
struct update_task
{
    IGameSaveContainer *container;
    char *display;
    struct update_blob *blobs;
    UINT32 count,total_size;
};
static void update_destroy(void *arg)
{
    struct update_task *task=arg;
    UINT32 i;
    for(i=0;i<task->count;++i) {free(task->blobs[i].name);free(task->blobs[i].bytes);}
    free(task->blobs);free(task->display);
    IGameSaveContainer_Release(task->container);free(task);
}
static HRESULT string_to_utf8(HSTRING value,UINT32 maximum,BOOL allow_empty,char **out)
{
    const WCHAR *raw;
    UINT32 length;
    int size;
    *out=NULL;raw=WindowsGetStringRawBuffer(value,&length);
    if(length>maximum || (!length && !allow_empty) || wcslen(raw)!=length) return E_INVALIDARG;
    if(!length) return (*out=calloc(1,1)) ? S_OK : E_OUTOFMEMORY;
    if(!(size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,NULL,0,NULL,NULL))) return E_INVALIDARG;
    if(!(*out=calloc(size+1,1))) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,*out,size,NULL,NULL);return S_OK;
}
/* Transfers the blob's name and bytes only after allocation succeeds. */
static HRESULT append_blob(struct update_task *task,struct update_blob *blob)
{
    struct update_blob *blobs;
    if(task->count==UINT32_MAX || (SIZE_T)task->count+1>SIZE_MAX/sizeof(*blobs) ||
       !(blobs=realloc(task->blobs,((SIZE_T)task->count+1)*sizeof(*blobs)))) return E_OUTOFMEMORY;
    task->blobs=blobs;task->blobs[task->count++]=*blob;task->total_size+=blob->size;
    memset(blob,0,sizeof(*blob));return S_OK;
}
static HRESULT snapshot_updates(IMapView_HSTRING_IBuffer *source,struct update_task *task)
{
    IIterable_IKeyValuePair_HSTRING_IBuffer *iterable;
    IIterator_IKeyValuePair_HSTRING_IBuffer *iterator;
    IKeyValuePair_HSTRING_IBuffer *pair=NULL;
    IBuffer *buffer=NULL;
    IBufferByteAccess *access=NULL;
    HSTRING name=NULL;
    struct update_blob blob={0};
    BYTE *bytes;
    UINT32 i;
    boolean current;
    HRESULT hr;
    if(!source) return S_OK;
    hr=IMapView_HSTRING_IBuffer_QueryInterface(source,&IID_IIterable_IKeyValuePair_HSTRING_IBuffer,(void **)&iterable);
    if(FAILED(hr)) return hr;
    hr=IIterable_IKeyValuePair_HSTRING_IBuffer_First(iterable,&iterator);
    IIterable_IKeyValuePair_HSTRING_IBuffer_Release(iterable);
    if(FAILED(hr)) return hr;
    hr=IIterator_IKeyValuePair_HSTRING_IBuffer_get_HasCurrent(iterator,&current);
    while(SUCCEEDED(hr) && current)
    {
        if(FAILED(hr=IIterator_IKeyValuePair_HSTRING_IBuffer_get_Current(iterator,&pair)) ||
           FAILED(hr=IKeyValuePair_HSTRING_IBuffer_get_Key(pair,&name)) ||
           FAILED(hr=string_to_utf8(name,63,FALSE,&blob.name)) ||
           FAILED(hr=IKeyValuePair_HSTRING_IBuffer_get_Value(pair,&buffer))) break;
        if(!buffer) {hr=E_INVALIDARG;break;}
        if(FAILED(hr=IBuffer_get_Length(buffer,&blob.size)) ||
           FAILED(hr=IBuffer_QueryInterface(buffer,&IID_IBufferByteAccess,(void **)&access)) ||
           FAILED(hr=IBufferByteAccess_Buffer(access,&bytes))) break;
        if(blob.size>16*1024*1024-task->total_size) {hr=E_INVALIDARG;break;}
        for(i=0;i<task->count;++i) if(!strcmp(task->blobs[i].name,blob.name)) break;
        if(i<task->count) {hr=E_INVALIDARG;break;}
        if(blob.size && !bytes) {hr=E_UNEXPECTED;break;}
        if(!(blob.bytes=malloc(blob.size ? blob.size : 1))) {hr=E_OUTOFMEMORY;break;}
        if(blob.size) memcpy(blob.bytes,bytes,blob.size);
        if(FAILED(hr=append_blob(task,&blob))) break;
        IBufferByteAccess_Release(access);access=NULL;IBuffer_Release(buffer);buffer=NULL;
        WindowsDeleteString(name);name=NULL;IKeyValuePair_HSTRING_IBuffer_Release(pair);pair=NULL;
        hr=IIterator_IKeyValuePair_HSTRING_IBuffer_MoveNext(iterator,&current);
    }
    free(blob.name);free(blob.bytes);WindowsDeleteString(name);
    if(access) IBufferByteAccess_Release(access);
    if(buffer) IBuffer_Release(buffer);
    if(pair) IKeyValuePair_HSTRING_IBuffer_Release(pair);
    IIterator_IKeyValuePair_HSTRING_IBuffer_Release(iterator);return hr;
}
static HRESULT snapshot_deletes(IIterable_HSTRING *source,struct update_task *task)
{
    IIterator_HSTRING *iterator;
    HSTRING name=NULL;
    struct update_blob blob={0};
    boolean current;
    UINT32 i;
    HRESULT hr;
    if(!source) return S_OK;
    if(FAILED(hr=IIterable_HSTRING_First(source,&iterator))) return hr;
    hr=IIterator_HSTRING_get_HasCurrent(iterator,&current);
    while(SUCCEEDED(hr) && current)
    {
        if(FAILED(hr=IIterator_HSTRING_get_Current(iterator,&name)) ||
           FAILED(hr=string_to_utf8(name,63,FALSE,&blob.name))) break;
        for(i=0;i<task->count;++i) if(!strcmp(task->blobs[i].name,blob.name)) break;
        if(i<task->count)
        {
            if(!task->blobs[i].remove) {hr=E_INVALIDARG;break;}
            free(blob.name);blob.name=NULL;WindowsDeleteString(name);name=NULL;
            hr=IIterator_HSTRING_MoveNext(iterator,&current);continue;
        }
        blob.remove=TRUE;
        if(FAILED(hr=append_blob(task,&blob))) break;
        WindowsDeleteString(name);name=NULL;
        hr=IIterator_HSTRING_MoveNext(iterator,&current);
    }
    free(blob.name);WindowsDeleteString(name);IIterator_HSTRING_Release(iterator);return hr;
}
static HRESULT update_work(void *arg,struct save_value *out)
{
    struct update_task *task=arg;
    const NexusLegacyGameSaveApiV1 *api=save_container_api(task->container);
    void *update=NULL;
    UINT32 i;
    HRESULT hr;
    hr=api->update(save_container_handle(task->container),task->display,&update);
    if(SUCCEEDED(hr) && !update) hr=E_UNEXPECTED;
    for(i=0;SUCCEEDED(hr) && i<task->count;++i)
        hr=task->blobs[i].remove ? api->remove(update,task->blobs[i].name) :
            api->write(update,task->blobs[i].name,task->blobs[i].bytes,task->blobs[i].size);
    if(SUCCEEDED(hr)) hr=api->submit(update);
    if(update) api->close_update(update);
    TRACE("submitted %u changes (%u bytes), result %#lx.\n",task->count,task->total_size,hr);
    return save_result_create(&IID_IGameSaveOperationResult,L"Windows.Gaming.XboxLive.Storage.GameSaveOperationResult",
                              hr,NULL,&out->object);
}
HRESULT save_container_submit(IGameSaveContainer *container,IMapView_HSTRING_IBuffer *updates,
                              IIterable_HSTRING *deletes,HSTRING display,IAsyncOperation_GameSaveOperationResult **out)
{
    struct update_task *task;
    HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    if(!(task=calloc(1,sizeof(*task)))) return E_OUTOFMEMORY;
    task->container=container;IGameSaveContainer_AddRef(container);
    hr=string_to_utf8(display,127,TRUE,&task->display);
    if(SUCCEEDED(hr)) hr=snapshot_updates(updates,task);
    if(SUCCEEDED(hr)) hr=snapshot_deletes(deletes,task);
    TRACE("snapshot %u changes (%u bytes), result %#lx.\n",task->count,task->total_size,hr);
    if(FAILED(hr)) {update_destroy(task);return hr;}
    return save_async_create(&IID_IAsyncOperation_GameSaveOperationResult,SAVE_OBJECT,update_work,task,update_destroy,(void **)out);
}
