/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
struct pair {IKeyValuePair_HSTRING_IBuffer iface;LONG ref;HSTRING key;IBuffer *buffer;};
static struct pair *from_pair(IKeyValuePair_HSTRING_IBuffer *iface) {return CONTAINING_RECORD(iface,struct pair,iface);}
static HRESULT WINAPI pair_query(IKeyValuePair_HSTRING_IBuffer *iface,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IKeyValuePair_HSTRING_IBuffer)) return E_NOINTERFACE;
    *out=iface;IKeyValuePair_HSTRING_IBuffer_AddRef(iface);return S_OK;
}
static ULONG WINAPI pair_addref(IKeyValuePair_HSTRING_IBuffer *iface) {return InterlockedIncrement(&from_pair(iface)->ref);}
static ULONG WINAPI pair_release(IKeyValuePair_HSTRING_IBuffer *iface)
{
    struct pair *pair=from_pair(iface);ULONG ref=InterlockedDecrement(&pair->ref);
    if(!ref) {WindowsDeleteString(pair->key);IBuffer_Release(pair->buffer);free(pair);}return ref;
}
static HRESULT WINAPI pair_iids(IKeyValuePair_HSTRING_IBuffer *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IKeyValuePair_HSTRING_IBuffer;*count=1;return S_OK;
}
static HRESULT WINAPI pair_name(IKeyValuePair_HSTRING_IBuffer *iface,HSTRING *out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI pair_trust(IKeyValuePair_HSTRING_IBuffer *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI pair_key(IKeyValuePair_HSTRING_IBuffer *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsDuplicateString(from_pair(iface)->key,out);}
static HRESULT WINAPI pair_buffer(IKeyValuePair_HSTRING_IBuffer *iface,IBuffer **out)
{if(!out) return E_POINTER;*out=from_pair(iface)->buffer;IBuffer_AddRef(*out);return S_OK;}
static const IKeyValuePair_HSTRING_IBufferVtbl pair_vtbl={pair_query,pair_addref,pair_release,pair_iids,pair_name,pair_trust,pair_key,pair_buffer};
struct map
{
    IMapView_HSTRING_IBuffer iface;
    IIterable_IKeyValuePair_HSTRING_IBuffer iterable;
    LONG ref;
    IVectorView_IKeyValuePair_HSTRING_IBuffer *pairs;
};
static struct map *from_map(IMapView_HSTRING_IBuffer *iface) {return CONTAINING_RECORD(iface,struct map,iface);}
static HRESULT WINAPI map_query(IMapView_HSTRING_IBuffer *iface,REFIID iid,void **out)
{
    struct map *map=from_map(iface);
    if(!out) return E_POINTER;*out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
       IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IMapView_HSTRING_IBuffer)) *out=iface;
    else if(IsEqualGUID(iid,&IID_IIterable_IKeyValuePair_HSTRING_IBuffer)) *out=&map->iterable;
    else return E_NOINTERFACE;
    IMapView_HSTRING_IBuffer_AddRef(iface);return S_OK;
}
static ULONG WINAPI map_addref(IMapView_HSTRING_IBuffer *iface) {return InterlockedIncrement(&from_map(iface)->ref);}
static ULONG WINAPI map_release(IMapView_HSTRING_IBuffer *iface)
{
    struct map *map=from_map(iface);ULONG ref=InterlockedDecrement(&map->ref);
    if(!ref) {IVectorView_IKeyValuePair_HSTRING_IBuffer_Release(map->pairs);free(map);}return ref;
}
static HRESULT WINAPI map_iids(IMapView_HSTRING_IBuffer *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(2*sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0]=IID_IMapView_HSTRING_IBuffer;(*out)[1]=IID_IIterable_IKeyValuePair_HSTRING_IBuffer;*count=2;return S_OK;
}
static HRESULT WINAPI map_name(IMapView_HSTRING_IBuffer *iface,HSTRING *out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI map_trust(IMapView_HSTRING_IBuffer *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI map_lookup(IMapView_HSTRING_IBuffer *iface,HSTRING key,IBuffer **out)
{
    struct map *map=from_map(iface);
    IKeyValuePair_HSTRING_IBuffer *pair;
    UINT32 count,i;
    INT32 order;
    HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    IVectorView_IKeyValuePair_HSTRING_IBuffer_get_Size(map->pairs,&count);
    for(i=0;i<count;++i)
    {
        IVectorView_IKeyValuePair_HSTRING_IBuffer_GetAt(map->pairs,i,&pair);
        hr=WindowsCompareStringOrdinal(from_pair(pair)->key,key,&order);
        if(SUCCEEDED(hr) && !order) hr=IKeyValuePair_HSTRING_IBuffer_get_Value(pair,out);
        IKeyValuePair_HSTRING_IBuffer_Release(pair);
        if(FAILED(hr) || !order) return hr;
    }
    return E_BOUNDS;
}
static HRESULT WINAPI map_size(IMapView_HSTRING_IBuffer *iface,UINT32 *out)
{return IVectorView_IKeyValuePair_HSTRING_IBuffer_get_Size(from_map(iface)->pairs,out);}
static HRESULT WINAPI map_has(IMapView_HSTRING_IBuffer *iface,HSTRING key,boolean *out)
{
    IBuffer *value=NULL;HRESULT hr;
    if(!out) return E_POINTER;*out=FALSE;hr=map_lookup(iface,key,&value);
    if(SUCCEEDED(hr)) {*out=TRUE;IBuffer_Release(value);}return hr==E_BOUNDS ? S_OK : hr;
}
static HRESULT map_slice(struct map *map,UINT32 start,UINT32 count,IMapView_HSTRING_IBuffer **out)
{
    HSTRING *keys=NULL;IBuffer **buffers=NULL;
    IKeyValuePair_HSTRING_IBuffer *pair;
    UINT32 i;HRESULT hr=E_OUTOFMEMORY;
    if(!(keys=calloc(count,sizeof(*keys))) || !(buffers=calloc(count,sizeof(*buffers)))) goto done;
    for(i=0;i<count;++i)
    {
        IVectorView_IKeyValuePair_HSTRING_IBuffer_GetAt(map->pairs,start+i,&pair);
        hr=IKeyValuePair_HSTRING_IBuffer_get_Key(pair,keys+i);
        if(SUCCEEDED(hr)) hr=IKeyValuePair_HSTRING_IBuffer_get_Value(pair,buffers+i);
        IKeyValuePair_HSTRING_IBuffer_Release(pair);if(FAILED(hr)) goto done;
    }
    hr=save_blob_map_create(keys,buffers,count,out);
 done:
    for(i=0;i<count;++i) {if(keys) WindowsDeleteString(keys[i]);if(buffers && buffers[i]) IBuffer_Release(buffers[i]);}
    free(keys);free(buffers);return hr;
}
static HRESULT WINAPI map_split(IMapView_HSTRING_IBuffer *iface,IMapView_HSTRING_IBuffer **first,IMapView_HSTRING_IBuffer **second)
{
    UINT32 count;HRESULT hr;
    if(!first || !second) return E_POINTER;*first=NULL;*second=NULL;
    map_size(iface,&count);if(count<2) return S_OK;
    hr=map_slice(from_map(iface),0,count/2,first);
    if(SUCCEEDED(hr)) hr=map_slice(from_map(iface),count/2,count-count/2,second);
    if(FAILED(hr) && *first) {IMapView_HSTRING_IBuffer_Release(*first);*first=NULL;}return hr;
}
static const IMapView_HSTRING_IBufferVtbl map_vtbl={map_query,map_addref,map_release,map_iids,map_name,map_trust,
    map_lookup,map_size,map_has,map_split};
static struct map *from_iterable(IIterable_IKeyValuePair_HSTRING_IBuffer *iface) {return CONTAINING_RECORD(iface,struct map,iterable);}
static HRESULT WINAPI iterable_query(IIterable_IKeyValuePair_HSTRING_IBuffer *iface,REFIID iid,void **out)
{return map_query(&from_iterable(iface)->iface,iid,out);}
static ULONG WINAPI iterable_addref(IIterable_IKeyValuePair_HSTRING_IBuffer *iface) {return map_addref(&from_iterable(iface)->iface);}
static ULONG WINAPI iterable_release(IIterable_IKeyValuePair_HSTRING_IBuffer *iface) {return map_release(&from_iterable(iface)->iface);}
static HRESULT WINAPI iterable_iids(IIterable_IKeyValuePair_HSTRING_IBuffer *iface,ULONG *count,IID **out)
{return map_iids(&from_iterable(iface)->iface,count,out);}
static HRESULT WINAPI iterable_name(IIterable_IKeyValuePair_HSTRING_IBuffer *iface,HSTRING *out) {return map_name(&from_iterable(iface)->iface,out);}
static HRESULT WINAPI iterable_trust(IIterable_IKeyValuePair_HSTRING_IBuffer *iface,TrustLevel *out) {return map_trust(&from_iterable(iface)->iface,out);}
static HRESULT WINAPI iterable_first(IIterable_IKeyValuePair_HSTRING_IBuffer *iface,IIterator_IKeyValuePair_HSTRING_IBuffer **out)
{
    IIterable_IKeyValuePair_HSTRING_IBuffer *source;HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    hr=IVectorView_IKeyValuePair_HSTRING_IBuffer_QueryInterface(from_iterable(iface)->pairs,
        &IID_IIterable_IKeyValuePair_HSTRING_IBuffer,(void **)&source);
    if(SUCCEEDED(hr)) {hr=IIterable_IKeyValuePair_HSTRING_IBuffer_First(source,out);IIterable_IKeyValuePair_HSTRING_IBuffer_Release(source);}
    return hr;
}
static const IIterable_IKeyValuePair_HSTRING_IBufferVtbl iterable_vtbl={iterable_query,iterable_addref,iterable_release,
    iterable_iids,iterable_name,iterable_trust,iterable_first};
HRESULT save_blob_map_create(HSTRING *keys,IBuffer **buffers,UINT32 count,IMapView_HSTRING_IBuffer **out)
{
    struct map *map;
    struct pair *pair;
    void **pairs=NULL;
    UINT32 i;
    HRESULT hr=S_OK;
    if(!out || (count && (!keys || !buffers))) return E_POINTER;*out=NULL;
    if(!(map=calloc(1,sizeof(*map)))) return E_OUTOFMEMORY;
    if(count && !(pairs=calloc(count,sizeof(*pairs)))) {free(map);return E_OUTOFMEMORY;}
    for(i=0;i<count;++i)
    {
        if(!buffers[i]) {hr=E_INVALIDARG;break;}
        if(!(pair=calloc(1,sizeof(*pair)))) {hr=E_OUTOFMEMORY;break;}
        hr=WindowsDuplicateString(keys[i],&pair->key);if(FAILED(hr)) {free(pair);break;}
        pair->iface.lpVtbl=&pair_vtbl;pair->ref=1;pair->buffer=buffers[i];IBuffer_AddRef(pair->buffer);pairs[i]=pair;
    }
    if(FAILED(hr)) {save_vector_clear(SAVE_INSPECTABLE,pairs,i);free(map);return hr;}
    hr=save_vector_create(SAVE_INSPECTABLE,&IID_IVectorView_IKeyValuePair_HSTRING_IBuffer,
        &IID_IIterable_IKeyValuePair_HSTRING_IBuffer,&IID_IIterator_IKeyValuePair_HSTRING_IBuffer,
        pairs,count,(void **)&map->pairs);
    if(FAILED(hr)) {free(map);return hr;}
    map->iface.lpVtbl=&map_vtbl;map->iterable.lpVtbl=&iterable_vtbl;map->ref=1;*out=&map->iface;return S_OK;
}
