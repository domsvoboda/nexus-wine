/* XAML transition objects and their collection. */
#include "private.h"
#include <stdlib.h>
static const GUID transition_iid = {0x3c677c7c,0x01d0,0x4dce,{0xb3,0x33,0x97,0x6f,0x93,0x31,0x2b,0x08}};
struct transition { IRepositionThemeTransition iface; LONG ref; };
static struct transition *from_transition(IRepositionThemeTransition *iface) { return CONTAINING_RECORD(iface, struct transition, iface); }
static HRESULT WINAPI transition_query(IRepositionThemeTransition *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IRepositionThemeTransition) && !IsEqualGUID(iid, &transition_iid) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; IRepositionThemeTransition_AddRef(iface); return S_OK; }
static ULONG WINAPI transition_addref(IRepositionThemeTransition *iface) { return InterlockedIncrement(&from_transition(iface)->ref); }
static ULONG WINAPI transition_release(IRepositionThemeTransition *iface) { struct transition *t = from_transition(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) free(t); return ref; }
static HRESULT WINAPI transition_iids(IRepositionThemeTransition *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI transition_name(IRepositionThemeTransition *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.RepositionThemeTransition"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI transition_trust(IRepositionThemeTransition *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IRepositionThemeTransitionVtbl transition_vtbl = {transition_query, transition_addref, transition_release, transition_iids, transition_name, transition_trust};
struct collection { ITransitionVector iface; LONG ref; IInspectable **items; UINT32 count; };
static struct collection *from_collection(ITransitionVector *iface) { return CONTAINING_RECORD(iface, struct collection, iface); }
static HRESULT WINAPI collection_query(ITransitionVector *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_ITransitionVector)) return E_NOINTERFACE; *out = iface; ITransitionVector_AddRef(iface); return S_OK; }
static ULONG WINAPI collection_addref(ITransitionVector *iface) { return InterlockedIncrement(&from_collection(iface)->ref); }
static ULONG WINAPI collection_release(ITransitionVector *iface) { struct collection *c = from_collection(iface); ULONG ref = InterlockedDecrement(&c->ref); if (!ref) { UINT32 i; for (i = 0; i < c->count; ++i) IInspectable_Release(c->items[i]); free(c->items); free(c); } return ref; }
static HRESULT WINAPI collection_iids(ITransitionVector *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI collection_name(ITransitionVector *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.TransitionCollection"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI collection_trust(ITransitionVector *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI collection_get(ITransitionVector *iface, UINT32 index, IInspectable **out) { struct collection *c = from_collection(iface); if (!out) return E_POINTER; *out = NULL; if (index >= c->count) return E_BOUNDS; *out = c->items[index]; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI collection_size(ITransitionVector *iface, UINT32 *out) { if (!out) return E_POINTER; *out = from_collection(iface)->count; return S_OK; }
static HRESULT WINAPI collection_view(ITransitionVector *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI collection_index(ITransitionVector *iface, IInspectable *item, UINT32 *index, boolean *found) { struct collection *c = from_collection(iface); UINT32 i; if (!index || !found) return E_POINTER; *index = 0; *found = FALSE; for (i = 0; i < c->count; ++i) if (c->items[i] == item) { *index = i; *found = TRUE; break; } return S_OK; }
static HRESULT WINAPI collection_set(ITransitionVector *iface, UINT32 index, IInspectable *item) { struct collection *c = from_collection(iface); IInspectable *old; if (!item) return E_POINTER; if (index >= c->count) return E_BOUNDS; IInspectable_AddRef(item); old = c->items[index]; c->items[index] = item; IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI collection_insert(ITransitionVector *iface, UINT32 index, IInspectable *item) { struct collection *c = from_collection(iface); IInspectable **items; if (!item) return E_POINTER; if (index > c->count) return E_BOUNDS; if (!(items = realloc(c->items, (c->count + 1) * sizeof(*items)))) return E_OUTOFMEMORY; c->items = items; memmove(items + index + 1, items + index, (c->count - index) * sizeof(*items)); IInspectable_AddRef(item); items[index] = item; ++c->count; return S_OK; }
static HRESULT WINAPI collection_remove(ITransitionVector *iface, UINT32 index) { struct collection *c = from_collection(iface); IInspectable *old; if (index >= c->count) return E_BOUNDS; old = c->items[index]; --c->count; memmove(c->items + index, c->items + index + 1, (c->count - index) * sizeof(*c->items)); IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI collection_append(ITransitionVector *iface, IInspectable *item) { return collection_insert(iface, from_collection(iface)->count, item); }
static HRESULT WINAPI collection_remove_end(ITransitionVector *iface) { struct collection *c = from_collection(iface); return c->count ? collection_remove(iface, c->count - 1) : E_BOUNDS; }
static HRESULT WINAPI collection_clear(ITransitionVector *iface) { struct collection *c = from_collection(iface); while (c->count) collection_remove_end(iface); return S_OK; }
static HRESULT WINAPI collection_many(ITransitionVector *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual) { struct collection *c = from_collection(iface); UINT32 i, count; if (!actual || (capacity && !items)) return E_POINTER; *actual = 0; if (start > c->count) return E_BOUNDS; count = min(capacity, c->count-start); for (i = 0; i < count; ++i) { items[i] = c->items[start+i]; IInspectable_AddRef(items[i]); } *actual = count; return S_OK; }
static HRESULT WINAPI collection_replace(ITransitionVector *iface, UINT32 count, IInspectable **items) { return E_NOTIMPL; }
static const ITransitionVectorVtbl collection_vtbl = {collection_query, collection_addref, collection_release, collection_iids, collection_name, collection_trust, collection_get, collection_size, collection_view, collection_index, collection_set, collection_insert, collection_remove, collection_append, collection_remove_end, collection_clear, collection_many, collection_replace};
struct factory { IActivationFactory iface; LONG ref; BOOL collection; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, iface); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; IActivationFactory_AddRef(iface); return S_OK; }
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return collection_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return from_factory(iface)->collection ? collection_name(NULL, out) : transition_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return collection_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; if (from_factory(iface)->collection) { struct collection *c = calloc(1, sizeof(*c)); if (!c) return E_OUTOFMEMORY; c->iface.lpVtbl = &collection_vtbl; c->ref = 1; *out = (IInspectable *)&c->iface; } else { struct transition *t = calloc(1, sizeof(*t)); if (!t) return E_OUTOFMEMORY; t->iface.lpVtbl = &transition_vtbl; t->ref = 1; *out = (IInspectable *)&t->iface; } return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
static struct factory collection_factory = {{&factory_vtbl}, 1, TRUE}, transition_factory = {{&factory_vtbl}, 1, FALSE};
IActivationFactory *xaml_transition_collection_factory = &collection_factory.iface, *xaml_reposition_transition_factory = &transition_factory.iface;
