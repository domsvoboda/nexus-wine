/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Immutable, typed WinRT views for strings and save metadata objects. */
#include "private.h"
struct vector;
struct iterable;
struct iterator;
struct view_vtbl
{
    HRESULT (WINAPI *query)(struct vector *,REFIID,void **);
    ULONG (WINAPI *addref)(struct vector *);
    ULONG (WINAPI *release)(struct vector *);
    HRESULT (WINAPI *iids)(struct vector *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct vector *,HSTRING *);
    HRESULT (WINAPI *trust)(struct vector *,TrustLevel *);
    HRESULT (WINAPI *at)(struct vector *,UINT32,void **);
    HRESULT (WINAPI *size)(struct vector *,UINT32 *);
    HRESULT (WINAPI *index)(struct vector *,void *,UINT32 *,boolean *);
    HRESULT (WINAPI *many)(struct vector *,UINT32,UINT32,void **,UINT32 *);
};
struct iterable_vtbl
{
    HRESULT (WINAPI *query)(struct iterable *,REFIID,void **);
    ULONG (WINAPI *addref)(struct iterable *);
    ULONG (WINAPI *release)(struct iterable *);
    HRESULT (WINAPI *iids)(struct iterable *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct iterable *,HSTRING *);
    HRESULT (WINAPI *trust)(struct iterable *,TrustLevel *);
    HRESULT (WINAPI *first)(struct iterable *,struct iterator **);
};
struct iterator_vtbl
{
    HRESULT (WINAPI *query)(struct iterator *,REFIID,void **);
    ULONG (WINAPI *addref)(struct iterator *);
    ULONG (WINAPI *release)(struct iterator *);
    HRESULT (WINAPI *iids)(struct iterator *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct iterator *,HSTRING *);
    HRESULT (WINAPI *trust)(struct iterator *,TrustLevel *);
    HRESULT (WINAPI *current)(struct iterator *,void **);
    HRESULT (WINAPI *has)(struct iterator *,boolean *);
    HRESULT (WINAPI *next)(struct iterator *,boolean *);
    HRESULT (WINAPI *many)(struct iterator *,UINT32,void **,UINT32 *);
};
struct iterable {const struct iterable_vtbl *vtbl;};
struct vector
{
    const struct view_vtbl *vtbl;
    struct iterable iterable;
    LONG ref;
    enum save_element_kind kind;
    IID view_iid,iterable_iid,iterator_iid;
    void **items;
    UINT32 count;
};
struct iterator {const struct iterator_vtbl *vtbl;LONG ref;struct vector *vector;UINT32 index;};
static void element_release(enum save_element_kind kind,void *value)
{if(kind==SAVE_STRING) WindowsDeleteString(value);else if(value) IInspectable_Release((IInspectable *)value);}
void save_vector_clear(enum save_element_kind kind,void **items,UINT32 count)
{UINT32 i;for(i=0;i<count;++i) element_release(kind,items[i]);free(items);}
static HRESULT element_copy(enum save_element_kind kind,void *value,void **out)
{
    *out=NULL;
    if(kind==SAVE_STRING) return WindowsDuplicateString(value,(HSTRING *)out);
    *out=value;if(value) IInspectable_AddRef((IInspectable *)value);return S_OK;
}
static ULONG WINAPI view_addref(struct vector *vector) {return InterlockedIncrement(&vector->ref);}
static ULONG WINAPI view_release(struct vector *vector)
{
    ULONG ref=InterlockedDecrement(&vector->ref);
    if(!ref) {save_vector_clear(vector->kind,vector->items,vector->count);free(vector);}return ref;
}
static HRESULT WINAPI view_query(struct vector *vector,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
       IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&vector->view_iid)) *out=vector;
    else if(IsEqualGUID(iid,&vector->iterable_iid)) *out=&vector->iterable;
    else return E_NOINTERFACE;
    view_addref(vector);return S_OK;
}
static HRESULT WINAPI view_iids(struct vector *vector,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(2*sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0]=vector->view_iid;(*out)[1]=vector->iterable_iid;*count=2;return S_OK;
}
static HRESULT WINAPI view_name(struct vector *vector,HSTRING *out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI view_trust(struct vector *vector,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI view_at(struct vector *vector,UINT32 index,void **out)
{if(!out) return E_POINTER;*out=NULL;return index<vector->count ? element_copy(vector->kind,vector->items[index],out) : E_BOUNDS;}
static HRESULT WINAPI view_size(struct vector *vector,UINT32 *out)
{if(!out) return E_POINTER;*out=vector->count;return S_OK;}
static HRESULT WINAPI view_index(struct vector *vector,void *value,UINT32 *index,boolean *found)
{
    UINT32 i;HRESULT hr=S_OK;
    if(!index || !found) return E_POINTER;*index=0;*found=FALSE;
    for(i=0;i<vector->count;++i)
    {
        BOOL same=FALSE;
        if(vector->kind==SAVE_STRING)
        {
            INT32 order;
            hr=WindowsCompareStringOrdinal(vector->items[i],value,&order);same=SUCCEEDED(hr) && !order;
        }
        else
        {
            IUnknown *left=NULL,*right=NULL;
            if(value && vector->items[i])
            {
                hr=IInspectable_QueryInterface((IInspectable *)value,&IID_IUnknown,(void **)&left);
                if(SUCCEEDED(hr)) hr=IInspectable_QueryInterface((IInspectable *)vector->items[i],&IID_IUnknown,(void **)&right);
                same=SUCCEEDED(hr) && left==right;
                if(left) IUnknown_Release(left);if(right) IUnknown_Release(right);
            }
            else same=value==vector->items[i];
        }
        if(FAILED(hr)) return hr;
        if(same) {*index=i;*found=TRUE;break;}
    }
    return S_OK;
}
static HRESULT WINAPI view_many(struct vector *vector,UINT32 start,UINT32 capacity,void **items,UINT32 *out)
{
    UINT32 i,count;HRESULT hr=S_OK;
    if(!out || (capacity && !items)) return E_POINTER;*out=0;
    if(start>vector->count) return E_BOUNDS;
    count=min(capacity,vector->count-start);
    for(i=0;i<count;++i)
        if(FAILED(hr=element_copy(vector->kind,vector->items[start+i],items+i))) break;
    if(FAILED(hr)) {while(i) {--i;element_release(vector->kind,items[i]);items[i]=NULL;}return hr;}
    *out=count;return S_OK;
}
static const struct view_vtbl view_vtbl={view_query,view_addref,view_release,view_iids,view_name,view_trust,
    view_at,view_size,view_index,view_many};
static HRESULT WINAPI iterator_query(struct iterator *iterator,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&iterator->vector->iterator_iid)) return E_NOINTERFACE;
    *out=iterator;InterlockedIncrement(&iterator->ref);return S_OK;
}
static ULONG WINAPI iterator_addref(struct iterator *iterator) {return InterlockedIncrement(&iterator->ref);}
static ULONG WINAPI iterator_release(struct iterator *iterator)
{ULONG ref=InterlockedDecrement(&iterator->ref);if(!ref) {view_release(iterator->vector);free(iterator);}return ref;}
static HRESULT WINAPI iterator_iids(struct iterator *iterator,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=iterator->vector->iterator_iid;*count=1;return S_OK;
}
static HRESULT WINAPI iterator_name(struct iterator *iterator,HSTRING *out) {return view_name(iterator->vector,out);}
static HRESULT WINAPI iterator_trust(struct iterator *iterator,TrustLevel *out) {return view_trust(iterator->vector,out);}
static HRESULT WINAPI iterator_current(struct iterator *iterator,void **out) {return view_at(iterator->vector,iterator->index,out);}
static HRESULT WINAPI iterator_has(struct iterator *iterator,boolean *out)
{if(!out) return E_POINTER;*out=iterator->index<iterator->vector->count;return S_OK;}
static HRESULT WINAPI iterator_next(struct iterator *iterator,boolean *out)
{if(!out) return E_POINTER;if(iterator->index<iterator->vector->count) ++iterator->index;return iterator_has(iterator,out);}
static HRESULT WINAPI iterator_many(struct iterator *iterator,UINT32 capacity,void **items,UINT32 *out)
{HRESULT hr=view_many(iterator->vector,iterator->index,capacity,items,out);if(SUCCEEDED(hr)) iterator->index+=*out;return hr;}
static const struct iterator_vtbl iterator_vtbl={iterator_query,iterator_addref,iterator_release,iterator_iids,
    iterator_name,iterator_trust,iterator_current,iterator_has,iterator_next,iterator_many};
static struct vector *from_iterable(struct iterable *iface) {return CONTAINING_RECORD(iface,struct vector,iterable);}
static HRESULT WINAPI iterable_query(struct iterable *iface,REFIID iid,void **out) {return view_query(from_iterable(iface),iid,out);}
static ULONG WINAPI iterable_addref(struct iterable *iface) {return view_addref(from_iterable(iface));}
static ULONG WINAPI iterable_release(struct iterable *iface) {return view_release(from_iterable(iface));}
static HRESULT WINAPI iterable_iids(struct iterable *iface,ULONG *count,IID **out) {return view_iids(from_iterable(iface),count,out);}
static HRESULT WINAPI iterable_name(struct iterable *iface,HSTRING *out) {return view_name(from_iterable(iface),out);}
static HRESULT WINAPI iterable_trust(struct iterable *iface,TrustLevel *out) {return view_trust(from_iterable(iface),out);}
static HRESULT WINAPI iterable_first(struct iterable *iface,struct iterator **out)
{
    struct iterator *iterator;
    if(!out) return E_POINTER;*out=NULL;
    if(!(iterator=calloc(1,sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->vtbl=&iterator_vtbl;iterator->ref=1;iterator->vector=from_iterable(iface);view_addref(iterator->vector);
    *out=iterator;return S_OK;
}
static const struct iterable_vtbl iterable_vtbl={iterable_query,iterable_addref,iterable_release,iterable_iids,
    iterable_name,iterable_trust,iterable_first};
HRESULT save_vector_create(enum save_element_kind kind,REFIID view,REFIID iterable,REFIID iterator,
                           void **items,UINT32 count,void **out)
{
    struct vector *vector;
    if(!out) {save_vector_clear(kind,items,count);return E_POINTER;}*out=NULL;
    if(!(vector=calloc(1,sizeof(*vector)))) {save_vector_clear(kind,items,count);return E_OUTOFMEMORY;}
    vector->vtbl=&view_vtbl;vector->iterable.vtbl=&iterable_vtbl;vector->ref=1;vector->kind=kind;
    vector->view_iid=*view;vector->iterable_iid=*iterable;vector->iterator_iid=*iterator;
    vector->items=items;vector->count=count;*out=vector;return S_OK;
}
