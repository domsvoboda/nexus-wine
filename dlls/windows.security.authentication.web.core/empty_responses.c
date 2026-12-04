/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

struct empty_vector
{
    IVectorView_WebTokenResponse view;
    IIterable_WebTokenResponse iterable;
    LONG ref;
};
struct empty_iterator { IIterator_WebTokenResponse iface; LONG ref; };
static struct empty_vector vector;
static struct empty_iterator iterator;
static HRESULT WINAPI view_query(IVectorView_WebTokenResponse *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IVectorView_WebTokenResponse)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_WebTokenResponse)) *out = &vector.iterable;
    else return E_NOINTERFACE;
    IVectorView_WebTokenResponse_AddRef(iface); return S_OK;
}
static ULONG WINAPI view_addref(IVectorView_WebTokenResponse *iface) { return InterlockedIncrement(&vector.ref); }
static ULONG WINAPI view_release(IVectorView_WebTokenResponse *iface) { return InterlockedDecrement(&vector.ref); }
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
{ if (!out) return E_POINTER; *out = NULL; return E_BOUNDS; }
static HRESULT WINAPI view_size(IVectorView_WebTokenResponse *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI view_index(IVectorView_WebTokenResponse *iface, IWebTokenResponse *value, UINT32 *index, boolean *found)
{ if (!index || !found) return E_POINTER; *index = 0; *found = FALSE; return S_OK; }
static HRESULT WINAPI view_many(IVectorView_WebTokenResponse *iface, UINT32 start, UINT32 capacity, IWebTokenResponse **items, UINT32 *out)
{ if (!out || (capacity && !items)) return E_POINTER; *out = 0; return start ? E_BOUNDS : S_OK; }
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
static ULONG WINAPI iterator_addref(IIterator_WebTokenResponse *iface) { return InterlockedIncrement(&iterator.ref); }
static ULONG WINAPI iterator_release(IIterator_WebTokenResponse *iface) { return InterlockedDecrement(&iterator.ref); }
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
{ if (!out) return E_POINTER; *out = NULL; return E_BOUNDS; }
static HRESULT WINAPI iterator_has(IIterator_WebTokenResponse *iface, boolean *out)
{ if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI iterator_many(IIterator_WebTokenResponse *iface, UINT32 capacity, IWebTokenResponse **items, UINT32 *out)
{ if (!out || (capacity && !items)) return E_POINTER; *out = 0; return S_OK; }
static const IIterator_WebTokenResponseVtbl iterator_vtbl = {iterator_query, iterator_addref, iterator_release,
    iterator_iids, iterator_name, iterator_trust, iterator_current, iterator_has, iterator_has, iterator_many};
static HRESULT WINAPI iterable_query(IIterable_WebTokenResponse *iface, REFIID iid, void **out)
{ return view_query(&vector.view, iid, out); }
static ULONG WINAPI iterable_addref(IIterable_WebTokenResponse *iface) { return view_addref(&vector.view); }
static ULONG WINAPI iterable_release(IIterable_WebTokenResponse *iface) { return view_release(&vector.view); }
static HRESULT WINAPI iterable_iids(IIterable_WebTokenResponse *iface, ULONG *count, IID **out)
{ return view_iids(&vector.view, count, out); }
static HRESULT WINAPI iterable_name(IIterable_WebTokenResponse *iface, HSTRING *out) { return view_name(&vector.view, out); }
static HRESULT WINAPI iterable_trust(IIterable_WebTokenResponse *iface, TrustLevel *out) { return view_trust(&vector.view, out); }
static HRESULT WINAPI iterable_first(IIterable_WebTokenResponse *iface, IIterator_WebTokenResponse **out)
{
    if (!out) return E_POINTER;
    *out = &iterator.iface;
    IIterator_WebTokenResponse_AddRef(*out);
    return S_OK;
}
static const IIterable_WebTokenResponseVtbl iterable_vtbl = {iterable_query, iterable_addref, iterable_release,
    iterable_iids, iterable_name, iterable_trust, iterable_first};
static struct empty_vector vector = {{&view_vtbl}, {&iterable_vtbl}, 1};
static struct empty_iterator iterator = {{&iterator_vtbl}, 1};
IVectorView_WebTokenResponse *web_auth_empty_responses(void)
{
    IVectorView_WebTokenResponse_AddRef(&vector.view);
    return &vector.view;
}
