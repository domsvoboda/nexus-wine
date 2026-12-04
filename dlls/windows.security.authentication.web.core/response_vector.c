/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct response_vector { IVectorView_WebTokenResponse view; IIterable_WebTokenResponse iterable; LONG ref; IWebTokenResponse *item; };
struct response_iterator { IIterator_WebTokenResponse iface; LONG ref; IWebTokenResponse *item; BOOL current; };
static struct response_vector *from_view(IVectorView_WebTokenResponse *iface)
{ return CONTAINING_RECORD(iface, struct response_vector, view); }
static struct response_vector *from_iterable(IIterable_WebTokenResponse *iface)
{ return CONTAINING_RECORD(iface, struct response_vector, iterable); }
static struct response_iterator *from_iterator(IIterator_WebTokenResponse *iface)
{ return CONTAINING_RECORD(iface, struct response_iterator, iface); }
static HRESULT WINAPI view_query(IVectorView_WebTokenResponse *iface, REFIID iid, void **out)
{
    struct response_vector *vector = from_view(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_WebTokenResponse)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_WebTokenResponse)) *out = &vector->iterable;
    else return E_NOINTERFACE;
    IVectorView_WebTokenResponse_AddRef(iface); return S_OK;
}
static ULONG WINAPI view_addref(IVectorView_WebTokenResponse *iface) { return InterlockedIncrement(&from_view(iface)->ref); }
static ULONG WINAPI view_release(IVectorView_WebTokenResponse *iface)
{
    struct response_vector *vector = from_view(iface);
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) { IWebTokenResponse_Release(vector->item); free(vector); }
    return ref;
}
static HRESULT WINAPI view_iids(IVectorView_WebTokenResponse *iface, ULONG *count, IID **out)
{
    IID *iids;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iids = CoTaskMemAlloc(2 * sizeof(*iids)))) return E_OUTOFMEMORY;
    iids[0] = IID_IVectorView_WebTokenResponse; iids[1] = IID_IIterable_WebTokenResponse;
    *count = 2; *out = iids; return S_OK;
}
static HRESULT WINAPI view_name(IVectorView_WebTokenResponse *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI view_trust(IVectorView_WebTokenResponse *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI view_at(IVectorView_WebTokenResponse *iface, UINT32 index, IWebTokenResponse **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (index) return E_BOUNDS;
    *out = from_view(iface)->item; IWebTokenResponse_AddRef(*out); return S_OK;
}
static HRESULT WINAPI view_size(IVectorView_WebTokenResponse *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = 1; return S_OK; }
static HRESULT WINAPI view_index(IVectorView_WebTokenResponse *iface, IWebTokenResponse *value, UINT32 *index, boolean *found)
{ if (!index || !found) return E_POINTER; *index = 0; *found = value == from_view(iface)->item; return S_OK; }
static HRESULT WINAPI view_many(IVectorView_WebTokenResponse *iface, UINT32 start, UINT32 capacity,
        IWebTokenResponse **items, UINT32 *out)
{
    if (!out || (capacity && !items)) return E_POINTER;
    *out = 0;
    if (start > 1) return E_BOUNDS;
    if (!start && capacity) { items[0] = from_view(iface)->item; IWebTokenResponse_AddRef(items[0]); *out = 1; }
    return S_OK;
}
static const IVectorView_WebTokenResponseVtbl view_vtbl = {view_query, view_addref, view_release, view_iids,
    view_name, view_trust, view_at, view_size, view_index, view_many};
static HRESULT WINAPI iterator_query(IIterator_WebTokenResponse *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IIterator_WebTokenResponse)) return E_NOINTERFACE;
    *out = iface; IIterator_WebTokenResponse_AddRef(iface); return S_OK;
}
static ULONG WINAPI iterator_addref(IIterator_WebTokenResponse *iface) { return InterlockedIncrement(&from_iterator(iface)->ref); }
static ULONG WINAPI iterator_release(IIterator_WebTokenResponse *iface)
{
    struct response_iterator *iterator = from_iterator(iface);
    ULONG ref = InterlockedDecrement(&iterator->ref);
    if (!ref) { IWebTokenResponse_Release(iterator->item); free(iterator); }
    return ref;
}
static HRESULT WINAPI iterator_iids(IIterator_WebTokenResponse *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IIterator_WebTokenResponse; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI iterator_name(IIterator_WebTokenResponse *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_trust(IIterator_WebTokenResponse *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI iterator_current(IIterator_WebTokenResponse *iface, IWebTokenResponse **out)
{
    struct response_iterator *iterator = from_iterator(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iterator->current) return E_BOUNDS;
    *out = iterator->item; IWebTokenResponse_AddRef(*out); return S_OK;
}
static HRESULT WINAPI iterator_has(IIterator_WebTokenResponse *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_iterator(iface)->current; return S_OK; }
static HRESULT WINAPI iterator_move(IIterator_WebTokenResponse *iface, boolean *out)
{ if (!out) return E_POINTER; from_iterator(iface)->current = FALSE; *out = FALSE; return S_OK; }
static HRESULT WINAPI iterator_many(IIterator_WebTokenResponse *iface, UINT32 capacity, IWebTokenResponse **items, UINT32 *out)
{
    struct response_iterator *iterator = from_iterator(iface);
    if (!out || (capacity && !items)) return E_POINTER;
    *out = 0;
    if (capacity && iterator->current)
    { items[0] = iterator->item; IWebTokenResponse_AddRef(items[0]); *out = 1; iterator->current = FALSE; }
    return S_OK;
}
static const IIterator_WebTokenResponseVtbl iterator_vtbl = {iterator_query, iterator_addref, iterator_release,
    iterator_iids, iterator_name, iterator_trust, iterator_current, iterator_has, iterator_move, iterator_many};
static HRESULT WINAPI iterable_query(IIterable_WebTokenResponse *iface, REFIID iid, void **out)
{ return view_query(&from_iterable(iface)->view, iid, out); }
static ULONG WINAPI iterable_addref(IIterable_WebTokenResponse *iface) { return view_addref(&from_iterable(iface)->view); }
static ULONG WINAPI iterable_release(IIterable_WebTokenResponse *iface) { return view_release(&from_iterable(iface)->view); }
static HRESULT WINAPI iterable_iids(IIterable_WebTokenResponse *iface, ULONG *count, IID **out)
{ return view_iids(&from_iterable(iface)->view, count, out); }
static HRESULT WINAPI iterable_name(IIterable_WebTokenResponse *iface, HSTRING *out) { return view_name(&from_iterable(iface)->view, out); }
static HRESULT WINAPI iterable_trust(IIterable_WebTokenResponse *iface, TrustLevel *out) { return view_trust(&from_iterable(iface)->view, out); }
static HRESULT WINAPI iterable_first(IIterable_WebTokenResponse *iface, IIterator_WebTokenResponse **out)
{
    struct response_iterator *iterator;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->iface.lpVtbl = &iterator_vtbl; iterator->ref = 1; iterator->current = TRUE;
    iterator->item = from_iterable(iface)->item; IWebTokenResponse_AddRef(iterator->item);
    *out = &iterator->iface; return S_OK;
}
static const IIterable_WebTokenResponseVtbl iterable_vtbl = {iterable_query, iterable_addref, iterable_release,
    iterable_iids, iterable_name, iterable_trust, iterable_first};
HRESULT web_auth_single_response(IWebTokenResponse *response, IVectorView_WebTokenResponse **out)
{
    struct response_vector *vector;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!response) return E_INVALIDARG;
    if (!(vector = calloc(1, sizeof(*vector)))) return E_OUTOFMEMORY;
    vector->view.lpVtbl = &view_vtbl; vector->iterable.lpVtbl = &iterable_vtbl; vector->ref = 1;
    vector->item = response; IWebTokenResponse_AddRef(response);
    *out = &vector->view; return S_OK;
}
