/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include <string.h>
#include "private.h"

struct entry { HSTRING key, value; };
struct string_map
{
    IMap_HSTRING_HSTRING IMap_iface;
    IMapView_HSTRING_HSTRING IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_HSTRING IIterable_iface;
    LONG ref;
    SRWLOCK lock;
    struct entry *entries;
    UINT32 size;
    UINT64 generation;
};

static struct string_map *impl_from_map(IMap_HSTRING_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct string_map, IMap_iface);
}

static struct string_map *impl_from_view(IMapView_HSTRING_HSTRING *iface)
{
    return CONTAINING_RECORD(iface, struct string_map, IMapView_iface);
}

static HRESULT WINAPI map_query(IMap_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING)) *out = &impl_from_map(iface)->IIterable_iface;
    else if (IsEqualGUID(iid, &IID_IMapView_HSTRING_HSTRING)) *out = &impl_from_map(iface)->IMapView_iface;
    else if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
             IsEqualGUID(iid, &IID_IMap_HSTRING_HSTRING) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else return E_NOINTERFACE;
    IMap_HSTRING_HSTRING_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI map_addref(IMap_HSTRING_HSTRING *iface)
{
    return InterlockedIncrement(&impl_from_map(iface)->ref);
}
static ULONG WINAPI map_release(IMap_HSTRING_HSTRING *iface)
{
    struct string_map *map = impl_from_map(iface);
    ULONG ref = InterlockedDecrement(&map->ref);
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < map->size; ++i)
        {
            WindowsDeleteString(map->entries[i].key);
            WindowsDeleteString(map->entries[i].value);
        }
        free(map->entries);
        free(map);
    }
    return ref;
}
static HRESULT WINAPI map_iids(IMap_HSTRING_HSTRING *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(3 * sizeof(*result)))) return E_OUTOFMEMORY;
    result[0] = IID_IMap_HSTRING_HSTRING;
    result[1] = IID_IMapView_HSTRING_HSTRING;
    result[2] = IID_IIterable_IKeyValuePair_HSTRING_HSTRING;
    *count = 3; *iids = result;
    return S_OK;
}
static HRESULT WINAPI map_name(IMap_HSTRING_HSTRING *iface, HSTRING *name)
{
    if (!name) return E_POINTER;
    *name = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI map_trust(IMap_HSTRING_HSTRING *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static UINT32 find_key(struct string_map *map, HSTRING key)
{
    UINT32 i;
    INT32 order;
    for (i = 0; i < map->size; ++i)
    {
        WindowsCompareStringOrdinal(map->entries[i].key, key, &order);
        if (!order) break;
    }
    return i;
}
static HRESULT WINAPI map_lookup(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value)
{
    struct string_map *map = impl_from_map(iface);
    UINT32 index;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    AcquireSRWLockShared(&map->lock);
    index = find_key(map, key);
    hr = index == map->size ? E_BOUNDS : WindowsDuplicateString(map->entries[index].value, value);
    ReleaseSRWLockShared(&map->lock);
    return hr;
}
static HRESULT WINAPI map_size(IMap_HSTRING_HSTRING *iface, UINT32 *size)
{
    struct string_map *map = impl_from_map(iface);
    if (!size) return E_POINTER;
    AcquireSRWLockShared(&map->lock);
    *size = map->size;
    ReleaseSRWLockShared(&map->lock);
    return S_OK;
}
static HRESULT WINAPI map_has_key(IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *found)
{
    struct string_map *map = impl_from_map(iface);
    if (!found) return E_POINTER;
    AcquireSRWLockShared(&map->lock);
    *found = find_key(map, key) != map->size;
    ReleaseSRWLockShared(&map->lock);
    return S_OK;
}
static HRESULT WINAPI map_get_view(IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **out)
{
    if (!out) return E_POINTER;
    *out = &impl_from_map(iface)->IMapView_iface;
    IMap_HSTRING_HSTRING_AddRef(iface);
    return S_OK;
}
static HRESULT WINAPI map_insert(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced)
{
    struct string_map *map = impl_from_map(iface);
    struct entry *entries;
    HSTRING key_copy = NULL, value_copy = NULL;
    SIZE_T count, allocation;
    UINT32 index;
    HRESULT hr;
    if (!replaced) return E_POINTER;
    *replaced = FALSE;
    if (FAILED(hr = WindowsDuplicateString(key, &key_copy))) return hr;
    if (FAILED(hr = WindowsDuplicateString(value, &value_copy))) { WindowsDeleteString(key_copy); return hr; }
    AcquireSRWLockExclusive(&map->lock);
    index = find_key(map, key);
    count = (SIZE_T)map->size + 1;
    allocation = count * sizeof(*entries);
    if (index < map->size)
    {
        WindowsDeleteString(map->entries[index].value);
        map->entries[index].value = value_copy;
        *replaced = TRUE;
        ++map->generation;
        WindowsDeleteString(key_copy);
    }
    else if (map->size == ~(UINT32)0 || allocation / sizeof(*entries) != count ||
            !(entries = realloc(map->entries, allocation)))
    {
        WindowsDeleteString(key_copy);
        WindowsDeleteString(value_copy);
        hr = E_OUTOFMEMORY;
    }
    else
    {
        map->entries = entries;
        entries[index].key = key_copy;
        entries[index].value = value_copy;
        ++map->size;
        ++map->generation;
    }
    ReleaseSRWLockExclusive(&map->lock);
    return hr;
}
static HRESULT WINAPI map_remove(IMap_HSTRING_HSTRING *iface, HSTRING key)
{
    struct string_map *map = impl_from_map(iface);
    UINT32 index;
    AcquireSRWLockExclusive(&map->lock);
    index = find_key(map, key);
    if (index == map->size) { ReleaseSRWLockExclusive(&map->lock); return E_BOUNDS; }
    WindowsDeleteString(map->entries[index].key);
    WindowsDeleteString(map->entries[index].value);
    --map->size;
    ++map->generation;
    memmove(&map->entries[index], &map->entries[index + 1], (map->size - index) * sizeof(*map->entries));
    ReleaseSRWLockExclusive(&map->lock);
    return S_OK;
}
static HRESULT WINAPI map_clear(IMap_HSTRING_HSTRING *iface)
{
    struct string_map *map = impl_from_map(iface);
    UINT32 i;
    AcquireSRWLockExclusive(&map->lock);
    for (i = 0; i < map->size; ++i)
    {
        WindowsDeleteString(map->entries[i].key);
        WindowsDeleteString(map->entries[i].value);
    }
    if (map->size) ++map->generation;
    free(map->entries); map->entries = NULL; map->size = 0;
    ReleaseSRWLockExclusive(&map->lock);
    return S_OK;
}
static const IMap_HSTRING_HSTRINGVtbl map_vtbl = { map_query, map_addref, map_release, map_iids,
    map_name, map_trust, map_lookup, map_size, map_has_key, map_get_view, map_insert, map_remove, map_clear };

static HRESULT WINAPI view_query(IMapView_HSTRING_HSTRING *iface, REFIID iid, void **out)
{ return map_query(&impl_from_view(iface)->IMap_iface, iid, out); }
static ULONG WINAPI view_addref(IMapView_HSTRING_HSTRING *iface)
{ return map_addref(&impl_from_view(iface)->IMap_iface); }
static ULONG WINAPI view_release(IMapView_HSTRING_HSTRING *iface)
{ return map_release(&impl_from_view(iface)->IMap_iface); }
static HRESULT WINAPI view_iids(IMapView_HSTRING_HSTRING *iface, ULONG *count, IID **iids)
{ return map_iids(&impl_from_view(iface)->IMap_iface, count, iids); }
static HRESULT WINAPI view_name(IMapView_HSTRING_HSTRING *iface, HSTRING *name)
{ return map_name(&impl_from_view(iface)->IMap_iface, name); }
static HRESULT WINAPI view_trust(IMapView_HSTRING_HSTRING *iface, TrustLevel *level)
{ return map_trust(&impl_from_view(iface)->IMap_iface, level); }
static HRESULT WINAPI view_lookup(IMapView_HSTRING_HSTRING *iface, HSTRING key, HSTRING *value)
{ return map_lookup(&impl_from_view(iface)->IMap_iface, key, value); }
static HRESULT WINAPI view_size(IMapView_HSTRING_HSTRING *iface, UINT32 *size)
{ return map_size(&impl_from_view(iface)->IMap_iface, size); }
static HRESULT WINAPI view_has_key(IMapView_HSTRING_HSTRING *iface, HSTRING key, boolean *found)
{ return map_has_key(&impl_from_view(iface)->IMap_iface, key, found); }
static HRESULT WINAPI view_split(IMapView_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **first,
        IMapView_HSTRING_HSTRING **second)
{
    struct string_map *map = impl_from_view(iface);
    IMap_HSTRING_HSTRING *left = NULL, *right = NULL;
    boolean replaced;
    UINT32 i, middle;
    HRESULT hr = S_OK;
    if (!first || !second) return E_POINTER;
    *first = *second = NULL;
    AcquireSRWLockShared(&map->lock);
    if (map->size < 2) goto done;
    if (FAILED(hr = web_auth_create_string_map(&left)) || FAILED(hr = web_auth_create_string_map(&right))) goto done;
    middle = map->size / 2;
    for (i = 0; i < map->size; ++i)
    {
        IMap_HSTRING_HSTRING *target = i < middle ? left : right;
        if (FAILED(hr = IMap_HSTRING_HSTRING_Insert(target, map->entries[i].key, map->entries[i].value, &replaced))) goto done;
    }
    if (FAILED(hr = IMap_HSTRING_HSTRING_GetView(left, first)) ||
        FAILED(hr = IMap_HSTRING_HSTRING_GetView(right, second)))
    {
        if (*first) IMapView_HSTRING_HSTRING_Release(*first);
        if (*second) IMapView_HSTRING_HSTRING_Release(*second);
        *first = *second = NULL;
    }
done:
    ReleaseSRWLockShared(&map->lock);
    if (left) IMap_HSTRING_HSTRING_Release(left);
    if (right) IMap_HSTRING_HSTRING_Release(right);
    return hr;
}
static const IMapView_HSTRING_HSTRINGVtbl view_vtbl = { view_query, view_addref, view_release, view_iids,
    view_name, view_trust, view_lookup, view_size, view_has_key, view_split };

static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl iterable_vtbl;

HRESULT web_auth_create_string_map(IMap_HSTRING_HSTRING **out)
{
    struct string_map *map;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(map = calloc(1, sizeof(*map)))) return E_OUTOFMEMORY;
    map->IMap_iface.lpVtbl = &map_vtbl;
    map->IMapView_iface.lpVtbl = &view_vtbl;
    map->IIterable_iface.lpVtbl = &iterable_vtbl;
    map->ref = 1;
    InitializeSRWLock(&map->lock);
    *out = &map->IMap_iface;
    return S_OK;
}

struct string_pair
{
    IKeyValuePair_HSTRING_HSTRING iface;
    LONG ref;
    HSTRING key, value;
};
static struct string_pair *from_pair(IKeyValuePair_HSTRING_HSTRING *iface)
{ return CONTAINING_RECORD(iface, struct string_pair, iface); }
static HRESULT WINAPI pair_query(IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_HSTRING)) return E_NOINTERFACE;
    *out = iface; IKeyValuePair_HSTRING_HSTRING_AddRef(iface); return S_OK;
}
static ULONG WINAPI pair_addref(IKeyValuePair_HSTRING_HSTRING *iface) { return InterlockedIncrement(&from_pair(iface)->ref); }
static ULONG WINAPI pair_release(IKeyValuePair_HSTRING_HSTRING *iface)
{
    struct string_pair *pair = from_pair(iface);
    ULONG ref = InterlockedDecrement(&pair->ref);
    if (!ref) { WindowsDeleteString(pair->key); WindowsDeleteString(pair->value); free(pair); }
    return ref;
}
static HRESULT WINAPI pair_iids(IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IKeyValuePair_HSTRING_HSTRING; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI pair_name(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pair_trust(IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI pair_key(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *out)
{ return out ? WindowsDuplicateString(from_pair(iface)->key, out) : E_POINTER; }
static HRESULT WINAPI pair_value(IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *out)
{ return out ? WindowsDuplicateString(from_pair(iface)->value, out) : E_POINTER; }
static const IKeyValuePair_HSTRING_HSTRINGVtbl pair_vtbl = {pair_query, pair_addref, pair_release,
    pair_iids, pair_name, pair_trust, pair_key, pair_value};
static HRESULT create_pair(const struct entry *entry, IKeyValuePair_HSTRING_HSTRING **out)
{
    struct string_pair *pair;
    HRESULT hr;
    *out = NULL;
    if (!(pair = calloc(1, sizeof(*pair)))) return E_OUTOFMEMORY;
    pair->iface.lpVtbl = &pair_vtbl; pair->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(entry->key, &pair->key)) ||
        FAILED(hr = WindowsDuplicateString(entry->value, &pair->value)))
    { IKeyValuePair_HSTRING_HSTRING_Release(&pair->iface); return hr; }
    *out = &pair->iface;
    return S_OK;
}

struct string_iterator
{
    IIterator_IKeyValuePair_HSTRING_HSTRING iface;
    LONG ref;
    struct string_map *map;
    UINT64 generation;
    UINT32 position;
};
static struct string_iterator *from_iterator(IIterator_IKeyValuePair_HSTRING_HSTRING *iface)
{ return CONTAINING_RECORD(iface, struct string_iterator, iface); }
static HRESULT WINAPI iterator_query(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_HSTRING)) return E_NOINTERFACE;
    *out = iface; IIterator_IKeyValuePair_HSTRING_HSTRING_AddRef(iface); return S_OK;
}
static ULONG WINAPI iterator_addref(IIterator_IKeyValuePair_HSTRING_HSTRING *iface) { return InterlockedIncrement(&from_iterator(iface)->ref); }
static ULONG WINAPI iterator_release(IIterator_IKeyValuePair_HSTRING_HSTRING *iface)
{
    struct string_iterator *iterator = from_iterator(iface);
    ULONG ref = InterlockedDecrement(&iterator->ref);
    if (!ref) { IMap_HSTRING_HSTRING_Release(&iterator->map->IMap_iface); free(iterator); }
    return ref;
}
static HRESULT WINAPI iterator_iids(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IIterator_IKeyValuePair_HSTRING_HSTRING; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI iterator_name(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI iterator_trust(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI iterator_current(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, IKeyValuePair_HSTRING_HSTRING **out)
{
    struct string_iterator *it = from_iterator(iface);
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&it->map->lock);
    if (it->generation != it->map->generation) hr = E_CHANGED_STATE;
    else if (it->position >= it->map->size) hr = E_BOUNDS;
    else hr = create_pair(&it->map->entries[it->position], out);
    ReleaseSRWLockShared(&it->map->lock);
    return hr;
}
static HRESULT WINAPI iterator_has(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *out)
{
    struct string_iterator *it = from_iterator(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = FALSE;
    AcquireSRWLockShared(&it->map->lock);
    if (it->generation != it->map->generation) hr = E_CHANGED_STATE;
    else *out = it->position < it->map->size;
    ReleaseSRWLockShared(&it->map->lock);
    return hr;
}
static HRESULT WINAPI iterator_next(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, boolean *out)
{
    struct string_iterator *it = from_iterator(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = FALSE;
    AcquireSRWLockExclusive(&it->map->lock);
    if (it->generation != it->map->generation) hr = E_CHANGED_STATE;
    else if (it->position < it->map->size) { ++it->position; *out = it->position < it->map->size; }
    ReleaseSRWLockExclusive(&it->map->lock);
    return hr;
}
static HRESULT WINAPI iterator_many(IIterator_IKeyValuePair_HSTRING_HSTRING *iface, UINT32 capacity,
        IKeyValuePair_HSTRING_HSTRING **items, UINT32 *out)
{
    struct string_iterator *it = from_iterator(iface);
    UINT32 count = 0, pos;
    HRESULT hr = S_OK;
    if (!out || (capacity && !items)) return E_POINTER;
    *out = 0;
    AcquireSRWLockExclusive(&it->map->lock);
    if (it->generation != it->map->generation) hr = E_CHANGED_STATE;
    else
    {
        pos = it->position;
        while (count < capacity && pos < it->map->size)
        {
            if (FAILED(hr = create_pair(&it->map->entries[pos], &items[count]))) break;
            ++pos; ++count;
        }
        if (SUCCEEDED(hr)) { it->position = pos; *out = count; }
    }
    ReleaseSRWLockExclusive(&it->map->lock);
    if (FAILED(hr)) while (count) { --count; IKeyValuePair_HSTRING_HSTRING_Release(items[count]); items[count] = NULL; }
    return hr;
}
static const IIterator_IKeyValuePair_HSTRING_HSTRINGVtbl iterator_vtbl = {iterator_query, iterator_addref,
    iterator_release, iterator_iids, iterator_name, iterator_trust, iterator_current, iterator_has, iterator_next, iterator_many};

static struct string_map *from_iterable(IIterable_IKeyValuePair_HSTRING_HSTRING *iface)
{ return CONTAINING_RECORD(iface, struct string_map, IIterable_iface); }
static HRESULT WINAPI iterable_query(IIterable_IKeyValuePair_HSTRING_HSTRING *iface, REFIID iid, void **out)
{ return map_query(&from_iterable(iface)->IMap_iface, iid, out); }
static ULONG WINAPI iterable_addref(IIterable_IKeyValuePair_HSTRING_HSTRING *iface)
{ return map_addref(&from_iterable(iface)->IMap_iface); }
static ULONG WINAPI iterable_release(IIterable_IKeyValuePair_HSTRING_HSTRING *iface)
{ return map_release(&from_iterable(iface)->IMap_iface); }
static HRESULT WINAPI iterable_iids(IIterable_IKeyValuePair_HSTRING_HSTRING *iface, ULONG *count, IID **out)
{ return map_iids(&from_iterable(iface)->IMap_iface, count, out); }
static HRESULT WINAPI iterable_name(IIterable_IKeyValuePair_HSTRING_HSTRING *iface, HSTRING *out)
{ return map_name(&from_iterable(iface)->IMap_iface, out); }
static HRESULT WINAPI iterable_trust(IIterable_IKeyValuePair_HSTRING_HSTRING *iface, TrustLevel *out)
{ return map_trust(&from_iterable(iface)->IMap_iface, out); }
static HRESULT WINAPI iterable_first(IIterable_IKeyValuePair_HSTRING_HSTRING *iface,
        IIterator_IKeyValuePair_HSTRING_HSTRING **out)
{
    struct string_map *map = from_iterable(iface);
    struct string_iterator *it;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &iterator_vtbl; it->ref = 1; it->map = map;
    IMap_HSTRING_HSTRING_AddRef(&map->IMap_iface);
    AcquireSRWLockShared(&map->lock);
    it->generation = map->generation;
    ReleaseSRWLockShared(&map->lock);
    *out = &it->iface;
    return S_OK;
}
static const IIterable_IKeyValuePair_HSTRING_HSTRINGVtbl iterable_vtbl = {iterable_query, iterable_addref,
    iterable_release, iterable_iids, iterable_name, iterable_trust, iterable_first};
