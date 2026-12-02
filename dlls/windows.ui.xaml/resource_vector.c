/* Typed vectors used by XAML collections. */
#include "private.h"
#include <stdlib.h>

struct vector_type { const GUID *vector, *view, *iterable, *iterator, *item; };
struct resource_vector { IResourceDictionaryVector iface; IInspectable view, iterable; LONG ref; IInspectable **items; UINT32 count, version; const struct vector_type *type; void (*changed)(void *); void *context; };
static const GUID view_iid = {0x36ce8ed8,0xc1a9,0x55b7,{0x86,0xdc,0xb4,0x1b,0x8e,0xd8,0xed,0xf4}};
static const GUID iterable_iid = {0xeaf20635,0xa462,0x5397,{0xbe,0xe1,0xf7,0xa0,0x95,0x04,0x65,0x3b}};
static const GUID iterator_iid = {0x849a2f3a,0x2e5e,0x58a8,{0xb7,0x6e,0x73,0x45,0x0e,0xa6,0x80,0xc0}};
static const GUID state_view_iid = {0xeb031bb8,0x8028,0x5164,{0x96,0x99,0x1e,0xb2,0x88,0x38,0x3f,0xa8}};
static const GUID state_iterable_iid = {0x1fb071a3,0xa064,0x5619,{0xa9,0x4e,0x23,0xc0,0x1a,0x4c,0xbf,0x3a}};
static const GUID state_iterator_iid = {0xf20bd8bc,0x6dda,0x5c71,{0xbd,0x39,0xc5,0x71,0x37,0xc5,0xa4,0xed}};
static const GUID group_vector_iid = {0x729a0392,0x675e,0x58e4,{0xb6,0xa3,0x04,0x57,0xbb,0x9e,0xa9,0x68}};
static const GUID group_view_iid = {0xadf1746e,0x8936,0x546a,{0x97,0x33,0x86,0x26,0x88,0x0c,0x4c,0xe1}};
static const GUID group_iterable_iid = {0x5d9ab411,0xe991,0x55b0,{0xb1,0x6c,0xa4,0x00,0xa5,0x0a,0x93,0xdf}};
static const GUID group_iterator_iid = {0x09e95afc,0x3096,0x50c1,{0xb0,0x5a,0xac,0xae,0x1a,0x8c,0xb9,0x2e}};
static const GUID transition_vector_iid = {0x5aebeb8c,0x7ef7,0x5975,{0xba,0x0a,0x6c,0x19,0xa5,0x29,0xbb,0x72}};
static const GUID transition_view_iid = {0xbb3d4d2f,0x3406,0x5f29,{0x81,0x2a,0xbb,0x1e,0x43,0x78,0x63,0xda}};
static const GUID transition_iterable_iid = {0x017a8eb0,0xe942,0x5f25,{0xa9,0x45,0x20,0x5a,0x94,0x70,0xb9,0xfc}};
static const GUID transition_iterator_iid = {0x5ae4cb71,0xa8b8,0x506b,{0xb3,0x1b,0x62,0xdb,0x11,0xf6,0x62,0x57}};
static const GUID transition_item_iid = {0x55c5905e,0x2bc7,0x400d,{0xaa,0xa4,0x1a,0x29,0x81,0x49,0x1e,0xe0}};
static const GUID stop_view_iid = {0x4c4a7b50,0x4bc3,0x52cb,{0x8c,0x81,0x2e,0xa7,0x77,0x02,0xb5,0x66}};
static const GUID stop_iterable_iid = {0x9105bb93,0xac26,0x5bae,{0x8c,0x1e,0xdf,0x8e,0xcf,0x00,0xde,0xe6}};
static const GUID stop_iterator_iid = {0x01dca32b,0x0938,0x5e4a,{0x94,0xad,0xbb,0x49,0x06,0xf6,0x51,0xed}};
static const GUID accelerator_view_iid = {0x4d5e3d08,0xe27c,0x5d05,{0xa1,0xdc,0x98,0x85,0xa5,0x1c,0x37,0x21}};
static const GUID accelerator_iterable_iid = {0xaf1e5ff1,0xd518,0x5521,{0xb4,0x0e,0x6f,0x52,0x4d,0x04,0xc1,0x29}};
static const GUID accelerator_iterator_iid = {0x8b6ac198,0xeaa0,0x50e6,{0x9a,0x35,0x32,0xdf,0xdf,0x1f,0x59,0xe1}};
static const GUID accelerator_item_iid = {0x92e6181e,0x19ae,0x465a,{0x9b,0x3c,0xa7,0x1e,0xe9,0xea,0x74,0x20}};
static const GUID timeline_item_iid = {0x0bc465dc,0xbe4d,0x4d0d,{0x95,0x49,0x22,0x08,0xb7,0x15,0xf4,0x0d}};
static const GUID timeline_view_iid = {0x541af22b,0x280b,0x5276,{0xbf,0xcb,0x3e,0x60,0xa1,0x57,0xd6,0x2c}};
static const GUID timeline_iterable_iid = {0xa122a346,0xe6d5,0x5c54,{0x85,0x7d,0x03,0x8e,0x60,0xf5,0xd9,0xc1}};
static const GUID timeline_iterator_iid = {0xb0c22c25,0xae1a,0x5326,{0xbf,0x81,0x39,0x42,0x46,0xcc,0x30,0x76}};
static const GUID keyframe_view_iid = {0xc12407b6,0x145f,0x5420,{0x9e,0x16,0xd0,0xa2,0x0b,0xf1,0x31,0x76}};
static const GUID keyframe_iterable_iid = {0x5f1676da,0xa405,0x5b7a,{0xba,0xf1,0x96,0x8d,0xe4,0x39,0x1f,0xb7}};
static const GUID keyframe_iterator_iid = {0xca007bbd,0x84a1,0x512f,{0x97,0x7f,0x9b,0xd7,0x28,0xe1,0xe7,0x3f}};
static const GUID menu_view_iid = {0xa59e9e24,0xf5a6,0x5272,{0xa9,0x7b,0x7d,0xd0,0x1a,0x3e,0xfd,0xd0}};
static const GUID menu_iterable_iid = {0x0bb14d64,0xcc9a,0x58ae,{0xb8,0x81,0x73,0xfe,0x0e,0xcb,0x99,0xeb}};
static const GUID menu_iterator_iid = {0x2a8a81ef,0xf351,0x50a7,{0xbc,0xdc,0x83,0x68,0xdf,0x21,0x52,0x80}};
static const struct vector_type inspectable_type = {&IID_IVector_IInspectable, &IID_IVectorView_IInspectable, &IID_IIterable_IInspectable, &IID_IIterator_IInspectable, &IID_IInspectable};
static const struct vector_type menu_type = {&IID_IMenuFlyoutItemVector, &menu_view_iid, &menu_iterable_iid, &menu_iterator_iid, &IID_IMenuFlyoutItemBase};
static const struct vector_type timeline_type = {&IID_ITimelineVector, &timeline_view_iid, &timeline_iterable_iid, &timeline_iterator_iid, &timeline_item_iid};
static const struct vector_type keyframe_type = {&IID_IDoubleKeyFrameVector, &keyframe_view_iid, &keyframe_iterable_iid, &keyframe_iterator_iid, &IID_IDoubleKeyFrame};
static const struct vector_type accelerator_type = {&IID_IKeyboardAcceleratorVector, &accelerator_view_iid, &accelerator_iterable_iid, &accelerator_iterator_iid, &accelerator_item_iid};
static const struct vector_type stop_type = {&IID_IGradientStopVector, &stop_view_iid, &stop_iterable_iid, &stop_iterator_iid, &IID_IGradientStop};
static const struct vector_type dictionary_type = {&IID_IResourceDictionaryVector, &view_iid, &iterable_iid, &iterator_iid, &IID_IResourceDictionary};
static const struct vector_type state_type = {&IID_IVisualStateVector, &state_view_iid, &state_iterable_iid, &state_iterator_iid, &IID_IVisualState};
static const struct vector_type group_type = {&group_vector_iid, &group_view_iid, &group_iterable_iid, &group_iterator_iid, &IID_IVisualStateGroup};
static const struct vector_type transition_type = {&transition_vector_iid, &transition_view_iid, &transition_iterable_iid, &transition_iterator_iid, &transition_item_iid};
static struct resource_vector *from_vector(IResourceDictionaryVector *iface) { return CONTAINING_RECORD(iface, struct resource_vector, iface); }
static HRESULT WINAPI vector_query(IResourceDictionaryVector *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, from_vector(iface)->type->vector)) *out = iface;
    else if (IsEqualGUID(iid, from_vector(iface)->type->view)) *out = &from_vector(iface)->view;
    else if (IsEqualGUID(iid, from_vector(iface)->type->iterable)) *out = &from_vector(iface)->iterable;
    else return E_NOINTERFACE;
    IResourceDictionaryVector_AddRef(iface); return S_OK;
}
static ULONG WINAPI vector_addref(IResourceDictionaryVector *iface) { return InterlockedIncrement(&from_vector(iface)->ref); }
static ULONG WINAPI vector_release(IResourceDictionaryVector *iface)
{
    struct resource_vector *vector = from_vector(iface);
    ULONG ref = InterlockedDecrement(&vector->ref);
    if (!ref) { UINT32 i; for (i = 0; i < vector->count; ++i) IInspectable_Release(vector->items[i]); free(vector->items); free(vector); }
    return ref;
}
static HRESULT WINAPI vector_iids(IResourceDictionaryVector *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI vector_name(IResourceDictionaryVector *iface, HSTRING *out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI vector_trust(IResourceDictionaryVector *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI vector_get(IResourceDictionaryVector *iface, UINT32 index, IInspectable **out)
{ struct resource_vector *v = from_vector(iface); if (!out) return E_POINTER; *out = NULL; if (index >= v->count) return E_BOUNDS; *out = v->items[index]; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI vector_size(IResourceDictionaryVector *iface, UINT32 *out) { if (!out) return E_POINTER; *out = from_vector(iface)->count; return S_OK; }
static HRESULT WINAPI vector_view(IResourceDictionaryVector *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = &from_vector(iface)->view; IResourceDictionaryVector_AddRef(iface); return S_OK; }
static HRESULT WINAPI vector_index(IResourceDictionaryVector *iface, IInspectable *value, UINT32 *index, boolean *found)
{
    struct resource_vector *v = from_vector(iface); IUnknown *identity = NULL, *item_identity = NULL; UINT32 i;
    if (!index || !found) return E_POINTER; *index = 0; *found = FALSE;
    if (!value || FAILED(IInspectable_QueryInterface(value, &IID_IUnknown, (void **)&identity))) return S_OK;
    for (i = 0; i < v->count; ++i)
    {
        if (SUCCEEDED(IInspectable_QueryInterface(v->items[i], &IID_IUnknown, (void **)&item_identity)))
        { if (item_identity == identity) { *index = i; *found = TRUE; } IUnknown_Release(item_identity); if (*found) break; }
    }
    IUnknown_Release(identity); return S_OK;
}
static HRESULT query_item(struct resource_vector *vector, IInspectable *value, IInspectable **out)
{
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    hr = IInspectable_QueryInterface(value, vector->type->item, (void **)out);
    return FAILED(hr) ? E_INVALIDARG : S_OK;
}
static HRESULT WINAPI vector_set(IResourceDictionaryVector *iface, UINT32 index, IInspectable *value)
{
    struct resource_vector *v = from_vector(iface);
    IInspectable *old, *item;
    HRESULT hr;
    if (index >= v->count) return E_BOUNDS;
    if (FAILED(hr = query_item(v, value, &item))) return hr;
    old = v->items[index]; v->items[index] = item; ++v->version; IInspectable_Release(old); if (v->changed) v->changed(v->context); return S_OK;
}
static HRESULT WINAPI vector_insert(IResourceDictionaryVector *iface, UINT32 index, IInspectable *value)
{
    struct resource_vector *v = from_vector(iface);
    IInspectable **items, *item;
    HRESULT hr;
    if (index > v->count) return E_BOUNDS;
    if (FAILED(hr = query_item(v, value, &item))) return hr;
    if (v->count == ~(UINT32)0 || !(items = realloc(v->items, ((SIZE_T)v->count + 1) * sizeof(*items))))
    { IInspectable_Release(item); return E_OUTOFMEMORY; }
    v->items = items; memmove(items + index + 1, items + index, (v->count - index) * sizeof(*items));
    items[index] = item; ++v->count; ++v->version; if (v->changed) v->changed(v->context); return S_OK;
}
static HRESULT WINAPI vector_remove(IResourceDictionaryVector *iface, UINT32 index)
{ struct resource_vector *v = from_vector(iface); IInspectable *old; if (index >= v->count) return E_BOUNDS; old = v->items[index]; memmove(v->items + index, v->items + index + 1, (v->count - index - 1) * sizeof(*v->items)); --v->count; ++v->version; IInspectable_Release(old); if (v->changed) v->changed(v->context); return S_OK; }
static HRESULT WINAPI vector_append(IResourceDictionaryVector *iface, IInspectable *value) { return vector_insert(iface, from_vector(iface)->count, value); }
static HRESULT WINAPI vector_remove_end(IResourceDictionaryVector *iface) { struct resource_vector *v = from_vector(iface); return v->count ? vector_remove(iface, v->count - 1) : E_BOUNDS; }
static HRESULT WINAPI vector_clear(IResourceDictionaryVector *iface)
{ struct resource_vector *v = from_vector(iface); IInspectable **old = v->items; UINT32 count = v->count, i; v->items = NULL; v->count = 0; ++v->version; for (i = 0; i < count; ++i) IInspectable_Release(old[i]); free(old); if (v->changed) v->changed(v->context); return S_OK; }
static HRESULT WINAPI vector_many(IResourceDictionaryVector *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual)
{ struct resource_vector *v = from_vector(iface); UINT32 count, i; if (!actual || (capacity && !items)) return E_POINTER; *actual = 0; if (start > v->count) return E_BOUNDS; count = min(capacity, v->count - start); for (i = 0; i < count; ++i) { items[i] = v->items[start+i]; IInspectable_AddRef(items[i]); } *actual = count; return S_OK; }
static HRESULT WINAPI vector_replace(IResourceDictionaryVector *iface, UINT32 count, IInspectable **items)
{
    struct resource_vector *v = from_vector(iface);
    IInspectable **next = NULL, **old;
    UINT32 i, old_count;
    HRESULT hr;
    if (count && !items) return E_POINTER;
    if (count && !(next = malloc((SIZE_T)count * sizeof(*next)))) return E_OUTOFMEMORY;
    for (i = 0; i < count; ++i)
    {
        if (FAILED(hr = query_item(v, items[i], &next[i])))
        { while (i) IInspectable_Release(next[--i]); free(next); return hr; }
    }
    old = v->items; old_count = v->count; v->items = next; v->count = count; ++v->version;
    for (i = 0; i < old_count; ++i) IInspectable_Release(old[i]);
    free(old); if (v->changed) v->changed(v->context); return S_OK;
}
static const IResourceDictionaryVectorVtbl vector_vtbl = {vector_query, vector_addref, vector_release, vector_iids, vector_name, vector_trust, vector_get, vector_size, vector_view, vector_index, vector_set, vector_insert, vector_remove, vector_append, vector_remove_end, vector_clear, vector_many, vector_replace};
DEFINE_IINSPECTABLE_(resource_view, IInspectable, struct resource_vector, from_view, view, &impl->iface)
static HRESULT WINAPI view_get(IInspectable *iface, UINT32 index, IInspectable **out) { return vector_get(&from_view(iface)->iface, index, out); }
static HRESULT WINAPI view_size(IInspectable *iface, UINT32 *out) { return vector_size(&from_view(iface)->iface, out); }
static HRESULT WINAPI view_index(IInspectable *iface, IInspectable *value, UINT32 *index, boolean *found) { return vector_index(&from_view(iface)->iface, value, index, found); }
static HRESULT WINAPI view_many(IInspectable *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual) { return vector_many(&from_view(iface)->iface, start, capacity, items, actual); }
static const struct resource_view_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get)(IInspectable *, UINT32, IInspectable **); HRESULT (WINAPI *size)(IInspectable *, UINT32 *); HRESULT (WINAPI *index)(IInspectable *, IInspectable *, UINT32 *, boolean *); HRESULT (WINAPI *many)(IInspectable *, UINT32, UINT32, IInspectable **, UINT32 *); } view_vtbl =
    {{resource_view_QueryInterface, resource_view_AddRef, resource_view_Release, resource_view_GetIids, resource_view_GetRuntimeClassName, resource_view_GetTrustLevel}, view_get, view_size, view_index, view_many};
struct resource_iterator { IInspectable iface; LONG ref; struct resource_vector *vector; UINT32 index, version; };
static struct resource_iterator *from_iterator(IInspectable *iface) { return CONTAINING_RECORD(iface, struct resource_iterator, iface); }
static HRESULT WINAPI iterator_query(IInspectable *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, from_iterator(iface)->vector->type->iterator)) return E_NOINTERFACE; *out = iface; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI iterator_addref(IInspectable *iface) { return InterlockedIncrement(&from_iterator(iface)->ref); }
static ULONG WINAPI iterator_release(IInspectable *iface)
{ struct resource_iterator *it = from_iterator(iface); ULONG ref = InterlockedDecrement(&it->ref); if (!ref) { IResourceDictionaryVector_Release(&it->vector->iface); free(it); } return ref; }
static HRESULT WINAPI iterator_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_name(IInspectable *iface, HSTRING *out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI iterator_current(IInspectable *iface, IInspectable **out)
{ struct resource_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = NULL; if (it->version != it->vector->version) return E_CHANGED_STATE; return vector_get(&it->vector->iface, it->index, out); }
static HRESULT WINAPI iterator_has(IInspectable *iface, boolean *out)
{ struct resource_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = FALSE; if (it->version != it->vector->version) return E_CHANGED_STATE; *out = it->index < it->vector->count; return S_OK; }
static HRESULT WINAPI iterator_next(IInspectable *iface, boolean *out)
{ struct resource_iterator *it = from_iterator(iface); if (!out) return E_POINTER; *out = FALSE; if (it->version != it->vector->version) return E_CHANGED_STATE; if (it->index < it->vector->count) ++it->index; *out = it->index < it->vector->count; return S_OK; }
static HRESULT WINAPI iterator_many(IInspectable *iface, UINT32 capacity, IInspectable **items, UINT32 *actual)
{ struct resource_iterator *it = from_iterator(iface); HRESULT hr; if (!actual) return E_POINTER; *actual = 0; if (it->version != it->vector->version) return E_CHANGED_STATE; hr = vector_many(&it->vector->iface, it->index, capacity, items, actual); if (SUCCEEDED(hr)) it->index += *actual; return hr; }
static const struct resource_iterator_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *current)(IInspectable *, IInspectable **); HRESULT (WINAPI *has)(IInspectable *, boolean *); HRESULT (WINAPI *next)(IInspectable *, boolean *); HRESULT (WINAPI *many)(IInspectable *, UINT32, IInspectable **, UINT32 *); } iterator_vtbl =
    {{iterator_query, iterator_addref, iterator_release, iterator_iids, iterator_name, iterator_trust}, iterator_current, iterator_has, iterator_next, iterator_many};
DEFINE_IINSPECTABLE_(resource_iterable, IInspectable, struct resource_vector, from_iterable, iterable, &impl->iface)
static HRESULT WINAPI iterable_first(IInspectable *iface, IInspectable **out)
{ struct resource_vector *v = from_iterable(iface); struct resource_iterator *it; if (!out) return E_POINTER; *out = NULL; if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY; it->iface.lpVtbl = &iterator_vtbl.inspectable; it->ref = 1; it->vector = v; it->version = v->version; IResourceDictionaryVector_AddRef(&v->iface); *out = &it->iface; return S_OK; }
static const struct resource_iterable_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *first)(IInspectable *, IInspectable **); } iterable_vtbl =
    {{resource_iterable_QueryInterface, resource_iterable_AddRef, resource_iterable_Release, resource_iterable_GetIids, resource_iterable_GetRuntimeClassName, resource_iterable_GetTrustLevel}, iterable_first};
static HRESULT create_vector(const struct vector_type *type, IInspectable **out)
{ struct resource_vector *v; if (!out) return E_POINTER; *out = NULL; if (!(v = calloc(1, sizeof(*v)))) return E_OUTOFMEMORY; v->iface.lpVtbl = &vector_vtbl; v->view.lpVtbl = &view_vtbl.inspectable; v->iterable.lpVtbl = &iterable_vtbl.inspectable; v->type = type; v->ref = 1; *out = (IInspectable *)&v->iface; return S_OK; }
HRESULT xaml_resource_vector_create(IResourceDictionaryVector **out) { return create_vector(&dictionary_type, (IInspectable **)out); }
HRESULT xaml_visual_vector_create(UINT32 kind, IInspectable **out)
{ if (kind > 7) return E_INVALIDARG; return create_vector(kind == 7 ? &menu_type : kind == 6 ? &keyframe_type : kind == 5 ? &timeline_type : kind == 4 ? &accelerator_type : kind == 3 ? &stop_type : kind == 2 ? &transition_type : kind == 1 ? &group_type : &state_type, out); }

HRESULT xaml_item_vector_create(IInspectable **out) { return create_vector(&inspectable_type, out); }
void xaml_item_vector_set_changed(IInspectable *iface, void (*changed)(void *), void *context)
{ struct resource_vector *v = from_vector((IResourceDictionaryVector *)iface); v->changed = changed; v->context = context; }
