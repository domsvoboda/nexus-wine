/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
struct read_task {IGameSaveContainer *container;char **names;UINT32 count;};
static void read_destroy(void *arg)
{
    struct read_task *task=arg;UINT32 i;
    for(i=0;i<task->count;++i) free(task->names[i]);free(task->names);
    IGameSaveContainer_Release(task->container);free(task);
}
static HRESULT snapshot_names(IIterable_HSTRING *source,struct read_task *task)
{
    IIterator_HSTRING *iterator;
    HSTRING name=NULL;
    const WCHAR *raw;
    UINT32 length,i;
    boolean current;
    char *utf8=NULL,**names;
    int count;
    HRESULT hr;
    if(!source) return E_INVALIDARG;
    if(FAILED(hr=IIterable_HSTRING_First(source,&iterator))) return hr;
    hr=IIterator_HSTRING_get_HasCurrent(iterator,&current);
    while(SUCCEEDED(hr) && current)
    {
        if(FAILED(hr=IIterator_HSTRING_get_Current(iterator,&name))) break;
        raw=WindowsGetStringRawBuffer(name,&length);
        if(!length || wcslen(raw)!=length || !(count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,NULL,0,NULL,NULL)))
        {hr=E_INVALIDARG;break;}
        if(!(utf8=calloc(count+1,1))) {hr=E_OUTOFMEMORY;break;}
        WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,length,utf8,count,NULL,NULL);
        WindowsDeleteString(name);name=NULL;
        for(i=0;i<task->count;++i) if(!strcmp(task->names[i],utf8)) break;
        if(i==task->count)
        {
            if(task->count==UINT32_MAX || (SIZE_T)task->count+1>SIZE_MAX/sizeof(*names) ||
               !(names=realloc(task->names,((SIZE_T)task->count+1)*sizeof(*names)))) {hr=E_OUTOFMEMORY;break;}
            task->names=names;task->names[task->count++]=utf8;utf8=NULL;
        }
        free(utf8);utf8=NULL;
        hr=IIterator_HSTRING_MoveNext(iterator,&current);
    }
    WindowsDeleteString(name);free(utf8);IIterator_HSTRING_Release(iterator);return hr;
}
struct read_buffers {HSTRING *keys;IBuffer **buffers;UINT32 count,capacity;HRESULT error;IBufferFactory *factory;};
static uint32_t __cdecl collect_blob(const char *name,const void *data,uint32_t size,void *arg)
{
    struct read_buffers *result=arg;
    IBuffer *buffer=NULL;
    IBufferByteAccess *access=NULL;
    HSTRING key=NULL;
    WCHAR *wide=NULL;
    BYTE *bytes;
    SIZE_T length;
    int count;
    HRESULT hr=E_UNEXPECTED;
    if(!name || (size && !data) || result->count>=result->capacity) goto done;
    length=strnlen(name,65537);
    if(!length || length>65536 || !(count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,NULL,0)))
    {hr=E_INVALIDARG;goto done;}
    if(!(wide=malloc(count*sizeof(*wide)))) {hr=E_OUTOFMEMORY;goto done;}
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,length,wide,count);
    if(FAILED(hr=WindowsCreateString(wide,count,&key)) ||
       FAILED(hr=IBufferFactory_Create(result->factory,size,&buffer)) ||
       FAILED(hr=IBuffer_put_Length(buffer,size)) ||
       FAILED(hr=IBuffer_QueryInterface(buffer,&IID_IBufferByteAccess,(void **)&access)) ||
       FAILED(hr=IBufferByteAccess_Buffer(access,&bytes))) goto done;
    if(size && !bytes) {hr=E_UNEXPECTED;goto done;}
    if(size) memcpy(bytes,data,size);
    result->keys[result->count]=key;key=NULL;result->buffers[result->count++]=buffer;buffer=NULL;
 done:
    if(access) IBufferByteAccess_Release(access);
    if(buffer) IBuffer_Release(buffer);WindowsDeleteString(key);free(wide);
    result->error=hr;return SUCCEEDED(hr);
}
static HRESULT read_work(void *arg,struct save_value *out)
{
    struct read_task *task=arg;
    struct read_buffers result={0};
    const NexusLegacyGameSaveApiV1 *api=save_container_api(task->container);
    IMapView_HSTRING_IBuffer *map=NULL;
    HSTRING name=NULL;
    UINT32 i;
    HRESULT hr=S_OK,projected;
    result.capacity=task->count;
    if(task->count)
    {
        if(!(result.keys=calloc(task->count,sizeof(*result.keys))) ||
           !(result.buffers=calloc(task->count,sizeof(*result.buffers)))) {hr=E_OUTOFMEMORY;goto done;}
        hr=WindowsCreateString(L"Windows.Storage.Streams.Buffer",30,&name);
        if(SUCCEEDED(hr)) hr=RoGetActivationFactory(name,&IID_IBufferFactory,(void **)&result.factory);
        if(FAILED(hr)) goto done;
    }
    hr=api->read_many(save_container_handle(task->container),(const char *const *)task->names,task->count,collect_blob,&result);
    if(SUCCEEDED(hr)) hr=result.error;
    if(SUCCEEDED(hr) && result.count!=task->count) hr=E_UNEXPECTED;
    if(SUCCEEDED(hr)) hr=save_blob_map_create(result.keys,result.buffers,result.count,&map);
 done:
    projected=save_result_create(&IID_IGameSaveBlobGetResult,L"Windows.Gaming.XboxLive.Storage.GameSaveBlobGetResult",
                                 hr,(IInspectable *)map,&out->object);
    if(map) IMapView_HSTRING_IBuffer_Release(map);
    if(result.factory) IBufferFactory_Release(result.factory);WindowsDeleteString(name);
    for(i=0;i<result.count;++i) {WindowsDeleteString(result.keys[i]);IBuffer_Release(result.buffers[i]);}
    free(result.keys);free(result.buffers);return projected;
}
HRESULT save_container_get(IGameSaveContainer *container,IIterable_HSTRING *names,IAsyncOperation_GameSaveBlobGetResult **out)
{
    struct read_task *task;HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    if(!(task=calloc(1,sizeof(*task)))) return E_OUTOFMEMORY;
    task->container=container;IGameSaveContainer_AddRef(container);
    if(FAILED(hr=snapshot_names(names,task))) {read_destroy(task);return hr;}
    return save_async_create(&IID_IAsyncOperation_GameSaveBlobGetResult,SAVE_OBJECT,read_work,task,read_destroy,(void **)out);
}

struct buffer_read
{
    char *name;
    IBuffer *buffer;
    IBufferByteAccess *access;
    BYTE *destination, *data;
    UINT32 size;
    BOOL received;
};

struct buffer_read_task
{
    IGameSaveContainer *container;
    struct buffer_read *blobs;
    UINT32 count;
    HRESULT error;
};

static void buffer_read_destroy(void *arg)
{
    struct buffer_read_task *task = arg;
    UINT32 i;

    for (i = 0; i < task->count; ++i)
    {
        struct buffer_read *blob = &task->blobs[i];
        free(blob->name);
        free(blob->data);
        if (blob->access) IBufferByteAccess_Release(blob->access);
        IBuffer_Release(blob->buffer);
    }
    free(task->blobs);
    IGameSaveContainer_Release(task->container);
    free(task);
}

static HRESULT snapshot_read_buffers(IMapView_HSTRING_IBuffer *source, struct buffer_read_task *task)
{
    IIterable_IKeyValuePair_HSTRING_IBuffer *iterable;
    IIterator_IKeyValuePair_HSTRING_IBuffer *iterator;
    IKeyValuePair_HSTRING_IBuffer *pair = NULL;
    IBuffer *buffer = NULL;
    HSTRING name = NULL;
    const WCHAR *raw;
    struct buffer_read *blobs;
    char *utf8 = NULL;
    UINT32 length, i;
    boolean current;
    int size;
    HRESULT hr;

    if (!source) return E_INVALIDARG;
    hr = IMapView_HSTRING_IBuffer_QueryInterface(source, &IID_IIterable_IKeyValuePair_HSTRING_IBuffer,
                                               (void **)&iterable);
    if (FAILED(hr)) return hr;
    hr = IIterable_IKeyValuePair_HSTRING_IBuffer_First(iterable, &iterator);
    IIterable_IKeyValuePair_HSTRING_IBuffer_Release(iterable);
    if (FAILED(hr)) return hr;
    hr = IIterator_IKeyValuePair_HSTRING_IBuffer_get_HasCurrent(iterator, &current);
    while (SUCCEEDED(hr) && current)
    {
        if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_IBuffer_get_Current(iterator, &pair)) ||
            FAILED(hr = IKeyValuePair_HSTRING_IBuffer_get_Key(pair, &name)) ||
            FAILED(hr = IKeyValuePair_HSTRING_IBuffer_get_Value(pair, &buffer))) break;
        raw = WindowsGetStringRawBuffer(name, &length);
        if (!buffer || !length || wcslen(raw) != length ||
            !(size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, raw, length, NULL, 0, NULL, NULL)))
        { hr = E_INVALIDARG; break; }
        if (!(utf8 = calloc(size + 1, 1))) { hr = E_OUTOFMEMORY; break; }
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, raw, length, utf8, size, NULL, NULL);
        for (i = 0; i < task->count; ++i) if (!strcmp(task->blobs[i].name, utf8)) break;
        if (i != task->count) { hr = E_INVALIDARG; break; }
        if (task->count == UINT32_MAX || (SIZE_T)task->count + 1 > SIZE_MAX / sizeof(*blobs) ||
            !(blobs = realloc(task->blobs, ((SIZE_T)task->count + 1) * sizeof(*blobs))))
        { hr = E_OUTOFMEMORY; break; }
        task->blobs = blobs;
        memset(&blobs[task->count], 0, sizeof(*blobs));
        blobs[task->count].name = utf8; utf8 = NULL;
        blobs[task->count++].buffer = buffer; buffer = NULL;
        WindowsDeleteString(name); name = NULL;
        IKeyValuePair_HSTRING_IBuffer_Release(pair); pair = NULL;
        hr = IIterator_IKeyValuePair_HSTRING_IBuffer_MoveNext(iterator, &current);
    }
    free(utf8);
    WindowsDeleteString(name);
    if (buffer) IBuffer_Release(buffer);
    if (pair) IKeyValuePair_HSTRING_IBuffer_Release(pair);
    IIterator_IKeyValuePair_HSTRING_IBuffer_Release(iterator);
    return hr;
}

static uint32_t __cdecl collect_read_buffer(const char *name, const void *data, uint32_t size, void *arg)
{
    struct buffer_read_task *task = arg;
    struct buffer_read *blob;
    UINT32 i, capacity;
    HRESULT hr = E_UNEXPECTED;

    if (!name || (size && !data)) goto failed;
    for (i = 0; i < task->count; ++i) if (!strcmp(task->blobs[i].name, name)) break;
    if (i == task->count || task->blobs[i].received) goto failed;
    blob = &task->blobs[i];
    if (FAILED(hr = IBuffer_get_Capacity(blob->buffer, &capacity))) goto failed;
    if (size > capacity) { hr = GameSaveErrorStatus_ProvidedBufferTooSmall; goto failed; }
    if (FAILED(hr = IBuffer_QueryInterface(blob->buffer, &IID_IBufferByteAccess, (void **)&blob->access)) ||
        FAILED(hr = IBufferByteAccess_Buffer(blob->access, &blob->destination))) goto failed;
    if (size && !blob->destination) { hr = E_UNEXPECTED; goto failed; }
    if (size && !(blob->data = malloc(size))) { hr = E_OUTOFMEMORY; goto failed; }
    if (size) memcpy(blob->data, data, size);
    blob->size = size;
    blob->received = TRUE;
    return TRUE;
failed:
    task->error = hr;
    return FALSE;
}

static HRESULT buffer_read_work(void *arg, struct save_value *out)
{
    struct buffer_read_task *task = arg;
    const NexusLegacyGameSaveApiV1 *api = save_container_api(task->container);
    const char **names = NULL;
    UINT32 i;
    HRESULT hr = S_OK;

    if (task->count && !(names = calloc(task->count, sizeof(*names)))) hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < task->count; ++i) names[i] = task->blobs[i].name;
        hr = api->read_many(save_container_handle(task->container), names, task->count, collect_read_buffer, task);
        if (FAILED(task->error)) hr = task->error;
        for (i = 0; SUCCEEDED(hr) && i < task->count; ++i)
            if (!task->blobs[i].received) hr = E_UNEXPECTED;
        /* Do not alter caller buffers until the complete snapshot has been read
         * and every destination has enough capacity. Missing blobs remain errors. */
        for (i = 0; SUCCEEDED(hr) && i < task->count; ++i)
        {
            struct buffer_read *blob = &task->blobs[i];
            if (blob->size) memcpy(blob->destination, blob->data, blob->size);
            hr = IBuffer_put_Length(blob->buffer, blob->size);
        }
    }
    free(names);
    return save_result_create(&IID_IGameSaveOperationResult, L"Windows.Gaming.XboxLive.Storage.GameSaveOperationResult",
                              hr, NULL, &out->object);
}

HRESULT save_container_read(IGameSaveContainer *container, IMapView_HSTRING_IBuffer *buffers,
                            IAsyncOperation_GameSaveOperationResult **out)
{
    struct buffer_read_task *task;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(task = calloc(1, sizeof(*task)))) return E_OUTOFMEMORY;
    task->container = container;
    IGameSaveContainer_AddRef(container);
    if (FAILED(hr = snapshot_read_buffers(buffers, task))) { buffer_read_destroy(task); return hr; }
    return save_async_create(&IID_IAsyncOperation_GameSaveOperationResult, SAVE_OBJECT,
                             buffer_read_work, task, buffer_read_destroy, (void **)out);
}
