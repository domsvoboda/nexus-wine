/* Programmatic XAML setters and their collection. */
#include "private.h"
#include <stdlib.h>
#include <string.h>
struct setter { ISetter iface; ISetterBase base; LONG ref; IInspectable *property, *value; };
static struct setter *from_setter(ISetter *iface) { return CONTAINING_RECORD(iface, struct setter, iface); }
static HRESULT WINAPI setter_query(ISetter *iface, REFIID iid, void **out) { struct setter *s = from_setter(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ISetter)) *out = iface; else if (IsEqualGUID(iid, &IID_ISetterBase)) *out = &s->base; else return E_NOINTERFACE; ISetter_AddRef(iface); return S_OK; }
static ULONG WINAPI setter_addref(ISetter *iface) { return InterlockedIncrement(&from_setter(iface)->ref); }
static ULONG WINAPI setter_release(ISetter *iface) { struct setter *s = from_setter(iface); ULONG ref = InterlockedDecrement(&s->ref); if (!ref) { if (s->property) IInspectable_Release(s->property); if (s->value) IInspectable_Release(s->value); free(s); } return ref; }
static HRESULT WINAPI setter_iids(ISetter *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI setter_name(ISetter *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Setter"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI setter_trust(ISetter *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define SETTER_OBJECT(name,field) static HRESULT WINAPI get_##name(ISetter *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_setter(iface)->field; if (*out) IInspectable_AddRef(*out); return S_OK; } static HRESULT WINAPI put_##name(ISetter *iface, IInspectable *value) { struct setter *s = from_setter(iface); IInspectable *old = s->field; if (value) IInspectable_AddRef(value); s->field = value; if (old) IInspectable_Release(old); return S_OK; }
SETTER_OBJECT(property,property) SETTER_OBJECT(value,value)
#undef SETTER_OBJECT
static const ISetterVtbl setter_vtbl = {setter_query, setter_addref, setter_release, setter_iids, setter_name, setter_trust, get_property, put_property, get_value, put_value};
DEFINE_IINSPECTABLE_(base, ISetterBase, struct setter, from_base, base, &impl->iface)
static HRESULT WINAPI base_sealed(ISetterBase *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static const ISetterBaseVtbl base_vtbl = {base_QueryInterface, base_AddRef, base_Release, base_GetIids, base_GetRuntimeClassName, base_GetTrustLevel, base_sealed};
static HRESULT create_setter(IInspectable *property, IInspectable *value, ISetter **out)
{ struct setter *s; if (!out) return E_POINTER; *out = NULL; if (!(s = calloc(1, sizeof(*s)))) return E_OUTOFMEMORY; s->iface.lpVtbl = &setter_vtbl; s->base.lpVtbl = &base_vtbl; s->ref = 1; if (property) { s->property = property; IInspectable_AddRef(property); } if (value) { s->value = value; IInspectable_AddRef(value); } *out = &s->iface; return S_OK; }
struct factory { IActivationFactory activation; ISetterFactory factory; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_ISetterFactory)) *out = &factory.factory; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return setter_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return setter_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return setter_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return create_setter(NULL, NULL, (ISetter **)out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, ISetterFactory, struct factory, from_composable, factory, &impl->activation)
static HRESULT WINAPI factory_create(ISetterFactory *iface, IInspectable *property, IInspectable *value, ISetter **out) { if (!property) return E_INVALIDARG; return create_setter(property, value, out); }
static const ISetterFactoryVtbl factory_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, factory_create};
static struct factory factory = {{&activation_vtbl}, {&factory_vtbl}};
IActivationFactory *xaml_setter_factory = &factory.activation;

struct setter_collection { ISetterBaseCollection iface; ISetterVector vector; LONG ref; IInspectable **items; UINT32 count; };
static struct setter_collection *from_collection(ISetterBaseCollection *iface) { return CONTAINING_RECORD(iface, struct setter_collection, iface); }
static HRESULT WINAPI collection_query(ISetterBaseCollection *iface, REFIID iid, void **out) { struct setter_collection *c = from_collection(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ISetterBaseCollection)) *out = iface; else if (IsEqualGUID(iid, &IID_ISetterVector)) *out = &c->vector; else return E_NOINTERFACE; ISetterBaseCollection_AddRef(iface); return S_OK; }
static ULONG WINAPI collection_addref(ISetterBaseCollection *iface) { return InterlockedIncrement(&from_collection(iface)->ref); }
static ULONG WINAPI collection_release(ISetterBaseCollection *iface) { struct setter_collection *c = from_collection(iface); ULONG ref = InterlockedDecrement(&c->ref); if (!ref) { UINT32 i; for (i = 0; i < c->count; ++i) IInspectable_Release(c->items[i]); free(c->items); free(c); } return ref; }
static HRESULT WINAPI collection_iids(ISetterBaseCollection *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI collection_name(ISetterBaseCollection *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.SetterBaseCollection"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI collection_trust(ISetterBaseCollection *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI collection_sealed(ISetterBaseCollection *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static const ISetterBaseCollectionVtbl collection_vtbl = {collection_query, collection_addref, collection_release, collection_iids, collection_name, collection_trust, collection_sealed};
DEFINE_IINSPECTABLE_(vector, ISetterVector, struct setter_collection, from_vector, vector, &impl->iface)
static HRESULT WINAPI vector_get(ISetterVector *iface, UINT32 index, IInspectable **out) { struct setter_collection *c = from_vector(iface); if (!out) return E_POINTER; *out = NULL; if (index >= c->count) return E_BOUNDS; *out = c->items[index]; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI vector_size(ISetterVector *iface, UINT32 *out) { if (!out) return E_POINTER; *out = from_vector(iface)->count; return S_OK; }
static HRESULT WINAPI vector_view(ISetterVector *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI vector_index(ISetterVector *iface, IInspectable *value, UINT32 *index, boolean *found) { struct setter_collection *c = from_vector(iface); UINT32 i; if (!index || !found) return E_POINTER; *index = 0; *found = FALSE; for (i = 0; i < c->count; ++i) if (c->items[i] == value) { *index = i; *found = TRUE; break; } return S_OK; }
static HRESULT WINAPI vector_set(ISetterVector *iface, UINT32 index, IInspectable *value) { struct setter_collection *c = from_vector(iface); ISetterBase *base; IInspectable *old; HRESULT hr; if (index >= c->count) return E_BOUNDS; if (!value) return E_POINTER; if (FAILED(hr = IInspectable_QueryInterface(value, &IID_ISetterBase, (void **)&base))) return hr; old = c->items[index]; c->items[index] = (IInspectable *)base; IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI vector_insert(ISetterVector *iface, UINT32 index, IInspectable *value) { struct setter_collection *c = from_vector(iface); ISetterBase *base; IInspectable **items; HRESULT hr; if (index > c->count) return E_BOUNDS; if (!value) return E_POINTER; if (FAILED(hr = IInspectable_QueryInterface(value, &IID_ISetterBase, (void **)&base))) return hr; if (!(items = realloc(c->items, (SIZE_T)(c->count + 1) * sizeof(*items)))) { ISetterBase_Release(base); return E_OUTOFMEMORY; } c->items = items; memmove(items + index + 1, items + index, (c->count - index) * sizeof(*items)); items[index] = (IInspectable *)base; ++c->count; return S_OK; }
static HRESULT WINAPI vector_remove(ISetterVector *iface, UINT32 index) { struct setter_collection *c = from_vector(iface); if (index >= c->count) return E_BOUNDS; IInspectable_Release(c->items[index]); memmove(c->items + index, c->items + index + 1, (c->count - index - 1) * sizeof(*c->items)); --c->count; return S_OK; }
static HRESULT WINAPI vector_append(ISetterVector *iface, IInspectable *value) { return vector_insert(iface, from_vector(iface)->count, value); }
static HRESULT WINAPI vector_remove_end(ISetterVector *iface) { struct setter_collection *c = from_vector(iface); return c->count ? vector_remove(iface, c->count - 1) : E_BOUNDS; }
static HRESULT WINAPI vector_clear(ISetterVector *iface) { struct setter_collection *c = from_vector(iface); while (c->count) vector_remove(iface, c->count - 1); return S_OK; }
static HRESULT WINAPI vector_many(ISetterVector *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual) { struct setter_collection *c = from_vector(iface); UINT32 i; if (!actual || (capacity && !items)) return E_POINTER; *actual = 0; if (start > c->count) return E_BOUNDS; for (i = 0; i < capacity && start + i < c->count; ++i) { items[i] = c->items[start+i]; IInspectable_AddRef(items[i]); } *actual = i; return S_OK; }
static HRESULT WINAPI vector_replace(ISetterVector *iface, UINT32 count, IInspectable **items) { return E_NOTIMPL; }
static const ISetterVectorVtbl vector_vtbl = {vector_QueryInterface, vector_AddRef, vector_Release, vector_GetIids, vector_GetRuntimeClassName, vector_GetTrustLevel, vector_get, vector_size, vector_view, vector_index, vector_set, vector_insert, vector_remove, vector_append, vector_remove_end, vector_clear, vector_many, vector_replace};
HRESULT xaml_setter_collection_create(IInspectable **out) { struct setter_collection *c; if (!out) return E_POINTER; *out = NULL; if (!(c = calloc(1, sizeof(*c)))) return E_OUTOFMEMORY; c->iface.lpVtbl = &collection_vtbl; c->vector.lpVtbl = &vector_vtbl; c->ref = 1; *out = (IInspectable *)&c->iface; return S_OK; }
