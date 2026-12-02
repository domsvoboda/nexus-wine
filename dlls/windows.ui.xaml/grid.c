/* Grid layout and row/column definitions. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
#include <float.h>
#include <math.h>
#include <wchar.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

typedef __x_ABI_CWine_CXaml_CXamlGridLength XamlGridLength;
struct definition_layer { struct definition_layer *next; unsigned int property; XamlGridLength length; DOUBLE number; };
struct definition { IInspectable iface; struct weak_reference_source weak; IInspectable *dependency_inner, *dependency; BOOL row; XamlGridLength length, base_length; DOUBLE min, max, actual, base_min, base_max; struct definition_layer *layers; IXamlBinding *length_binding; };
static void definition_update(struct definition *d)
{
    struct definition_layer *layer; BOOL length = FALSE, min = FALSE, max = FALSE;
    d->length = d->base_length; d->min = d->base_min; d->max = d->base_max;
    for (layer = d->layers; layer; layer = layer->next)
    {
        if (!layer->property && !length) { d->length = layer->length; length = TRUE; }
        else if (layer->property == 1 && !min) { d->min = layer->number; min = TRUE; }
        else if (layer->property == 2 && !max) { d->max = layer->number; max = TRUE; }
    }
}
static const GUID column_iid = {0xf7f1b229,0xf024,0x467f,{0x97,0x0a,0x7e,0x70,0x56,0x15,0xdb,0x7b}};
static const GUID row_iid = {0x4abae829,0xd80c,0x4a5e,{0xa4,0x8c,0xf8,0xb3,0xd3,0xb6,0x53,0x3d}};
static struct definition *from_definition(IInspectable *iface) { return CONTAINING_RECORD(iface, struct definition, iface); }
static HRESULT WINAPI definition_query(IInspectable *iface, REFIID iid, void **out)
{ struct definition *d = from_definition(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &d->weak.IWeakReferenceSource_iface; else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = d->dependency; else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(d->dependency_inner, iid, out); else if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, d->row ? &row_iid : &column_iid) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else return E_NOINTERFACE; IInspectable_AddRef((IInspectable *)*out); return S_OK; }
static ULONG WINAPI definition_addref(IInspectable *iface) { return weak_reference_strong_add_ref(&from_definition(iface)->weak); }
static ULONG WINAPI definition_release(IInspectable *iface) { struct definition *d = from_definition(iface); ULONG ref = weak_reference_strong_release(&d->weak); if (!ref) { if (d->dependency_inner) IInspectable_Release(d->dependency_inner); if (d->length_binding) IXamlBinding_Release(d->length_binding); free(d); } return ref; }
static HRESULT WINAPI definition_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI definition_name(IInspectable *iface, HSTRING *out) { const WCHAR *name = from_definition(iface)->row ? L"Windows.UI.Xaml.Controls.RowDefinition" : L"Windows.UI.Xaml.Controls.ColumnDefinition"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI definition_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI definition_get_length(IInspectable *iface, XamlGridLength *out) { if (!out) return E_POINTER; *out = from_definition(iface)->length; return S_OK; }
static HRESULT WINAPI definition_set_length(IInspectable *iface, XamlGridLength value) { if (value.unit < 0 || value.unit > 2 || value.value < 0) return E_INVALIDARG; from_definition(iface)->base_length = value; definition_update(from_definition(iface)); return S_OK; }
static HRESULT WINAPI definition_get_max(IInspectable *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_definition(iface)->max; return S_OK; }
static HRESULT WINAPI definition_set_max(IInspectable *iface, DOUBLE value) { if (value < 0) return E_INVALIDARG; from_definition(iface)->base_max = value; definition_update(from_definition(iface)); return S_OK; }
static HRESULT WINAPI definition_get_min(IInspectable *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_definition(iface)->min; return S_OK; }
static HRESULT WINAPI definition_set_min(IInspectable *iface, DOUBLE value) { if (value < 0) return E_INVALIDARG; from_definition(iface)->base_min = value; definition_update(from_definition(iface)); return S_OK; }
static HRESULT WINAPI definition_get_actual(IInspectable *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_definition(iface)->actual; return S_OK; }
/* Both definition interfaces have the same ABI after IInspectable. */
struct definition_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get_length)(IInspectable *, XamlGridLength *); HRESULT (WINAPI *put_length)(IInspectable *, XamlGridLength); HRESULT (WINAPI *get_max)(IInspectable *, DOUBLE *); HRESULT (WINAPI *put_max)(IInspectable *, DOUBLE); HRESULT (WINAPI *get_min)(IInspectable *, DOUBLE *); HRESULT (WINAPI *put_min)(IInspectable *, DOUBLE); HRESULT (WINAPI *get_actual)(IInspectable *, DOUBLE *); };
static const struct definition_vtbl definition_vtbl = {{definition_query, definition_addref, definition_release, definition_iids, definition_name, definition_trust}, definition_get_length, definition_set_length, definition_get_max, definition_set_max, definition_get_min, definition_set_min, definition_get_actual};
HRESULT xaml_definition_bind_length(IInspectable *object, IXamlBinding *binding)
{
    IInspectable *definition = NULL; struct definition *d; HRESULT hr;
    if (!object || !binding) return E_INVALIDARG;
    hr = IInspectable_QueryInterface(object, &column_iid, (void **)&definition);
    if (FAILED(hr)) hr = IInspectable_QueryInterface(object, &row_iid, (void **)&definition);
    if (FAILED(hr)) return hr;
    if (definition->lpVtbl != &definition_vtbl.inspectable) { IInspectable_Release(definition); return E_NOINTERFACE; }
    d = from_definition(definition); IXamlBinding_AddRef(binding); if (d->length_binding) IXamlBinding_Release(d->length_binding); d->length_binding = binding;
    IInspectable_Release(definition); return S_OK;
}
struct definition_collection { IInspectable iface, view, iterable; LONG ref; BOOL row; struct definition **items; UINT32 count, version; struct xaml_element *parent; };
static const GUID collection_iid = {0x40134b2a,0x0c7d,0x485f,{0x92,0x51,0x03,0xef,0x35,0x14,0x44,0x85}};
static const GUID row_vector_iid = {0x62225981,0x7a0d,0x5d38,{0x80,0x88,0x7c,0x6b,0xb6,0xd9,0x59,0xbe}};
static const GUID column_vector_iid = {0x6e137874,0xdd39,0x5b4f,{0xa7,0xec,0x2e,0xa6,0x9e,0x4c,0x22,0x29}};
static const GUID row_view_iid = {0x27b5c835,0xb5ac,0x5f58,{0xa7,0x70,0xc7,0x39,0xf9,0xe6,0x66,0x5c}};
static const GUID column_view_iid = {0xd8eba449,0xe161,0x5108,{0xb4,0xfb,0x70,0xc2,0x42,0x4e,0xa1,0x98}};
static const GUID row_iterable_iid = {0xabef522a,0x7378,0x504f,{0x94,0x06,0x97,0xd9,0xf4,0x26,0x43,0xa7}};
static const GUID column_iterable_iid = {0xa99329f3,0x4130,0x55cc,{0xa4,0xf0,0xc2,0xba,0x43,0xca,0x07,0x35}};
static const GUID row_iterator_iid = {0x2655d45d,0x38c6,0x53f0,{0x87,0x19,0xf3,0xc3,0xa7,0x39,0xc1,0xf9}};
static const GUID column_iterator_iid = {0x264ebc1f,0xed90,0x528e,{0xbf,0x80,0xe9,0xf7,0xe0,0x2c,0x0e,0xe4}};
static struct definition_collection *from_collection(IInspectable *iface) { return CONTAINING_RECORD(iface, struct definition_collection, iface); }
static HRESULT WINAPI collection_query(IInspectable *iface, REFIID iid, void **out) { struct definition_collection *c = from_collection(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &collection_iid) || IsEqualGUID(iid, c->row ? &row_vector_iid : &column_vector_iid)) *out = iface; else if (IsEqualGUID(iid, c->row ? &row_view_iid : &column_view_iid)) *out = &c->view; else if (IsEqualGUID(iid, c->row ? &row_iterable_iid : &column_iterable_iid)) *out = &c->iterable; else return E_NOINTERFACE; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI collection_addref(IInspectable *iface) { return InterlockedIncrement(&from_collection(iface)->ref); }
static ULONG WINAPI collection_release(IInspectable *iface) { struct definition_collection *c = from_collection(iface); ULONG ref = InterlockedDecrement(&c->ref); if (!ref) { UINT32 i; for (i = 0; i < c->count; ++i) IInspectable_Release(&c->items[i]->iface); free(c->items); free(c); } return ref; }
static HRESULT WINAPI collection_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI collection_name(IInspectable *iface, HSTRING *out) { const WCHAR *name = from_collection(iface)->row ? L"Windows.UI.Xaml.Controls.RowDefinitionCollection" : L"Windows.UI.Xaml.Controls.ColumnDefinitionCollection"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI collection_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static BOOL collection_valid(struct definition_collection *c, IInspectable *object)
{ return object && object->lpVtbl == &definition_vtbl.inspectable && from_definition(object)->row == c->row; }
static void collection_invalidate(struct definition_collection *c) { ++c->version; if (c->parent) xaml_element_invalidate(c->parent); }
static HRESULT WINAPI collection_get(IInspectable *iface, UINT32 index, IInspectable **out)
{ struct definition_collection *c = from_collection(iface); if (!out) return E_POINTER; *out = NULL; if (index >= c->count) return E_BOUNDS; *out = &c->items[index]->iface; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI collection_size(IInspectable *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = from_collection(iface)->count; return S_OK; }
static HRESULT WINAPI collection_view(IInspectable *iface, IInspectable **out) { if (!out) return E_POINTER; *out = &from_collection(iface)->view; IInspectable_AddRef(iface); return S_OK; }
static HRESULT WINAPI collection_index(IInspectable *iface, IInspectable *value, UINT32 *index, boolean *found)
{ struct definition_collection *c = from_collection(iface); UINT32 i; if (!index || !found) return E_POINTER; *index = 0; *found = FALSE; for (i = 0; i < c->count; ++i) if (&c->items[i]->iface == value) { *index = i; *found = TRUE; break; } return S_OK; }
static HRESULT WINAPI collection_set(IInspectable *iface, UINT32 index, IInspectable *value)
{ struct definition_collection *c = from_collection(iface); struct definition *old; if (index >= c->count) return E_BOUNDS; if (!collection_valid(c, value)) return E_INVALIDARG; old = c->items[index]; IInspectable_AddRef(value); c->items[index] = from_definition(value); IInspectable_Release(&old->iface); collection_invalidate(c); return S_OK; }
static HRESULT WINAPI collection_insert(IInspectable *iface, UINT32 index, IInspectable *value)
{ struct definition_collection *c = from_collection(iface); struct definition **items; if (index > c->count) return E_BOUNDS; if (!collection_valid(c, value)) return E_INVALIDARG; if (c->count == ~(UINT32)0 || !(items = realloc(c->items, ((SIZE_T)c->count + 1) * sizeof(*items)))) return E_OUTOFMEMORY; c->items = items; memmove(items + index + 1, items + index, (c->count - index) * sizeof(*items)); items[index] = from_definition(value); IInspectable_AddRef(value); ++c->count; collection_invalidate(c); return S_OK; }
static HRESULT WINAPI collection_remove(IInspectable *iface, UINT32 index)
{ struct definition_collection *c = from_collection(iface); struct definition *old; if (index >= c->count) return E_BOUNDS; old = c->items[index]; memmove(c->items + index, c->items + index + 1, (c->count - index - 1) * sizeof(*c->items)); --c->count; IInspectable_Release(&old->iface); collection_invalidate(c); return S_OK; }
static HRESULT WINAPI collection_append(IInspectable *iface, IInspectable *value) { return collection_insert(iface, from_collection(iface)->count, value); }
static HRESULT WINAPI collection_remove_end(IInspectable *iface) { struct definition_collection *c = from_collection(iface); return c->count ? collection_remove(iface, c->count - 1) : E_BOUNDS; }
static HRESULT WINAPI collection_clear(IInspectable *iface)
{ struct definition_collection *c = from_collection(iface); UINT32 i; for (i = 0; i < c->count; ++i) IInspectable_Release(&c->items[i]->iface); c->count = 0; collection_invalidate(c); return S_OK; }
static HRESULT WINAPI collection_many(IInspectable *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual)
{ struct definition_collection *c = from_collection(iface); UINT32 i, count; if (!actual || (capacity && !items)) return E_POINTER; *actual = 0; if (start > c->count) return E_BOUNDS; count = min(capacity, c->count - start); for (i = 0; i < count; ++i) { items[i] = &c->items[start + i]->iface; IInspectable_AddRef(items[i]); } *actual = count; return S_OK; }
static HRESULT WINAPI collection_replace(IInspectable *iface, UINT32 count, IInspectable **values)
{ struct definition_collection *c = from_collection(iface); struct definition **items = NULL; UINT32 i; if (count && !values) return E_POINTER; for (i = 0; i < count; ++i) if (!collection_valid(c, values[i])) return E_INVALIDARG; if (count && !(items = malloc((SIZE_T)count * sizeof(*items)))) return E_OUTOFMEMORY; for (i = 0; i < count; ++i) { items[i] = from_definition(values[i]); IInspectable_AddRef(values[i]); } for (i = 0; i < c->count; ++i) IInspectable_Release(&c->items[i]->iface); free(c->items); c->items = items; c->count = count; collection_invalidate(c); return S_OK; }
static const struct definition_collection_vtbl
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get)(IInspectable *, UINT32, IInspectable **);
    HRESULT (WINAPI *size)(IInspectable *, UINT32 *);
    HRESULT (WINAPI *view)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *index)(IInspectable *, IInspectable *, UINT32 *, boolean *);
    HRESULT (WINAPI *set)(IInspectable *, UINT32, IInspectable *);
    HRESULT (WINAPI *insert)(IInspectable *, UINT32, IInspectable *);
    HRESULT (WINAPI *remove)(IInspectable *, UINT32);
    HRESULT (WINAPI *append)(IInspectable *, IInspectable *);
    HRESULT (WINAPI *remove_end)(IInspectable *);
    HRESULT (WINAPI *clear)(IInspectable *);
    HRESULT (WINAPI *many)(IInspectable *, UINT32, UINT32, IInspectable **, UINT32 *);
    HRESULT (WINAPI *replace)(IInspectable *, UINT32, IInspectable **);
} collection_vtbl = {{collection_query, collection_addref, collection_release, collection_iids, collection_name, collection_trust},
    collection_get, collection_size, collection_view, collection_index, collection_set, collection_insert,
    collection_remove, collection_append, collection_remove_end, collection_clear, collection_many, collection_replace};
DEFINE_IINSPECTABLE_(definition_view, IInspectable, struct definition_collection, from_view, view, &impl->iface)
static HRESULT WINAPI view_get(IInspectable *iface, UINT32 index, IInspectable **out) { return collection_get(&from_view(iface)->iface, index, out); }
static HRESULT WINAPI view_size(IInspectable *iface, UINT32 *out) { return collection_size(&from_view(iface)->iface, out); }
static HRESULT WINAPI view_index(IInspectable *iface, IInspectable *value, UINT32 *index, boolean *found) { return collection_index(&from_view(iface)->iface, value, index, found); }
static HRESULT WINAPI view_many(IInspectable *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual) { return collection_many(&from_view(iface)->iface, start, capacity, items, actual); }
static const struct definition_view_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get)(IInspectable *, UINT32, IInspectable **); HRESULT (WINAPI *size)(IInspectable *, UINT32 *); HRESULT (WINAPI *index)(IInspectable *, IInspectable *, UINT32 *, boolean *); HRESULT (WINAPI *many)(IInspectable *, UINT32, UINT32, IInspectable **, UINT32 *); } view_vtbl =
    {{definition_view_QueryInterface, definition_view_AddRef, definition_view_Release, definition_view_GetIids, definition_view_GetRuntimeClassName, definition_view_GetTrustLevel}, view_get, view_size, view_index, view_many};
struct definition_iterator { IInspectable iface; LONG ref; struct definition_collection *collection; UINT32 index, version; };
static struct definition_iterator *from_iterator(IInspectable *iface) { return CONTAINING_RECORD(iface, struct definition_iterator, iface); }
static HRESULT WINAPI iterator_query(IInspectable *iface, REFIID iid, void **out) { struct definition_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, it->collection->row ? &row_iterator_iid : &column_iterator_iid)) return E_NOINTERFACE; *out = iface; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI iterator_addref(IInspectable *iface) { return InterlockedIncrement(&from_iterator(iface)->ref); }
static ULONG WINAPI iterator_release(IInspectable *iface) { struct definition_iterator *it = from_iterator(iface); ULONG ref = InterlockedDecrement(&it->ref); if (!ref) { IInspectable_Release(&it->collection->iface); free(it); } return ref; }
static HRESULT WINAPI iterator_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_name(IInspectable *iface, HSTRING *out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI iterator_current(IInspectable *iface, IInspectable **out) { struct definition_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = NULL; if (it->version != it->collection->version) return E_CHANGED_STATE; return collection_get(&it->collection->iface, it->index, out); }
static HRESULT WINAPI iterator_has(IInspectable *iface, boolean *out) { struct definition_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = FALSE; if (it->version != it->collection->version) return E_CHANGED_STATE; *out = it->index < it->collection->count; return S_OK; }
static HRESULT WINAPI iterator_next(IInspectable *iface, boolean *out) { struct definition_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = FALSE; if (it->version != it->collection->version) return E_CHANGED_STATE; if (it->index < it->collection->count) ++it->index; *out = it->index < it->collection->count; return S_OK; }
static HRESULT WINAPI iterator_many(IInspectable *iface, UINT32 capacity, IInspectable **items, UINT32 *actual) { struct definition_iterator *it = from_iterator(iface); HRESULT hr; if (!actual) return E_POINTER; *actual = 0; if (it->version != it->collection->version) return E_CHANGED_STATE; hr = collection_many(&it->collection->iface, it->index, capacity, items, actual); if (SUCCEEDED(hr)) it->index += *actual; return hr; }
static const struct definition_iterator_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *current)(IInspectable *, IInspectable **); HRESULT (WINAPI *has)(IInspectable *, boolean *); HRESULT (WINAPI *next)(IInspectable *, boolean *); HRESULT (WINAPI *many)(IInspectable *, UINT32, IInspectable **, UINT32 *); } iterator_vtbl =
    {{iterator_query, iterator_addref, iterator_release, iterator_iids, iterator_name, iterator_trust}, iterator_current, iterator_has, iterator_next, iterator_many};
DEFINE_IINSPECTABLE_(definition_iterable, IInspectable, struct definition_collection, from_iterable, iterable, &impl->iface)
static HRESULT WINAPI iterable_first(IInspectable *iface, IInspectable **out)
{ struct definition_collection *c = from_iterable(iface); struct definition_iterator *it; if (!out) return E_POINTER; *out = NULL; if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY; it->iface.lpVtbl = &iterator_vtbl.inspectable; it->ref = 1; it->collection = c; it->version = c->version; IInspectable_AddRef(&c->iface); *out = &it->iface; return S_OK; }
static const struct definition_iterable_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *first)(IInspectable *, IInspectable **); } iterable_vtbl =
    {{definition_iterable_QueryInterface, definition_iterable_AddRef, definition_iterable_Release, definition_iterable_GetIids, definition_iterable_GetRuntimeClassName, definition_iterable_GetTrustLevel}, iterable_first};
HRESULT xaml_grid_add_definition(IInspectable *collection, IInspectable *object)
{
    IInspectable *checked; HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(collection, &collection_iid, (void **)&checked))) return hr;
    hr = collection_append(checked, object);
    IInspectable_Release(checked); return hr;
}
static HRESULT create_collection(BOOL row, struct xaml_element *parent, struct definition_collection **out) { struct definition_collection *c; if (!(c = calloc(1, sizeof(*c)))) return E_OUTOFMEMORY; c->iface.lpVtbl = &collection_vtbl.inspectable; c->view.lpVtbl = &view_vtbl.inspectable; c->iterable.lpVtbl = &iterable_vtbl.inspectable; c->ref = 1; c->row = row; c->parent = parent; *out = c; return S_OK; }
struct grid;
struct state_binding { struct state_binding *next, *metadata_next; struct grid *grid; struct xaml_element *element; struct xaml_state_layer *layer; IInspectable *owner; struct definition *definition; struct definition_layer *definition_layer; enum xaml_state_property kind; union xaml_state_value value; HSTRING metadata_type, metadata_name; IInspectable *metadata_value, *metadata_base; BOOL metadata_applied; };
struct active_state { struct active_state *next; UINT32 group; HSTRING name; struct state_binding *bindings; };
struct adaptive_state { HSTRING name; UINT32 group; DOUBLE width, height; IAdaptiveTrigger *trigger; IInspectable *custom; };
struct swap_panel_native;
struct swap_panel_native_vtbl { HRESULT (WINAPI *QueryInterface)(struct swap_panel_native *, REFIID, void **); ULONG (WINAPI *AddRef)(struct swap_panel_native *); ULONG (WINAPI *Release)(struct swap_panel_native *); HRESULT (WINAPI *SetSwapChain)(struct swap_panel_native *, IUnknown *); };
struct swap_panel_native { const struct swap_panel_native_vtbl *lpVtbl; };
static const GUID swap_panel_native_iid = {0xf92f19d2,0x3ade,0x45a6,{0xa2,0x0c,0xf6,0xf1,0xea,0x90,0x55,0x4b}};
struct scale_handler { struct scale_handler *next; IUnknown *handler; INT64 token; };
struct grid { struct swap_panel_native native; SRWLOCK swap_lock; IUnknown *swapchain; HWND swap_window; struct scale_handler *scale_handlers; INT64 next_scale_token; FLOAT scale_x, scale_y; IGrid iface; ISwapChainPanel swap_panel; BOOL is_swap_panel; IGrid2 grid2; IPanel panel; struct xaml_element element; struct weak_reference_source weak_source; __x_ABI_CWine_CXaml_CXamlThickness border_thickness, padding; __x_ABI_CWine_CXaml_CXamlCornerRadius corner_radius; IElementVector *children; struct definition_collection *rows, *columns; IInspectable *background, *border_brush, *framework_inner, *framework, *dependency, *named_groups; IWeakReference *background_owner; BYTE *visual_states; UINT32 visual_states_size, visual_states_section, visual_states_offset; struct active_state *active_states; struct state_binding *metadata_layers; struct adaptive_state *adaptive; UINT32 adaptive_count; BOOL changing_state; };
static const IGridVtbl grid_vtbl;
HRESULT xaml_visual_state_host(IInspectable *target, BOOL create, IInspectable **out)
{
    IGrid *grid = NULL; IInspectable *ui = NULL, *host = NULL, *host_ui = NULL; struct xaml_element *element, *host_element; HRESULT hr;
    if (!target || !out) return E_INVALIDARG;
    *out = NULL;
    if (SUCCEEDED(IInspectable_QueryInterface(target, &IID_IGrid, (void **)&grid))) { *out = (IInspectable *)grid; return S_OK; }
    if (FAILED(hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) { hr = E_NOINTERFACE; goto done; }
    if (!element->visual_state_host && create)
    {
        hr = IActivationFactory_ActivateInstance(xaml_grid_factory, &host);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(host, &xaml_iid_ui_element, (void **)&host_ui);
        if (SUCCEEDED(hr))
        {
            host_element = xaml_element_from_interface(host_ui);
            if (!host_element) hr = E_NOINTERFACE;
            else { host_element->parent = element; element->visual_state_host = host; host = NULL; }
        }
        if (FAILED(hr)) goto done;
    }
    if (!element->visual_state_host) { hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND); goto done; }
    *out = element->visual_state_host; IInspectable_AddRef(*out); hr = S_OK;
done:
    if (host_ui) IInspectable_Release(host_ui);
    if (host) IInspectable_Release(host);
    IInspectable_Release(ui); return hr;
}
static BOOL same_metadata_property(struct state_binding *a, struct state_binding *b)
{
    INT32 comparison;
    return a->owner == b->owner && SUCCEEDED(WindowsCompareStringOrdinal(a->metadata_name, b->metadata_name, &comparison)) && !comparison;
}
static void free_state(struct active_state *state)
{
    struct state_binding *binding, *next;
    if (!state) return;
    for (binding = state->bindings; binding; binding = next)
    {
        next = binding->next;
        if (binding->definition_layer)
        {
            struct definition_layer **cursor;
            for (cursor = &binding->definition->layers; *cursor && *cursor != binding->definition_layer; cursor = &(*cursor)->next) ;
            if (*cursor) *cursor = (*cursor)->next;
            free(binding->definition_layer); definition_update(binding->definition);
        }
        else if (binding->metadata_type)
        {
            if (binding->metadata_applied)
            {
                struct state_binding **cursor, *effective;
                for (cursor = &binding->grid->metadata_layers; *cursor && *cursor != binding; cursor = &(*cursor)->metadata_next) ;
                if (*cursor) *cursor = binding->metadata_next;
                for (effective = binding->grid->metadata_layers; effective && !same_metadata_property(effective, binding); effective = effective->metadata_next) ;
                if (FAILED(xaml_set_metadata_property(binding->metadata_type, binding->metadata_name, binding->owner,
                        effective ? effective->metadata_value : binding->metadata_base))) WARN("failed to restore visual state property\n");
            }
            WindowsDeleteString(binding->metadata_type); WindowsDeleteString(binding->metadata_name);
            if (binding->metadata_value) IInspectable_Release(binding->metadata_value);
            if (binding->metadata_base) IInspectable_Release(binding->metadata_base);
        }
        else xaml_element_remove_state_layer(binding->element, binding->layer);
        if (binding->owner) IInspectable_Release(binding->owner);
        free(binding);
    }
    WindowsDeleteString(state->name); free(state);
}
static void clear_states(struct grid *grid)
{
    struct active_state *state, *next;
    for (state = grid->active_states; state; state = next) { next = state->next; free_state(state); }
    grid->active_states = NULL;
}
static struct grid *from_grid(IGrid *iface) { return CONTAINING_RECORD(iface, struct grid, iface); }
static HRESULT WINAPI grid_query(IGrid *iface, REFIID iid, void **out)
{ struct grid *g = from_grid(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IGrid)) *out = iface; else if (g->is_swap_panel && IsEqualGUID(iid, &IID_ISwapChainPanel)) *out = &g->swap_panel; else if (g->is_swap_panel && IsEqualGUID(iid, &swap_panel_native_iid)) *out = &g->native; else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &g->weak_source.IWeakReferenceSource_iface; else if (IsEqualGUID(iid, &IID_IPanel)) *out = &g->panel; else if (IsEqualGUID(iid, &IID_IGrid2)) *out = &g->grid2; else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(g->framework_inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = g->framework; else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(g->framework_inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = g->dependency; else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &g->element.ui; else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &g->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &g->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &g->element.ui7; else return E_NOINTERFACE; IGrid_AddRef(iface); return S_OK; }
static ULONG WINAPI grid_addref(IGrid *iface) { return weak_reference_strong_add_ref(&from_grid(iface)->weak_source); }
static ULONG WINAPI grid_release(IGrid *iface) { struct grid *g = from_grid(iface); ULONG ref = weak_reference_strong_release(&g->weak_source); if (!ref) { UINT32 i; struct scale_handler *h, *next; if (g->swap_window) ShowWindow(g->swap_window, SW_HIDE); if (g->swapchain) IUnknown_Release(g->swapchain); for (h = g->scale_handlers; h; h = next) { next = h->next; IUnknown_Release(h->handler); free(h); } clear_states(g); for (i = 0; i < g->adaptive_count; ++i) { WindowsDeleteString(g->adaptive[i].name); if (g->adaptive[i].trigger) IAdaptiveTrigger_Release(g->adaptive[i].trigger); if (g->adaptive[i].custom) IInspectable_Release(g->adaptive[i].custom); } free(g->adaptive); xaml_element_vector_detach(g->children); IElementVector_Release(g->children); g->rows->parent = g->columns->parent = NULL; IInspectable_Release(&g->rows->iface); IInspectable_Release(&g->columns->iface); if (g->background) IInspectable_Release(g->background); if (g->border_brush) IInspectable_Release(g->border_brush); if (g->background_owner) IWeakReference_Release(g->background_owner); if (g->named_groups) IInspectable_Release(g->named_groups); if (g->framework_inner) IInspectable_Release(g->framework_inner); xaml_element_cleanup(&g->element); free(g->visual_states); free(g); } return ref; }
HRESULT xaml_grid_set_named_groups(IInspectable *object, IInspectable *groups)
{
    IGrid *iface; struct grid *g; IInspectable *old; HRESULT hr;
    if (!object || !groups) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface); IInspectable_AddRef(groups); old = g->named_groups; g->named_groups = groups;
    if (old) IInspectable_Release(old);
    IGrid_Release(iface); return S_OK;
}
HRESULT xaml_grid_get_named_groups(IInspectable *object, IInspectable **groups)
{
    IGrid *iface; struct grid *g; HRESULT hr;
    if (!object || !groups) return E_INVALIDARG;
    *groups = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (!g->named_groups) hr = xaml_visual_vector_create(TRUE, &g->named_groups);
    if (SUCCEEDED(hr)) { *groups = g->named_groups; IInspectable_AddRef(*groups); }
    IGrid_Release(iface); return hr;
}
HRESULT xaml_grid_set_visual_states(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset)
{
    IGrid *iface; struct grid *g; BYTE *copy; HRESULT hr;
    if (!object || !data || !size) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    if (!(copy = malloc(size))) { IGrid_Release(iface); return E_OUTOFMEMORY; }
    memcpy(copy, data, size); g = from_grid(iface);
    if (g->changing_state) { free(copy); IGrid_Release(iface); return E_NOTIMPL; }
    clear_states(g); free(g->visual_states); g->visual_states = copy;
    g->visual_states_size = size; g->visual_states_section = section; g->visual_states_offset = metadata_offset; IGrid_Release(iface); return S_OK;
}
HRESULT xaml_grid_set_adaptive_states(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                      IInspectable *root, IInspectable *application, IComponentConnector *connector)
{
    struct adaptive_state *states = NULL, *next;
    IGrid *iface;
    struct grid *g;
    HSTRING name = NULL;
    UINT32 ordinal, count = 0, connection, group, i;
    BOOL is_group;
    DOUBLE width, height;
    IAdaptiveTrigger *trigger = NULL;
    IInspectable *custom = NULL;
    HRESULT hr;
    if (!object || !data || !root || !application) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (g->changing_state) { IGrid_Release(iface); return E_ILLEGAL_METHOD_CALL; }
    for (ordinal = 0; ordinal < 8192; ++ordinal)
    {
        hr = xaml_xbf_named_state_connection(data, size, section, metadata_offset, ordinal, &name, &connection, &group, &is_group);
        if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS)) { hr = S_OK; break; }
        if (FAILED(hr)) break;
        if (is_group) { WindowsDeleteString(name); name = NULL; continue; }
        hr = xaml_xbf_connect_adaptive_trigger(data, size, section, name, root, application, connector, &trigger);
        if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) { WindowsDeleteString(name); name = NULL; hr = S_OK; continue; }
        if (hr == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED))
        {
            hr = xaml_xbf_connect_custom_trigger(data, size, section, name, root, application, connector, &custom);
            if (SUCCEEDED(hr)) hr = xaml_state_trigger_attach(custom, object);
        }
        if (FAILED(hr)) break;
        if (!(next = realloc(states, ((SIZE_T)count + 1) * sizeof(*states)))) { hr = E_OUTOFMEMORY; break; }
        states = next; states[count].name = name; name = NULL;
        width = height = 0;
        if (trigger) { IAdaptiveTrigger_get_MinWindowWidth(trigger, &width); IAdaptiveTrigger_get_MinWindowHeight(trigger, &height); }
        states[count].group = group; states[count].width = width; states[count].height = height; states[count].trigger = trigger; states[count].custom = custom; trigger = NULL; custom = NULL; ++count;
        TRACE("adaptive state %s group %u min %.2f x %.2f\n", debugstr_hstring(states[count - 1].name), group, width, height);
    }
    if (ordinal == 8192 && SUCCEEDED(hr)) hr = E_NOTIMPL;
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < g->adaptive_count; ++i) { WindowsDeleteString(g->adaptive[i].name); if (g->adaptive[i].trigger) IAdaptiveTrigger_Release(g->adaptive[i].trigger); if (g->adaptive[i].custom) IInspectable_Release(g->adaptive[i].custom); }
        free(g->adaptive); g->adaptive = states; g->adaptive_count = count; states = NULL; count = 0;
    }
    for (i = 0; i < count; ++i) { WindowsDeleteString(states[i].name); if (states[i].trigger) IAdaptiveTrigger_Release(states[i].trigger); if (states[i].custom) IInspectable_Release(states[i].custom); }
    if (trigger) IAdaptiveTrigger_Release(trigger);
    if (custom) IInspectable_Release(custom);
    free(states); WindowsDeleteString(name); IGrid_Release(iface);
    return hr;
}
HRESULT xaml_grid_find_visual_state(IInspectable *object, HSTRING name, UINT32 *group, UINT32 **setters, UINT32 *setter_count, BOOL *has_transitions)
{
    IGrid *iface;
    struct grid *g;
    HRESULT hr;
    if (!object || !group || !setters || !setter_count || !has_transitions) return E_INVALIDARG;
    *group = 0; *setters = NULL; *setter_count = 0; *has_transitions = FALSE;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    hr = g->visual_states ? xaml_xbf_find_visual_state(g->visual_states, g->visual_states_size,
            g->visual_states_section, g->visual_states_offset, name, group, setters, setter_count, has_transitions) : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    IGrid_Release(iface);
    return hr;
}
HRESULT xaml_grid_read_visual_setter(IInspectable *object, UINT32 offset, HSTRING *target, IInspectable **value)
{
    IGrid *iface;
    struct grid *g;
    HRESULT hr;
    if (!object || !target || !value) return E_INVALIDARG;
    *target = NULL; *value = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    hr = g->visual_states ? xaml_xbf_read_visual_setter(g->visual_states, g->visual_states_size,
            g->visual_states_section, offset, object, target, value) : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    IGrid_Release(iface);
    return hr;
}
HRESULT xaml_grid_resolve_visual_setter(IInspectable *object, UINT32 offset, IInspectable **target,
                                        HSTRING *property, IInspectable **value)
{
    IGrid *iface;
    struct grid *g;
    HSTRING path = NULL, target_name = NULL, property_name = NULL;
    IInspectable *resolved = NULL, *setter_value = NULL;
    const WCHAR *text, *dot;
    UINT32 length;
    HRESULT hr;
    if (!object || !target || !property || !value) return E_INVALIDARG;
    *target = NULL; *property = NULL; *value = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (!g->visual_states) { hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND); goto done; }
    if (FAILED(hr = xaml_xbf_read_visual_setter(g->visual_states, g->visual_states_size,
            g->visual_states_section, offset, object, &path, &setter_value))) goto done;
    text = WindowsGetStringRawBuffer(path, &length);
    dot = wcschr(text, '.');
    if (wcslen(text) != length || !dot || dot == text || !dot[1] || wcschr(text, '/'))
    { TRACE("unsupported visual setter path %s\n", debugstr_hstring(path)); hr = E_NOTIMPL; goto done; }
    if (FAILED(hr = WindowsCreateString(text, dot - text, &target_name))) goto done;
    if (dot[1] == '(' && length > (UINT32)(dot + 2 - text) && text[length - 1] == ')')
        hr = WindowsCreateString(dot + 2, length - (dot + 2 - text) - 1, &property_name);
    else if (wcschr(dot + 1, '.') || wcschr(dot + 1, '(') || wcschr(dot + 1, ')')) hr = E_NOTIMPL;
    else hr = WindowsCreateString(dot + 1, length - (dot + 1 - text), &property_name);
    if (FAILED(hr)) goto done;
    if (FAILED(hr = xaml_find_name(&g->element, target_name, &resolved))) { TRACE("visual setter target %s lookup failed %#lx\n", debugstr_hstring(path), hr); goto done; }
    if (!resolved) { TRACE("visual setter target %s not found\n", debugstr_hstring(path)); hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND); goto done; }
    *target = resolved; resolved = NULL; *property = property_name; property_name = NULL;
    *value = setter_value; setter_value = NULL; hr = S_OK;
done:
    if (resolved) IInspectable_Release(resolved);
    if (setter_value) IInspectable_Release(setter_value);
    WindowsDeleteString(path); WindowsDeleteString(target_name); WindowsDeleteString(property_name);
    IGrid_Release(iface);
    return hr;
}
static HRESULT visual_state_value(HSTRING property, IInspectable *object, enum xaml_state_property *kind,
                                  union xaml_state_value *value)
{
    IPropertyValue *boxed = NULL;
    IThicknessReference *reference = NULL;
    HSTRING text = NULL;
    const WCHAR *p, *name = WindowsGetStringRawBuffer(property, NULL);
    WCHAR *end;
    DOUBLE sides[4];
    UINT32 count = 0, length;
    HRESULT hr;
    if (!wcscmp(name, L"Margin") || !wcscmp(name, L"Padding"))
    {
        *kind = !wcscmp(name, L"Margin") ? XAML_STATE_MARGIN : XAML_STATE_PADDING;
        if (SUCCEEDED(IInspectable_QueryInterface(object, &IID_IThicknessReference, (void **)&reference)))
        { hr = IThicknessReference_get_Value(reference, &value->margin); IThicknessReference_Release(reference); return hr; }
    }
    else if (!wcscmp(name, L"Visibility")) *kind = XAML_STATE_VISIBILITY;
    else if (!wcscmp(name, L"FontWeight")) *kind = XAML_STATE_TEXT_WEIGHT;
    else if (!wcscmp(name, L"IsTextSelectionEnabled")) *kind = XAML_STATE_TEXT_SELECTION;
    else if (!wcscmp(name, L"FontSize")) *kind = XAML_STATE_FONT_SIZE;
    else if (!wcscmp(name, L"Grid.Row")) *kind = XAML_STATE_GRID_ROW;
    else if (!wcscmp(name, L"Grid.Column")) *kind = XAML_STATE_GRID_COLUMN;
    else if (!wcscmp(name, L"Grid.RowSpan")) *kind = XAML_STATE_GRID_ROW_SPAN;
    else if (!wcscmp(name, L"Grid.ColumnSpan")) *kind = XAML_STATE_GRID_COLUMN_SPAN;
    else return E_NOTIMPL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IPropertyValue, (void **)&boxed))) return hr;
    if (*kind >= XAML_STATE_GRID_ROW && *kind <= XAML_STATE_GRID_COLUMN_SPAN)
    {
        hr = IPropertyValue_GetInt32(boxed, &value->integer);
        if (SUCCEEDED(hr))
        {
            IPropertyValue_Release(boxed);
            return value->integer >= (*kind >= XAML_STATE_GRID_ROW_SPAN ? 1 : 0) ? S_OK : E_INVALIDARG;
        }
    }
    if (*kind == XAML_STATE_FONT_SIZE)
    {
        FLOAT single;
        hr = IPropertyValue_GetDouble(boxed, &value->number);
        if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) value->number = single;
        if (SUCCEEDED(hr)) { IPropertyValue_Release(boxed); return isfinite(value->number) && value->number > 0 ? S_OK : E_INVALIDARG; }
    }
    if (*kind == XAML_STATE_TEXT_SELECTION)
    {
        boolean selected;
        hr = IPropertyValue_GetBoolean(boxed, &selected);
        if (SUCCEEDED(hr)) { value->integer = selected; IPropertyValue_Release(boxed); return S_OK; }
    }
    if (*kind == XAML_STATE_VISIBILITY && SUCCEEDED(hr = IPropertyValue_GetInt32(boxed, &value->visibility)))
    { IPropertyValue_Release(boxed); return value->visibility == 0 || value->visibility == 1 ? S_OK : E_INVALIDARG; }
    hr = IPropertyValue_GetString(boxed, &text);
    IPropertyValue_Release(boxed);
    if (FAILED(hr)) return hr;
    p = WindowsGetStringRawBuffer(text, &length);
    if (wcslen(p) != length) { WindowsDeleteString(text); return E_INVALIDARG; }
    if (*kind >= XAML_STATE_GRID_ROW && *kind <= XAML_STATE_GRID_COLUMN_SPAN)
    {
        LONG parsed = wcstol(p, &end, 10);
        if (end == p || *end || parsed < (*kind >= XAML_STATE_GRID_ROW_SPAN ? 1 : 0) || parsed > INT_MAX) hr = E_INVALIDARG;
        else value->integer = parsed;
    }
    else if (*kind == XAML_STATE_FONT_SIZE)
    {
        value->number = wcstod(p, &end);
        if (end == p || *end || !isfinite(value->number) || value->number <= 0) hr = E_INVALIDARG;
    }
    else if (*kind == XAML_STATE_TEXT_WEIGHT)
    {
        UINT16 weight;
        hr = xaml_parse_font_weight(text, &weight);
        if (SUCCEEDED(hr)) value->integer = weight;
    }
    else if (*kind == XAML_STATE_TEXT_SELECTION)
    {
        if (!wcsicmp(p, L"True")) value->integer = TRUE;
        else if (!wcsicmp(p, L"False")) value->integer = FALSE;
        else hr = E_INVALIDARG;
    }
    else if (*kind == XAML_STATE_VISIBILITY)
    {
        if (!wcscmp(p, L"Visible")) value->visibility = 0;
        else if (!wcscmp(p, L"Collapsed")) value->visibility = 1;
        else hr = E_INVALIDARG;
    }
    else
    {
        while (*p && count < ARRAY_SIZE(sides))
        {
            BOOL whitespace = FALSE;
            sides[count] = wcstod(p, &end);
            if (end == p || !isfinite(sides[count])) { hr = E_INVALIDARG; break; }
            ++count; p = end;
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') { whitespace = TRUE; ++p; }
            if (!*p) break;
            if (*p == ',') ++p;
            else if (!whitespace) { hr = E_INVALIDARG; break; }
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
            if (!*p) { hr = E_INVALIDARG; break; }
        }
        if (SUCCEEDED(hr) && (*p || !count)) hr = E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            value->margin.left = sides[0]; value->margin.top = count == 1 ? sides[0] : sides[1];
            value->margin.right = count == 4 ? sides[2] : sides[0];
            value->margin.bottom = count == 4 ? sides[3] : value->margin.top;
        }
    }
    WindowsDeleteString(text); return hr;
}

static HRESULT definition_state_value(IInspectable *target, HSTRING property, IInspectable *value,
                                      struct state_binding *binding)
{
    struct definition_layer *layer;
    IGridLengthReference *length = NULL;
    IPropertyValue *boxed = NULL;
    HSTRING string = NULL;
    const WCHAR *name = WindowsGetStringRawBuffer(property, NULL), *text;
    WCHAR *end;
    DOUBLE number;
    FLOAT single;
    INT32 integer;
    HRESULT hr;
    if (target->lpVtbl != &definition_vtbl.inspectable) return E_NOINTERFACE;
    if (!(layer = calloc(1, sizeof(*layer)))) return E_OUTOFMEMORY;
    if ((!wcscmp(name, L"Width") && !from_definition(target)->row) ||
        (!wcscmp(name, L"Height") && from_definition(target)->row))
    {
        hr = IInspectable_QueryInterface(value, &IID_IGridLengthReference, (void **)&length);
        if (SUCCEEDED(hr)) { hr = IGridLengthReference_get_Value(length, &layer->length); IGridLengthReference_Release(length); }
        else
        {
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(boxed, &string);
            if (SUCCEEDED(hr))
            {
                text = WindowsGetStringRawBuffer(string, NULL);
                if (!wcscmp(text, L"Auto")) { layer->length.value = 1; layer->length.unit = 0; }
                else if (!wcscmp(text, L"*")) { layer->length.value = 1; layer->length.unit = 2; }
                else
                {
                    number = wcstod(text, &end);
                    if (end == text || !isfinite(number) || number < 0 || (*end && (end[0] != '*' || end[1]))) hr = E_INVALIDARG;
                    else { layer->length.value = number; layer->length.unit = *end == '*' ? 2 : 1; }
                }
            }
        }
    }
    else if ((!wcscmp(name, L"MinWidth") && !from_definition(target)->row) || (!wcscmp(name, L"MinHeight") && from_definition(target)->row) ||
             (!wcscmp(name, L"MaxWidth") && !from_definition(target)->row) || (!wcscmp(name, L"MaxHeight") && from_definition(target)->row))
    {
        layer->property = name[1] == 'i' ? 1 : 2;
        hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
        if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetDouble(boxed, &layer->number);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) layer->number = single;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetInt32(boxed, &integer))) layer->number = integer;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetString(boxed, &string)))
            {
                text = WindowsGetStringRawBuffer(string, NULL); layer->number = wcstod(text, &end);
                if (end == text || *end) hr = E_INVALIDARG;
            }
        }
        if (SUCCEEDED(hr) && (!isfinite(layer->number) || layer->number < 0)) hr = E_INVALIDARG;
    }
    else hr = E_NOTIMPL;
    if (boxed) IPropertyValue_Release(boxed);
    WindowsDeleteString(string);
    if (FAILED(hr)) { free(layer); return hr; }
    binding->definition = from_definition(target); binding->definition_layer = layer;
    binding->owner = target; IInspectable_AddRef(target);
    return S_OK;
}

static HRESULT metadata_state_value(struct grid *grid, IInspectable *target, HSTRING name, IInspectable *value,
                                    struct state_binding *binding)
{
    IInspectable *application = NULL, *base = NULL;
    IXamlMetadataProvider *provider = NULL;
    ICustomPropertyProvider *custom_provider = NULL;
    IXamlType *type = NULL;
    IXamlMember *member = NULL;
    struct state_binding *existing;
    HSTRING class_name = NULL;
    HRESULT hr = IInspectable_GetRuntimeClassName(target, &class_name);
    if (SUCCEEDED(hr) && SUCCEEDED(IInspectable_QueryInterface(target, &IID_ICustomPropertyProvider, (void **)&custom_provider)))
    {
        TypeName runtime_type = {0};
        if (SUCCEEDED(ICustomPropertyProvider_get_Type(custom_provider, &runtime_type)) && !WindowsIsStringEmpty(runtime_type.Name))
        { WindowsDeleteString(class_name); class_name = runtime_type.Name; runtime_type.Name = NULL; }
        WindowsDeleteString(runtime_type.Name);
    }
    if (SUCCEEDED(hr))
    {
        const WCHAR *raw = WindowsGetStringRawBuffer(class_name, NULL), *comma = wcschr(raw, ',');
        if (comma)
        {
            HSTRING unqualified;
            hr = WindowsCreateString(raw, comma - raw, &unqualified);
            if (SUCCEEDED(hr)) { WindowsDeleteString(class_name); class_name = unqualified; }
        }
    }
    if (SUCCEEDED(hr)) hr = xaml_lifecycle_get_application(&application);
    if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&provider);
    if (SUCCEEDED(hr)) hr = IXamlMetadataProvider_GetXamlTypeByFullName(provider, class_name, &type);
    if (SUCCEEDED(hr) && !type) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IXamlType_GetMember(type, name, &member);
    if (SUCCEEDED(hr) && !member) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IXamlMember_GetValue(member, target, &base);
    TRACE("visual metadata %s.%s target %p type %p member %p result %#lx\n", debugstr_hstring(class_name), debugstr_hstring(name), target, type, member, hr);
    if (SUCCEEDED(hr))
    {
        binding->grid = grid; binding->owner = target; IInspectable_AddRef(target);
        binding->metadata_type = class_name; class_name = NULL;
        hr = WindowsDuplicateString(name, &binding->metadata_name);
        if (SUCCEEDED(hr))
        {
            binding->metadata_value = value; IInspectable_AddRef(value);
            for (existing = grid->metadata_layers; existing && !same_metadata_property(existing, binding); existing = existing->metadata_next) ;
            binding->metadata_base = existing ? existing->metadata_base : base;
            if (binding->metadata_base) IInspectable_AddRef(binding->metadata_base);
        }
    }
    if (base) IInspectable_Release(base);
    if (member) IXamlMember_Release(member);
    if (type) IXamlType_Release(type);
    if (provider) IXamlMetadataProvider_Release(provider);
    if (custom_provider) ICustomPropertyProvider_Release(custom_provider);
    if (application) IInspectable_Release(application);
    WindowsDeleteString(class_name);
    return hr;
}
HRESULT xaml_grid_validate_visual_states(IInspectable *object)
{
    IGrid *iface;
    struct grid *g;
    HSTRING name = NULL, path = NULL, property = NULL;
    IInspectable *value = NULL;
    UINT32 ordinal, connection, group, *offsets = NULL, count, i, ignored_group;
    BOOL is_group, transitions;
    enum xaml_state_property kind;
    union xaml_state_value decoded;
    const WCHAR *text, *dot;
    UINT32 length;
    HRESULT hr;
    if (!object) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (!g->visual_states || !g->named_groups) { hr = E_NOTIMPL; goto done; }
    for (ordinal = 0; ordinal < 8192; ++ordinal)
    {
        hr = xaml_xbf_named_state_connection(g->visual_states, g->visual_states_size, g->visual_states_section,
                g->visual_states_offset, ordinal, &name, &connection, &group, &is_group);
        if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS)) { hr = S_OK; break; }
        if (FAILED(hr)) break;
        if (is_group) { WindowsDeleteString(name); name = NULL; continue; }
        hr = xaml_xbf_find_visual_state(g->visual_states, g->visual_states_size, g->visual_states_section,
                g->visual_states_offset, name, &ignored_group, &offsets, &count, &transitions);
        if (SUCCEEDED(hr) && (transitions || group != ignored_group)) hr = E_NOTIMPL;
        for (i = 0; SUCCEEDED(hr) && i < count; ++i)
        {
            hr = xaml_xbf_read_visual_setter(g->visual_states, g->visual_states_size, g->visual_states_section,
                                             offsets[i], object, &path, &value);
            if (SUCCEEDED(hr))
            {
                text = WindowsGetStringRawBuffer(path, &length); dot = wcsrchr(text, '.');
                if (wcslen(text) != length || !dot || dot == text || !dot[1] || wcschr(text, '(') || wcschr(text, '/')) hr = E_NOTIMPL;
                else hr = WindowsCreateString(dot + 1, length - (dot + 1 - text), &property);
            }
            if (SUCCEEDED(hr)) hr = visual_state_value(property, value, &kind, &decoded);
            if (value) { IInspectable_Release(value); value = NULL; }
            WindowsDeleteString(path); path = NULL; WindowsDeleteString(property); property = NULL;
        }
        free(offsets); offsets = NULL; WindowsDeleteString(name); name = NULL;
        if (FAILED(hr)) break;
    }
    if (ordinal == 8192 && SUCCEEDED(hr)) hr = E_NOTIMPL;
done:
    if (value) IInspectable_Release(value);
    WindowsDeleteString(name); WindowsDeleteString(path); WindowsDeleteString(property); free(offsets);
    IGrid_Release(iface); return hr;
}
HRESULT xaml_grid_go_to_visual_state(IInspectable *object, IInspectable *control, HSTRING name, boolean use_transitions, boolean *found)
{
    struct active_state *state = NULL, **cursor, *old, *committed;
    struct state_binding *binding, **tail;
    struct xaml_group_change *change = NULL;
    struct xaml_element *element;
    enum xaml_state_property kind;
    union xaml_state_value state_value;
    IInspectable *target = NULL, *ui = NULL, *value = NULL;
    HSTRING property = NULL;
    UINT32 group, *offsets = NULL, count, i = 0;
    INT32 comparison;
    IGrid *iface;
    struct grid *g;
    BOOL has_transitions;
    HRESULT hr;
    if (!object || !name || !found) return E_INVALIDARG;
    *found = FALSE;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (g->changing_state) { IGrid_Release(iface); return E_NOTIMPL; }
    g->changing_state = TRUE;
    hr = xaml_grid_find_visual_state(object, name, &group, &offsets, &count, &has_transitions);
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) { hr = S_OK; goto done; }
    if (FAILED(hr)) goto done;
    if (use_transitions && has_transitions) { hr = E_NOTIMPL; goto done; }
    if (use_transitions && g->named_groups)
    {
        IInspectable *group_object = NULL, *transitions = NULL;
        IVisualStateGroup *group_iface = NULL;
        UINT32 transition_count = 0;
        hr = IResourceDictionaryVector_GetAt((IResourceDictionaryVector *)g->named_groups, group, &group_object);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(group_object, &IID_IVisualStateGroup, (void **)&group_iface);
        if (SUCCEEDED(hr)) hr = IVisualStateGroup_get_Transitions(group_iface, &transitions);
        if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_get_Size((IResourceDictionaryVector *)transitions, &transition_count);
        if (SUCCEEDED(hr) && transition_count) hr = E_NOTIMPL;
        if (transitions) IInspectable_Release(transitions);
        if (group_iface) IVisualStateGroup_Release(group_iface);
        if (group_object) IInspectable_Release(group_object);
        if (FAILED(hr)) goto done;
    }
    for (old = g->active_states; old && old->group != group; old = old->next) ;
    if (old && SUCCEEDED(WindowsCompareStringOrdinal(old->name, name, &comparison)) && !comparison)
    { *found = TRUE; hr = S_OK; goto done; }
    if (!(state = calloc(1, sizeof(*state)))) { hr = E_OUTOFMEMORY; goto done; }
    tail = &state->bindings;
    state->group = group;
    if (FAILED(hr = WindowsDuplicateString(name, &state->name))) goto done;
    for (i = 0; i < count; ++i)
    {
        if (FAILED(hr = xaml_grid_resolve_visual_setter(object, offsets[i], &target, &property, &value))) goto done;
        if (!(binding = calloc(1, sizeof(*binding)))) { hr = E_OUTOFMEMORY; goto done; }
        *tail = binding; tail = &binding->next;
        hr = definition_state_value(target, property, value, binding);
        if (SUCCEEDED(hr))
        {
            IInspectable_Release(target); target = NULL; IInspectable_Release(value); value = NULL;
            WindowsDeleteString(property); property = NULL;
            continue;
        }
        if (hr != E_NOINTERFACE) goto done;
        hr = visual_state_value(property, value, &kind, &state_value);
        if (hr == E_NOTIMPL)
        {
            hr = metadata_state_value(g, target, property, value, binding);
            if (FAILED(hr)) goto done;
            IInspectable_Release(target); target = NULL; IInspectable_Release(value); value = NULL;
            WindowsDeleteString(property); property = NULL;
            continue;
        }
        if (FAILED(hr)) goto done;
        if (kind == XAML_STATE_PADDING)
        {
            IControl *control_iface;
            hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control_iface);
            if (SUCCEEDED(hr)) IControl_Release(control_iface);
            else
            {
                hr = metadata_state_value(g, target, property, value, binding);
                if (FAILED(hr)) goto done;
                IInspectable_Release(target); target = NULL; IInspectable_Release(value); value = NULL;
                WindowsDeleteString(property); property = NULL;
                continue;
            }
        }
        if (kind == XAML_STATE_TEXT_WEIGHT || kind == XAML_STATE_TEXT_SELECTION)
        {
            ITextBlock *text;
            hr = IInspectable_QueryInterface(target, &IID_ITextBlock, (void **)&text);
            if (SUCCEEDED(hr)) ITextBlock_Release(text);
            else
            {
                hr = metadata_state_value(g, target, property, value, binding);
                if (FAILED(hr)) goto done;
                IInspectable_Release(target); target = NULL; IInspectable_Release(value); value = NULL;
                WindowsDeleteString(property); property = NULL;
                continue;
            }
        }
        if (FAILED(hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui))) goto done;
        if (!(element = xaml_element_from_interface(ui))) { hr = E_NOINTERFACE; goto done; }
        binding->element = element; binding->kind = kind; binding->value = state_value;
        binding->owner = ui; ui = NULL;
        IInspectable_Release(target); target = NULL; IInspectable_Release(value); value = NULL;
        WindowsDeleteString(property); property = NULL;
    }
    if (g->named_groups)
    {
        IInspectable *group_object = NULL;
        hr = IResourceDictionaryVector_GetAt((IResourceDictionaryVector *)g->named_groups, group, &group_object);
        if (SUCCEEDED(hr)) hr = xaml_visual_group_begin_change(group_object, name, control, &change);
        if (group_object) IInspectable_Release(group_object);
        if (FAILED(hr)) { TRACE("visual state %s changing callback failed %#lx\n", debugstr_hstring(name), hr); goto done; }
    }
    for (binding = state->bindings; binding; binding = binding->next)
    {
        if (binding->definition_layer)
        {
            binding->definition_layer->next = binding->definition->layers;
            binding->definition->layers = binding->definition_layer;
            definition_update(binding->definition);
        }
        else if (binding->metadata_type)
        {
            if (FAILED(hr = xaml_set_metadata_property(binding->metadata_type, binding->metadata_name, binding->owner, binding->metadata_value))) goto done;
            binding->metadata_next = g->metadata_layers; g->metadata_layers = binding; binding->metadata_applied = TRUE;
        }
        else if (FAILED(hr = xaml_element_add_state_layer(binding->element, binding->kind, binding->value, &binding->layer))) goto done;
    }
    for (cursor = &g->active_states; *cursor && (*cursor)->group != group; cursor = &(*cursor)->next) ;
    old = *cursor;
    if (old) { state->next = old->next; *cursor = state; free_state(old); }
    else { state->next = g->active_states; g->active_states = state; }
    committed = state; state = NULL; *found = TRUE;
    for (binding = committed->bindings; binding; binding = binding->next)
        if (binding->owner && !binding->definition_layer && !binding->metadata_type) { IInspectable_Release(binding->owner); binding->owner = NULL; }
    /* Completion handlers may request another state. The committed bindings
     * must not be touched after invoking them, as that request can replace it. */
    g->changing_state = FALSE;
    hr = xaml_visual_group_complete_change(change); change = NULL;
    if (FAILED(hr)) TRACE("visual state %s changed callback failed %#lx\n", debugstr_hstring(name), hr);
done:
    if (FAILED(hr)) TRACE("visual state %s failed %#lx at setter %u property %s\n", debugstr_hstring(name), hr, i, debugstr_hstring(property));
    if (ui) IInspectable_Release(ui);
    if (target) IInspectable_Release(target);
    if (value) IInspectable_Release(value);
    WindowsDeleteString(property); free(offsets); free_state(state); xaml_visual_group_cancel_change(change); g->changing_state = FALSE; IGrid_Release(iface); return hr;
}
HRESULT xaml_grid_evaluate_adaptive_states(IInspectable *object, IInspectable *control, DOUBLE width, DOUBLE height)
{
    struct active_state *active, **cursor;
    struct grid *g;
    IGrid *iface;
    UINT32 i, j, best;
    INT32 comparison;
    boolean found;
    HRESULT hr;
    if (!object || !isfinite(width) || !isfinite(height) || width < 0 || height < 0) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    g = from_grid(iface);
    if (g->changing_state) { IGrid_Release(iface); return E_ILLEGAL_METHOD_CALL; }
    for (i = 0; i < g->adaptive_count; ++i)
    {
        if (g->adaptive[i].trigger) { IAdaptiveTrigger_get_MinWindowWidth(g->adaptive[i].trigger, &g->adaptive[i].width); IAdaptiveTrigger_get_MinWindowHeight(g->adaptive[i].trigger, &g->adaptive[i].height); }
    }
    for (i = 0; i < g->adaptive_count; ++i)
    {
        for (j = 0; j < i; ++j) if (g->adaptive[j].group == g->adaptive[i].group) break;
        if (j < i) continue;
        best = ~0u;
        for (j = i; j < g->adaptive_count; ++j)
        {
            boolean active_trigger = FALSE;
            if (g->adaptive[j].group != g->adaptive[i].group) continue;
            if (g->adaptive[j].custom)
            { if (FAILED(xaml_state_trigger_is_active(g->adaptive[j].custom, &active_trigger)) || !active_trigger) continue; }
            else if (width < g->adaptive[j].width || height < g->adaptive[j].height) continue;
            if (best == ~0u || g->adaptive[j].width > g->adaptive[best].width ||
                (g->adaptive[j].width == g->adaptive[best].width && g->adaptive[j].height > g->adaptive[best].height)) best = j;
        }
        for (cursor = &g->active_states; *cursor && (*cursor)->group != g->adaptive[i].group; cursor = &(*cursor)->next) ;
        active = *cursor;
        if (best != ~0u)
        {
            if (active && SUCCEEDED(WindowsCompareStringOrdinal(active->name, g->adaptive[best].name, &comparison)) && !comparison) continue;
            hr = xaml_grid_go_to_visual_state(object, control, g->adaptive[best].name, FALSE, &found);
            if (FAILED(hr) || !found) { if (SUCCEEDED(hr)) hr = E_FAIL; break; }
        }
        else if (active)
        {
            IInspectable *group_object = NULL;
            struct xaml_group_change *change = NULL;
            if (g->named_groups)
            {
                hr = IResourceDictionaryVector_GetAt((IResourceDictionaryVector *)g->named_groups, g->adaptive[i].group, &group_object);
                if (SUCCEEDED(hr)) { g->changing_state = TRUE; hr = xaml_visual_group_begin_change(group_object, NULL, control, &change); }
                if (group_object) IInspectable_Release(group_object);
                if (FAILED(hr)) { g->changing_state = FALSE; break; }
            }
            *cursor = active->next; free_state(active);
            hr = xaml_visual_group_complete_change(change);
            g->changing_state = FALSE;
            if (FAILED(hr)) break;
        }
    }
    IGrid_Release(iface);
    return hr;
}
static HRESULT WINAPI grid_iids(IGrid *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI grid_name(IGrid *iface, HSTRING *out)
{
    const WCHAR *name = iface && from_grid(iface)->is_swap_panel ? L"Windows.UI.Xaml.Controls.SwapChainPanel" : L"Windows.UI.Xaml.Controls.Grid";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, wcslen(name), out);
}
static HRESULT WINAPI grid_trust(IGrid *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI grid_rows(IGrid *iface, IInspectable **out) { if (!out) return E_POINTER; *out = &from_grid(iface)->rows->iface; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI grid_columns(IGrid *iface, IInspectable **out) { if (!out) return E_POINTER; *out = &from_grid(iface)->columns->iface; IInspectable_AddRef(*out); return S_OK; }
static const IGridVtbl grid_vtbl = {grid_query, grid_addref, grid_release, grid_iids, grid_name, grid_trust, grid_rows, grid_columns};
DEFINE_IINSPECTABLE_(panel, IPanel, struct grid, from_panel, panel, &impl->iface)
static HRESULT WINAPI panel_children(IPanel *iface, IInspectable **out) { if (!out) return E_POINTER; *out = (IInspectable *)from_panel(iface)->children; IInspectable_AddRef(*out); return S_OK; }
DEFINE_IINSPECTABLE_(grid2, IGrid2, struct grid, from_grid2, grid2, &impl->iface)
static HRESULT WINAPI grid2_get_brush(IGrid2 *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_grid2(iface)->border_brush; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI grid2_set_brush(IGrid2 *iface, IInspectable *value) { struct grid *g = from_grid2(iface); IInspectable *old = g->border_brush; if (value) IInspectable_AddRef(value); g->border_brush = value; if (old) IInspectable_Release(old); xaml_element_invalidate(&g->element); return S_OK; }
static BOOL valid_thickness(__x_ABI_CWine_CXaml_CXamlThickness t) { return isfinite(t.left) && t.left >= 0 && isfinite(t.top) && t.top >= 0 && isfinite(t.right) && t.right >= 0 && isfinite(t.bottom) && t.bottom >= 0; }
static HRESULT WINAPI grid2_get_thickness(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlThickness *out) { if (!out) return E_POINTER; *out = from_grid2(iface)->border_thickness; return S_OK; }
static HRESULT WINAPI grid2_set_thickness(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlThickness value) { if (!valid_thickness(value)) return E_INVALIDARG; from_grid2(iface)->border_thickness = value; xaml_element_invalidate(&from_grid2(iface)->element); return S_OK; }
static HRESULT WINAPI grid2_get_radius(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlCornerRadius *out) { if (!out) return E_POINTER; *out = from_grid2(iface)->corner_radius; return S_OK; }
static HRESULT WINAPI grid2_set_radius(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlCornerRadius value) { if (!isfinite(value.top_left) || value.top_left < 0 || !isfinite(value.top_right) || value.top_right < 0 || !isfinite(value.bottom_left) || value.bottom_left < 0 || !isfinite(value.bottom_right) || value.bottom_right < 0) return E_INVALIDARG; from_grid2(iface)->corner_radius = value; xaml_element_invalidate(&from_grid2(iface)->element); return S_OK; }
static HRESULT WINAPI grid2_get_padding(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlThickness *out) { if (!out) return E_POINTER; *out = from_grid2(iface)->padding; return S_OK; }
static HRESULT WINAPI grid2_set_padding(IGrid2 *iface, __x_ABI_CWine_CXaml_CXamlThickness value) { if (!valid_thickness(value)) return E_INVALIDARG; from_grid2(iface)->padding = value; xaml_element_invalidate(&from_grid2(iface)->element); return S_OK; }
static const IGrid2Vtbl grid2_vtbl = {grid2_QueryInterface, grid2_AddRef, grid2_Release, grid2_GetIids, grid2_GetRuntimeClassName, grid2_GetTrustLevel,
    grid2_get_brush, grid2_set_brush, grid2_get_thickness, grid2_set_thickness, grid2_get_radius, grid2_set_radius, grid2_get_padding, grid2_set_padding};
static HRESULT WINAPI panel_background(IPanel *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_panel(iface)->background; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI panel_set_background(IPanel *iface, IInspectable *value) { struct grid *g = from_panel(iface); if (value) IInspectable_AddRef(value); if (g->background) IInspectable_Release(g->background); g->background = value; xaml_element_invalidate(&g->element); return S_OK; }
HRESULT xaml_grid_bind_background(IInspectable *target, IInspectable *owner)
{
    IGrid *iface = NULL; IWeakReferenceSource *source = NULL; IWeakReference *weak = NULL; struct grid *g; HRESULT hr;
    if (!target || !owner) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(target, &IID_IGrid, (void **)&iface))) return hr;
    if (iface->lpVtbl != &grid_vtbl) { IGrid_Release(iface); return E_NOINTERFACE; }
    hr = IInspectable_QueryInterface(owner, &IID_IWeakReferenceSource, (void **)&source);
    if (SUCCEEDED(hr)) hr = IWeakReferenceSource_GetWeakReference(source, &weak);
    if (SUCCEEDED(hr)) { g = from_grid(iface); if (g->background_owner) IWeakReference_Release(g->background_owner); g->background_owner = weak; }
    if (source) IWeakReferenceSource_Release(source);
    IGrid_Release(iface); return hr;
}
static HRESULT WINAPI panel_is_items(IPanel *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI panel_get_transitions(IPanel *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI panel_set_transitions(IPanel *iface, IInspectable *value) { return E_NOTIMPL; }
static const IPanelVtbl panel_vtbl = {panel_QueryInterface, panel_AddRef, panel_Release, panel_GetIids, panel_GetRuntimeClassName, panel_GetTrustLevel, panel_children, panel_background, panel_set_background, panel_is_items, panel_get_transitions, panel_set_transitions};
static LONG grid_content_measure(struct xaml_element *element, HDC dc, LONG width)
{ struct grid *g = from_grid((IGrid *)element->owner); UINT32 i, count; LONG result = 0; IInspectable *item; IElementVector_get_Size(g->children, &count); for (i = 0; i < count; ++i) if (SUCCEEDED(IElementVector_GetAt(g->children, i, &item))) { struct xaml_element *child = xaml_element_from_interface(item); if (child) result = max(result, xaml_element_measure(child, dc, width)); IInspectable_Release(item); } return result; }
static LONG grid_measure(struct xaml_element *element, HDC dc, LONG width)
{
    struct grid *g = from_grid((IGrid *)element->owner);
    DOUBLE horizontal = g->border_thickness.left + g->border_thickness.right + g->padding.left + g->padding.right;
    DOUBLE vertical = g->border_thickness.top + g->border_thickness.bottom + g->padding.top + g->padding.bottom;
    LONG inner_width = horizontal >= width ? 0 : width - (LONG)horizontal;
    return (LONG)min(0x7fffffff, vertical + grid_content_measure(element, dc, inner_width));
}
static void grid_tracks(struct definition_collection *defs, LONG total, LONG auto_size, const LONG *auto_sizes, LONG *tracks)
{
    DOUBLE fixed = 0, stars = 0;
    UINT32 i;
    if (!defs->count) { tracks[0] = total; return; }
    for (i = 0; i < defs->count; ++i)
    {
        struct definition *d = defs->items[i];
        DOUBLE value;
        if (d->length_binding && defs->parent)
        {
            IInspectable *value = NULL; IGridLengthReference *reference = NULL; XamlGridLength length;
            if (SUCCEEDED(xaml_binding_resolve(defs->parent, d->length_binding, &value)) && value &&
                SUCCEEDED(IInspectable_QueryInterface(value, &IID_IGridLengthReference, (void **)&reference)))
            {
                if (SUCCEEDED(IGridLengthReference_get_Value(reference, &length)) && length.unit >= 0 && length.unit <= 2 && length.value >= 0)
                { d->base_length = length; definition_update(d); }
                IGridLengthReference_Release(reference);
            }
            if (value) IInspectable_Release(value);
        }
        value = d->length.unit == 0 ? (auto_sizes ? auto_sizes[i] : auto_size) : d->length.value;
        if (d->length.unit == 2) { stars += value; tracks[i] = 0; continue; }
        value = max(d->min, min(d->max, value)); tracks[i] = (LONG)value; fixed += tracks[i];
    }
    for (i = 0; i < defs->count; ++i)
    {
        struct definition *d = defs->items[i];
        if (d->length.unit == 2) { DOUBLE value = stars ? max(0, total - fixed) * d->length.value / stars : 0; tracks[i] = (LONG)max(d->min, min(d->max, value)); }
        d->actual = tracks[i];
    }
}
/* Stable order for attached Canvas.ZIndex; equal values keep child order. */
static UINT32 *grid_child_order(struct grid *grid, UINT32 count)
{
    UINT32 *order, i, j;
    INT32 *z;
    IInspectable *item;
    if (!(order = calloc(count ? count : 1, sizeof(*order)))) return NULL;
    if (!(z = calloc(count ? count : 1, sizeof(*z)))) { free(order); return NULL; }
    for (i = 0; i < count; ++i)
    {
        struct xaml_element *child = NULL;
        if (SUCCEEDED(IElementVector_GetAt(grid->children, i, &item)))
        { child = xaml_element_from_interface(item); if (child) z[i] = child->z_index; IInspectable_Release(item); }
        for (j = i; j && z[order[j - 1]] > z[i]; --j) order[j] = order[j - 1];
        order[j] = i;
    }
    free(z); return order;
}
struct scale_event_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IInspectable *); };
static void grid_update_scale(struct grid *g, HDC dc)
{
    FLOAT x = (FLOAT)GetDeviceCaps(dc, LOGPIXELSX) / 96.0f, y = (FLOAT)GetDeviceCaps(dc, LOGPIXELSY) / 96.0f;
    struct scale_handler *h; IUnknown **handlers; SIZE_T count = 0, i = 0;
    if (x <= 0 || y <= 0 || (g->scale_x == x && g->scale_y == y)) return;
    g->scale_x = x; g->scale_y = y;
    for (h = g->scale_handlers; h; h = h->next) count++;
    if (!count || !(handlers = calloc(count, sizeof(*handlers)))) return;
    for (h = g->scale_handlers; h; h = h->next) { handlers[i++] = h->handler; IUnknown_AddRef(h->handler); }
    IGrid_AddRef(&g->iface);
    for (i = 0; i < count; i++) { ((const struct scale_event_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i], (IInspectable *)&g->swap_panel, NULL); IUnknown_Release(handlers[i]); }
    free(handlers); IGrid_Release(&g->iface);
}
static void swap_panel_layout(struct grid *g, const RECT *bounds)
{
    struct xaml_element *root = &g->element;
    HWND child;
    while (root->parent) root = root->parent;
    AcquireSRWLockShared(&g->swap_lock); child = g->swap_window;
    if (child && root->hwnd)
    {
        if (GetParent(child) != root->hwnd) { SetWindowLongW(child, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS); SetParent(child, root->hwnd); }
        SetWindowPos(child, HWND_TOP, bounds->left, bounds->top, max(1, bounds->right - bounds->left),
                     max(1, bounds->bottom - bounds->top), SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    ReleaseSRWLockShared(&g->swap_lock);
}
static void grid_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct grid *g = from_grid((IGrid *)element->owner);
    UINT32 *order;
    UINT32 i, j, count, nr = max(1, g->rows->count), nc = max(1, g->columns->count);
    LONG *rows, *columns, *auto_rows, *auto_columns, width, height;
    IInspectable *item, *background = NULL;
    RECT content = *bounds, inner, edge;
    HRGN outside = NULL, inside = NULL, ring = NULL;
    int clipped = 0, saved;
    BOOL rounded = g->corner_radius.top_left || g->corner_radius.top_right || g->corner_radius.bottom_left || g->corner_radius.bottom_right;

    if (g->is_swap_panel) { grid_update_scale(g, dc); swap_panel_layout(g, bounds); }
    if (g->adaptive_count && !g->changing_state)
    {
        struct xaml_element *root = element, *parent;
        IControl *control = NULL;
        RECT client;
        HRESULT hr;
        while (root->parent) root = root->parent;
        if (root->hwnd && GetClientRect(root->hwnd, &client))
        {
            for (parent = element->parent; parent; parent = parent->parent)
                if (SUCCEEDED(IInspectable_QueryInterface(parent->owner, &IID_IControl, (void **)&control))) break;
            hr = xaml_grid_evaluate_adaptive_states(element->owner, (IInspectable *)control,
                    client.right - client.left, client.bottom - client.top);
            if (FAILED(hr)) WARN("adaptive state evaluation failed: %#lx\n", hr);
            if (control) IControl_Release(control);
        }
    }
    if (g->background_owner)
    {
        IControl *owner = NULL;
        if (SUCCEEDED(IWeakReference_Resolve(g->background_owner, &IID_IControl, (IInspectable **)&owner)) && owner)
        { IControl_get_Background(owner, &background); IControl_Release(owner); }
    }
    else { background = g->background; if (background) IInspectable_AddRef(background); }
    if (rounded && xaml_border_regions(dc, bounds, g->corner_radius, g->border_thickness, &inner, &outside, &inside, &ring))
    {
        if ((saved = SaveDC(dc))) { ExtSelectClipRgn(dc, outside, RGN_AND); xaml_brush_fill(background, dc, bounds); RestoreDC(dc, saved); }
        if ((saved = SaveDC(dc))) { ExtSelectClipRgn(dc, ring, RGN_AND); xaml_brush_fill(g->border_brush, dc, bounds); RestoreDC(dc, saved); }
        if ((clipped = SaveDC(dc))) ExtSelectClipRgn(dc, inside, RGN_AND);
        content = inner;
        DeleteObject(outside); DeleteObject(inside); DeleteObject(ring);
    }
    else
    {
        xaml_brush_fill(background, dc, bounds);
        xaml_inset_rect(&content, g->border_thickness);
        edge = (RECT){bounds->left, bounds->top, bounds->right, content.top}; xaml_brush_fill(g->border_brush, dc, &edge);
        edge = (RECT){bounds->left, content.bottom, bounds->right, bounds->bottom}; xaml_brush_fill(g->border_brush, dc, &edge);
        edge = (RECT){bounds->left, content.top, content.left, content.bottom}; xaml_brush_fill(g->border_brush, dc, &edge);
        edge = (RECT){content.right, content.top, bounds->right, content.bottom}; xaml_brush_fill(g->border_brush, dc, &edge);
    }
    if (background) IInspectable_Release(background);
    xaml_inset_rect(&content, g->padding);
    bounds = &content; width = bounds->right - bounds->left; height = bounds->bottom - bounds->top;
    rows = calloc(nr, sizeof(*rows)); columns = calloc(nc, sizeof(*columns));
    auto_rows = calloc(nr, sizeof(*auto_rows)); auto_columns = calloc(nc, sizeof(*auto_columns));
    if (!rows || !columns || !auto_rows || !auto_columns) { free(rows); free(columns); free(auto_rows); free(auto_columns); if (clipped) RestoreDC(dc, clipped); return; }
    IElementVector_get_Size(g->children, &count);
    for (i = 0; i < count; ++i) if (SUCCEEDED(IElementVector_GetAt(g->children, i, &item)))
    {
        struct xaml_element *child = xaml_element_from_interface(item);
        if (child && child->grid_column_span == 1 && child->grid_column >= 0 && (UINT32)child->grid_column < g->columns->count &&
            g->columns->items[child->grid_column]->length.unit == 0)
            auto_columns[child->grid_column] = max(auto_columns[child->grid_column], xaml_element_measure_width(child, dc, max(0,width)));
        if (child && child->grid_row_span == 1 && child->grid_row >= 0 && (UINT32)child->grid_row < g->rows->count &&
            g->rows->items[child->grid_row]->length.unit == 0)
            auto_rows[child->grid_row] = max(auto_rows[child->grid_row], xaml_element_measure(child, dc, max(0,width)));
        else if (child && child->grid_row_span > 1 && child->grid_row >= 0 && (UINT32)child->grid_row < g->rows->count)
        {
            UINT32 row, end = min(g->rows->count, (UINT32)child->grid_row + (UINT32)child->grid_row_span);
            LONG share = xaml_element_measure(child, dc, max(0, width)) / max(1, end - (UINT32)child->grid_row);
            for (row = child->grid_row; row < end; ++row)
                if (g->rows->items[row]->length.unit == 0) auto_rows[row] = max(auto_rows[row], share);
        }
        IInspectable_Release(item);
    }
    grid_tracks(g->columns, width, 0, auto_columns, columns);
    grid_tracks(g->rows, height, 0, auto_rows, rows);
    order = grid_child_order(g, count);
    for (i = 0; i < count; ++i) if (SUCCEEDED(IElementVector_GetAt(g->children, order ? order[i] : i, &item)))
    {
        struct xaml_element *child = xaml_element_from_interface(item);
        if (child)
        {
            UINT32 row = min(max(0, child->grid_row), nr - 1), column = min(max(0, child->grid_column), nc - 1);
            UINT32 row_end = min(nr, row + max(1, child->grid_row_span)), column_end = min(nc, column + max(1, child->grid_column_span));
            RECT rect = {bounds->left, bounds->top, bounds->left, bounds->top};
            for (j = 0; j < column; ++j) rect.left += columns[j];
            for (j = 0; j < row; ++j) rect.top += rows[j];
            rect.right = rect.left; rect.bottom = rect.top;
            for (j = column; j < column_end; ++j) rect.right += columns[j];
            for (j = row; j < row_end; ++j) rect.bottom += rows[j];
            xaml_element_draw(child, dc, &rect);
        }
        IInspectable_Release(item);
    }
    free(order); free(rows); free(columns); free(auto_rows); free(auto_columns);
    if (clipped) RestoreDC(dc, clipped);
}
static struct xaml_element *grid_hit(struct xaml_element *element, POINT pt)
{
    struct grid *g = from_grid((IGrid *)element->owner);
    struct xaml_element *hit = NULL;
    UINT32 count, *order;
    IInspectable *item;
    IElementVector_get_Size(g->children, &count);
    order = grid_child_order(g, count);
    while (count--) if (SUCCEEDED(IElementVector_GetAt(g->children, order ? order[count] : count, &item)))
    {
        struct xaml_element *child = xaml_element_from_interface(item);
        hit = child ? xaml_element_hit_test(child, pt) : NULL;
        IInspectable_Release(item);
        if (hit) break;
    }
    free(order); return hit ? hit : (g->background || g->background_owner) ? element : NULL;
}
static void grid_loaded(struct xaml_element *element)
{
    struct grid *g = from_grid((IGrid *)element->owner);
    xaml_framework_loaded(g->framework_inner);
    xaml_element_vector_loaded(g->children);
}
static const struct xaml_element_ops grid_ops = {grid_measure, grid_draw, grid_hit, grid_loaded};
DEFINE_IINSPECTABLE_(swap_panel, ISwapChainPanel, struct grid, from_swap_panel, swap_panel, &impl->iface)
static HRESULT WINAPI swap_panel_scale_x(ISwapChainPanel *iface, FLOAT *value)
{ if (!value) return E_POINTER; *value = from_swap_panel(iface)->scale_x; return S_OK; }
static HRESULT WINAPI swap_panel_scale_y(ISwapChainPanel *iface, FLOAT *value)
{ if (!value) return E_POINTER; *value = from_swap_panel(iface)->scale_y; return S_OK; }
static HRESULT WINAPI swap_panel_add(ISwapChainPanel *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct grid *g = from_swap_panel(iface); struct scale_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(handler); entry->handler = handler; entry->token = ++g->next_scale_token;
    entry->next = g->scale_handlers; g->scale_handlers = entry; token->value = entry->token; return S_OK;
}
static HRESULT WINAPI swap_panel_remove(ISwapChainPanel *iface, EventRegistrationToken token)
{
    struct grid *g = from_swap_panel(iface); struct scale_handler **cursor, *entry;
    for (cursor = &g->scale_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static HRESULT WINAPI swap_panel_input(ISwapChainPanel *iface, UINT32 types, IInspectable **out)
{ return xaml_create_independent_input(from_swap_panel(iface)->swap_window, types, out); }
static const ISwapChainPanelVtbl swap_panel_vtbl = {swap_panel_QueryInterface, swap_panel_AddRef, swap_panel_Release,
    swap_panel_GetIids, swap_panel_GetRuntimeClassName, swap_panel_GetTrustLevel, swap_panel_scale_x, swap_panel_scale_y,
    swap_panel_add, swap_panel_remove, swap_panel_input};

static struct grid *from_native(struct swap_panel_native *iface) { return CONTAINING_RECORD(iface, struct grid, native); }
static HRESULT WINAPI native_query(struct swap_panel_native *iface, REFIID iid, void **out) { return grid_query(&from_native(iface)->iface, iid, out); }
static ULONG WINAPI native_addref(struct swap_panel_native *iface) { return grid_addref(&from_native(iface)->iface); }
static ULONG WINAPI native_release(struct swap_panel_native *iface) { return grid_release(&from_native(iface)->iface); }
static HRESULT WINAPI native_set_swapchain(struct swap_panel_native *iface, IUnknown *swapchain)
{
    HRESULT (WINAPI *get_window)(IUnknown *, HWND *); HMODULE module; HWND child = NULL, old_window;
    struct grid *g = from_native(iface); IUnknown *old; HRESULT hr;
    if (swapchain)
    {
        if (!(module = GetModuleHandleW(L"dxgi.dll")) || !(get_window = (void *)GetProcAddress(module, "__wine_dxgi_composition_window"))) return E_NOTIMPL;
        if (FAILED(hr = get_window(swapchain, &child))) return hr;
        IUnknown_AddRef(swapchain);
    }
    AcquireSRWLockExclusive(&g->swap_lock); old = g->swapchain; old_window = g->swap_window; g->swapchain = swapchain; g->swap_window = child; ReleaseSRWLockExclusive(&g->swap_lock);
    if (old_window && old_window != child) ShowWindow(old_window, SW_HIDE);
    if (old) IUnknown_Release(old);
    xaml_element_invalidate(&g->element); return S_OK;
}
static const struct swap_panel_native_vtbl native_vtbl = {native_query, native_addref, native_release, native_set_swapchain};

struct factory { IActivationFactory iface; LONG ref; unsigned int kind; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, iface); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; IActivationFactory_AddRef(iface); return S_OK; }
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return grid_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return grid_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return grid_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct factory *f = from_factory(iface); struct definition *d; struct grid *g; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (f->kind == 1 || f->kind == 2)
    {
        if (!(d = calloc(1, sizeof(*d)))) return E_OUTOFMEMORY;
        d->iface.lpVtbl = &definition_vtbl.inspectable;
        if (FAILED(hr = weak_reference_source_init(&d->weak, (IUnknown *)&d->iface))) { free(d); return hr; }
        if (FAILED(hr = xaml_create_dependency_base(&d->iface, &d->dependency_inner, &d->dependency)))
        { weak_reference_strong_release(&d->weak); free(d); return hr; }
        IInspectable_Release(d->dependency);
        d->row = f->kind == 2; d->base_length.value = 1; d->base_length.unit = 2; d->base_max = DBL_MAX; definition_update(d); *out = &d->iface; return S_OK;
    }
    if (!(g = calloc(1, sizeof(*g)))) return E_OUTOFMEMORY;
    g->iface.lpVtbl = &grid_vtbl; g->native.lpVtbl = &native_vtbl; InitializeSRWLock(&g->swap_lock); g->swap_panel.lpVtbl = &swap_panel_vtbl; g->is_swap_panel = f->kind == 3; g->scale_x = g->scale_y = 1.0f; g->grid2.lpVtbl = &grid2_vtbl; g->panel.lpVtbl = &panel_vtbl;
    if (FAILED(hr = weak_reference_source_init(&g->weak_source, (IUnknown *)&g->iface))) { free(g); return hr; }
    xaml_element_init(&g->element, (IInspectable *)&g->iface, &grid_ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&g->iface, &g->element, &g->framework_inner, &g->framework, &g->dependency))) { weak_reference_strong_release(&g->weak_source); free(g); return hr; }
    if (FAILED(hr = xaml_element_vector_create(&g->element, &g->children)) || FAILED(hr = create_collection(TRUE, &g->element, &g->rows)) || FAILED(hr = create_collection(FALSE, &g->element, &g->columns))) { if (g->children) IElementVector_Release(g->children); if (g->rows) IInspectable_Release(&g->rows->iface); IInspectable_Release(g->framework_inner); weak_reference_strong_release(&g->weak_source); free(g); return hr; }
    *out = (IInspectable *)&g->iface; return S_OK;
}
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
static struct factory grid_factory = {{&activation_vtbl}, 1, 0}, column_factory = {{&activation_vtbl}, 1, 1}, row_factory = {{&activation_vtbl}, 1, 2}, swap_panel_factory = {{&activation_vtbl}, 1, 3};
IActivationFactory *xaml_grid_factory = &grid_factory.iface, *xaml_column_definition_factory = &column_factory.iface, *xaml_row_definition_factory = &row_factory.iface;

IActivationFactory *xaml_swap_chain_panel_factory = &swap_panel_factory.iface;
