/* Package-scoped local settings backed by the user's Wine registry. */
#include "private.h"
#include "appmodel.h"
#include "winreg.h"
#include "roapi.h"
#include <stdlib.h>
#include <wchar.h>
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(data);

struct settings_map
{
    IPropertySet property_set;
    IMap_HSTRING_IInspectable map;
    IObservableMap_HSTRING_IInspectable observable;
    LONG ref;
    HKEY key;
};
static struct settings_map *from_property_set(IPropertySet *iface)
{ return CONTAINING_RECORD(iface, struct settings_map, property_set); }
static HRESULT WINAPI set_query(IPropertySet *iface, REFIID iid, void **out)
{
    struct settings_map *set = from_property_set(iface);
    TRACE("settings interface %s\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPropertySet)) *out = &set->property_set;
    else if (IsEqualGUID(iid, &IID_IMap_HSTRING_IInspectable)) *out = &set->map;
    else if (IsEqualGUID(iid, &IID_IObservableMap_HSTRING_IInspectable)) *out = &set->observable;
    else return E_NOINTERFACE;
    IPropertySet_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI set_addref(IPropertySet *iface) { return InterlockedIncrement(&from_property_set(iface)->ref); }
static ULONG WINAPI set_release(IPropertySet *iface)
{
    struct settings_map *set = from_property_set(iface);
    ULONG ref = InterlockedDecrement(&set->ref);
    if (!ref) { RegCloseKey(set->key); free(set); }
    return ref;
}
static HRESULT WINAPI set_iids(IPropertySet *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI set_name(IPropertySet *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.Foundation.Collections.PropertySet"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI set_trust(IPropertySet *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IPropertySetVtbl set_vtbl = {set_query, set_addref, set_release, set_iids, set_name, set_trust};
DEFINE_IINSPECTABLE_(map, IMap_HSTRING_IInspectable, struct settings_map, from_map, map, &impl->property_set)
DEFINE_IINSPECTABLE_(observable, IObservableMap_HSTRING_IInspectable, struct settings_map, from_observable, observable, &impl->property_set)
static WCHAR *key_name(HSTRING key)
{
    static const WCHAR hex[] = L"0123456789abcdef";
    UINT32 len, i;
    const WCHAR *text = WindowsGetStringRawBuffer(key, &len);
    WCHAR *result;
    if (len > 4000 || !(result = malloc(((SIZE_T)len * 4 + 2) * sizeof(WCHAR)))) return NULL;
    result[0] = 'v';
    for (i = 0; i < len; ++i)
    {
        result[1 + i * 4] = hex[(text[i] >> 12) & 15];
        result[2 + i * 4] = hex[(text[i] >> 8) & 15];
        result[3 + i * 4] = hex[(text[i] >> 4) & 15];
        result[4 + i * 4] = hex[text[i] & 15];
    }
    result[1 + len * 4] = 0;
    return result;
}
static HRESULT property_statics(IPropertyValueStatics **out)
{
    static const WCHAR name[] = L"Windows.Foundation.PropertyValue";
    HSTRING string;
    HRESULT hr;
    if (FAILED(hr = WindowsCreateString(name, ARRAY_SIZE(name) - 1, &string))) return hr;
    hr = RoGetActivationFactory(string, &IID_IPropertyValueStatics, (void **)out);
    WindowsDeleteString(string);
    return hr;
}
union scalar { boolean b; INT32 i32; UINT32 u32; INT64 i64; UINT64 u64; FLOAT f; DOUBLE d; struct Size size; };
static HRESULT WINAPI map_lookup(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **out)
{
    struct settings_map *set = from_map(iface);
    IPropertyValueStatics *statics;
    WCHAR *name;
    BYTE *data;
    DWORD size = 0, regtype, type;
    LONG error;
    HRESULT hr;
    HSTRING string;
    union scalar scalar;
    TRACE("lookup %s\n", debugstr_hstring(key));
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(name = key_name(key))) return E_OUTOFMEMORY;
    error = RegQueryValueExW(set->key, name, NULL, &regtype, NULL, &size);
    /* App settings callers use a null value to detect an absent setting. */
    if (error == ERROR_FILE_NOT_FOUND) { free(name); return S_OK; }
    if (error || regtype != REG_BINARY || size < sizeof(type) || size > 1024 * 1024)
    { free(name); return error ? HRESULT_FROM_WIN32(error) : E_FAIL; }
    if (!(data = malloc(size))) { free(name); return E_OUTOFMEMORY; }
    error = RegQueryValueExW(set->key, name, NULL, &regtype, data, &size);
    free(name);
    if (error) { free(data); return HRESULT_FROM_WIN32(error); }
    memcpy(&type, data, sizeof(type));
    if (type != PropertyType_String && type != PropertyType_SingleArray && size - sizeof(type) > sizeof(scalar)) { free(data); return E_FAIL; }
    memset(&scalar, 0, sizeof(scalar));
    if (type != PropertyType_String && type != PropertyType_SingleArray) memcpy(&scalar, data + sizeof(type), size - sizeof(type));
    if (FAILED(hr = property_statics(&statics))) { free(data); return hr; }
#define SCALAR_CASE(t, field, method) case PropertyType_##t: if (size != sizeof(type) + sizeof(scalar.field)) hr = E_FAIL; else hr = IPropertyValueStatics_Create##method(statics, scalar.field, out); break
    switch (type)
    {
        SCALAR_CASE(Boolean, b, Boolean);
        SCALAR_CASE(Int32, i32, Int32);
        SCALAR_CASE(UInt32, u32, UInt32);
        SCALAR_CASE(Int64, i64, Int64);
        SCALAR_CASE(UInt64, u64, UInt64);
        SCALAR_CASE(Single, f, Single);
        SCALAR_CASE(Double, d, Double);
        SCALAR_CASE(Size, size, Size);
        case PropertyType_SingleArray:
            if ((size - sizeof(type)) % sizeof(FLOAT)) { hr = E_FAIL; break; }
            hr = IPropertyValueStatics_CreateSingleArray(statics, (size - sizeof(type)) / sizeof(FLOAT),
                    (FLOAT *)(data + sizeof(type)), out);
            break;
        case PropertyType_String:
            if ((size - sizeof(type)) % sizeof(WCHAR)) { hr = E_FAIL; break; }
            hr = WindowsCreateString((WCHAR *)(data + sizeof(type)), (size - sizeof(type)) / sizeof(WCHAR), &string);
            if (SUCCEEDED(hr)) { hr = IPropertyValueStatics_CreateString(statics, string, out); WindowsDeleteString(string); }
            break;
        default: hr = E_NOTIMPL;
    }
#undef SCALAR_CASE
    IPropertyValueStatics_Release(statics);
    free(data);
    return hr;
}
static HRESULT WINAPI map_size(IMap_HSTRING_IInspectable *iface, UINT32 *out)
{
    DWORD count;
    LONG error;
    if (!out) return E_POINTER;
    error = RegQueryInfoKeyW(from_map(iface)->key, NULL, NULL, NULL, NULL, NULL, NULL, &count, NULL, NULL, NULL, NULL);
    if (error) return HRESULT_FROM_WIN32(error);
    *out = count;
    return S_OK;
}
static HRESULT WINAPI map_has_key(IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *out)
{
    WCHAR *name;
    LONG error;
    TRACE("has key %s\n", debugstr_hstring(key));
    if (!out) return E_POINTER;
    *out = FALSE;
    if (!(name = key_name(key))) return E_OUTOFMEMORY;
    error = RegQueryValueExW(from_map(iface)->key, name, NULL, NULL, NULL, NULL);
    free(name);
    if (error == ERROR_FILE_NOT_FOUND) return S_OK;
    if (error) return HRESULT_FROM_WIN32(error);
    *out = TRUE;
    return S_OK;
}
static HRESULT WINAPI map_view(IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI map_insert(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *value, boolean *replaced)
{
    IPropertyValue *property;
    enum PropertyType type;
    union scalar scalar;
    HSTRING string = NULL;
    FLOAT *array = NULL;
    const BYTE *payload = (BYTE *)&scalar;
    BYTE *data;
    UINT32 len, count;
    DWORD size = 0;
    WCHAR *name;
    HRESULT hr;
    LONG error;
    if (!value || !replaced) return E_POINTER;
    *replaced = FALSE;
    if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property))) return hr;
    if (FAILED(hr = IPropertyValue_get_Type(property, &type))) goto done;
#define SCALAR_CASE(t, field, method) case PropertyType_##t: size = sizeof(scalar.field); hr = IPropertyValue_Get##method(property, &scalar.field); break
    switch (type)
    {
        SCALAR_CASE(Boolean, b, Boolean);
        SCALAR_CASE(Int32, i32, Int32);
        SCALAR_CASE(UInt32, u32, UInt32);
        SCALAR_CASE(Int64, i64, Int64);
        SCALAR_CASE(UInt64, u64, UInt64);
        SCALAR_CASE(Single, f, Single);
        SCALAR_CASE(Double, d, Double);
        SCALAR_CASE(Size, size, Size);
        case PropertyType_SingleArray:
            hr = IPropertyValue_GetSingleArray(property, &count, &array);
            if (SUCCEEDED(hr))
            {
                if (count > (1024 * 1024 - sizeof(type)) / sizeof(*array)) hr = E_INVALIDARG;
                else { payload = (const BYTE *)array; size = count * sizeof(*array); }
            }
            break;
        case PropertyType_String:
            hr = IPropertyValue_GetString(property, &string);
            if (SUCCEEDED(hr)) { payload = (const BYTE *)WindowsGetStringRawBuffer(string, &len); if (len > 524286) hr = E_INVALIDARG; else size = len * sizeof(WCHAR); }
            break;
        default: hr = E_NOTIMPL;
    }
#undef SCALAR_CASE
    if (FAILED(hr)) goto done;
    if (!(name = key_name(key))) { hr = E_OUTOFMEMORY; goto done; }
    if (!(data = malloc(sizeof(type) + size))) { free(name); hr = E_OUTOFMEMORY; goto done; }
    memcpy(data, &type, sizeof(type));
    if (size) memcpy(data + sizeof(type), payload, size);
    error = RegQueryValueExW(from_map(iface)->key, name, NULL, NULL, NULL, NULL);
    if (error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND) hr = HRESULT_FROM_WIN32(error);
    else
    {
        *replaced = error == ERROR_SUCCESS;
        error = RegSetValueExW(from_map(iface)->key, name, 0, REG_BINARY, data, sizeof(type) + size);
        hr = error ? HRESULT_FROM_WIN32(error) : S_OK;
    }
    free(data); free(name);
done:
    CoTaskMemFree(array);
    WindowsDeleteString(string);
    IPropertyValue_Release(property);
    return hr;
}
static HRESULT WINAPI map_remove(IMap_HSTRING_IInspectable *iface, HSTRING key)
{
    WCHAR *name = key_name(key);
    LONG error;
    if (!name) return E_OUTOFMEMORY;
    error = RegDeleteValueW(from_map(iface)->key, name);
    free(name);
    return error == ERROR_FILE_NOT_FOUND ? E_BOUNDS : error ? HRESULT_FROM_WIN32(error) : S_OK;
}
static HRESULT WINAPI map_clear(IMap_HSTRING_IInspectable *iface)
{
    WCHAR name[16002];
    DWORD len;
    LONG error;
    do
    {
        len = ARRAY_SIZE(name);
        error = RegEnumValueW(from_map(iface)->key, 0, name, &len, NULL, NULL, NULL, NULL);
        if (!error) error = RegDeleteValueW(from_map(iface)->key, name);
    } while (!error);
    return error == ERROR_NO_MORE_ITEMS ? S_OK : HRESULT_FROM_WIN32(error);
}
static const IMap_HSTRING_IInspectableVtbl map_vtbl = {map_QueryInterface, map_AddRef, map_Release, map_GetIids,
    map_GetRuntimeClassName, map_GetTrustLevel, map_lookup, map_size, map_has_key, map_view, map_insert, map_remove, map_clear};
static HRESULT WINAPI observable_add(IObservableMap_HSTRING_IInspectable *iface, IMapChangedEventHandler_HSTRING_IInspectable *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI observable_remove(IObservableMap_HSTRING_IInspectable *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const IObservableMap_HSTRING_IInspectableVtbl observable_vtbl = {observable_QueryInterface, observable_AddRef,
    observable_Release, observable_GetIids, observable_GetRuntimeClassName, observable_GetTrustLevel, observable_add, observable_remove};

struct container { IApplicationDataContainer iface; LONG ref; IPropertySet *values; HSTRING name; };
static struct container *from_container(IApplicationDataContainer *iface) { return CONTAINING_RECORD(iface, struct container, iface); }
static HRESULT WINAPI container_query(IApplicationDataContainer *iface, REFIID iid, void **out)
{
    TRACE("container interface %s\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IApplicationDataContainer)) return E_NOINTERFACE;
    *out = iface; IApplicationDataContainer_AddRef(iface); return S_OK;
}
static ULONG WINAPI container_addref(IApplicationDataContainer *iface) { return InterlockedIncrement(&from_container(iface)->ref); }
static ULONG WINAPI container_release(IApplicationDataContainer *iface)
{ struct container *c = from_container(iface); ULONG ref = InterlockedDecrement(&c->ref); if (!ref) { IPropertySet_Release(c->values); WindowsDeleteString(c->name); free(c); } return ref; }
static HRESULT WINAPI container_iids(IApplicationDataContainer *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI container_class(IApplicationDataContainer *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.Storage.ApplicationDataContainer"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI container_trust(IApplicationDataContainer *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI container_name(IApplicationDataContainer *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(from_container(iface)->name, out); }
static HRESULT WINAPI container_locality(IApplicationDataContainer *iface, ApplicationDataLocality *out)
{ if (!out) return E_POINTER; *out = ApplicationDataLocality_Local; return S_OK; }
static HRESULT WINAPI container_values(IApplicationDataContainer *iface, IPropertySet **out)
{ TRACE("container values\n"); if (!out) return E_POINTER; *out = from_container(iface)->values; IPropertySet_AddRef(*out); return S_OK; }
static HRESULT WINAPI container_create(IApplicationDataContainer *iface, HSTRING name,
        ApplicationDataCreateDisposition disposition, IApplicationDataContainer **out);

struct children_view;

struct children_entry
{
    IKeyValuePair_HSTRING_ApplicationDataContainer iface;
    struct children_view *view;
    IApplicationDataContainer *child;
};

struct children_view
{
    IMapView_HSTRING_ApplicationDataContainer iface;
    IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer iterable;
    LONG ref;
    UINT32 size;
    struct children_entry entries[];
};

static struct children_view *from_children_view(IMapView_HSTRING_ApplicationDataContainer *iface)
{
    return CONTAINING_RECORD(iface, struct children_view, iface);
}

static HRESULT WINAPI children_view_query(IMapView_HSTRING_ApplicationDataContainer *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_ApplicationDataContainer))
        *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer))
        *out = &from_children_view(iface)->iterable;
    else return E_NOINTERFACE;
    IMapView_HSTRING_ApplicationDataContainer_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI children_view_addref(IMapView_HSTRING_ApplicationDataContainer *iface)
{
    return InterlockedIncrement(&from_children_view(iface)->ref);
}

static ULONG WINAPI children_view_release(IMapView_HSTRING_ApplicationDataContainer *iface)
{
    struct children_view *view = from_children_view(iface);
    ULONG ref = InterlockedDecrement(&view->ref);

    if (!ref)
    {
        for (UINT32 i = 0; i < view->size; ++i) IApplicationDataContainer_Release(view->entries[i].child);
        free(view);
    }
    return ref;
}

static HRESULT copy_iids(const IID *supported, ULONG size, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(size * sizeof(**iids)))) return E_OUTOFMEMORY;
    memcpy(*iids, supported, size * sizeof(**iids));
    *count = size;
    return S_OK;
}

static HRESULT WINAPI children_view_iids(IMapView_HSTRING_ApplicationDataContainer *iface, ULONG *count, IID **iids)
{
    const IID supported[] =
    {
        IID_IMapView_HSTRING_ApplicationDataContainer,
        IID_IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer,
    };

    return copy_iids(supported, ARRAY_SIZE(supported), count, iids);
}

static HRESULT WINAPI children_view_class(IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING *name)
{
    if (!name) return E_POINTER;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI children_view_trust(IMapView_HSTRING_ApplicationDataContainer *iface, TrustLevel *trust)
{
    if (!trust) return E_POINTER;
    *trust = BaseTrust;
    return S_OK;
}

static IApplicationDataContainer *children_view_find(struct children_view *view, HSTRING key)
{
    for (UINT32 i = 0; i < view->size; ++i)
    {
        IApplicationDataContainer *child = view->entries[i].child;
        INT32 order;

        if (SUCCEEDED(WindowsCompareStringOrdinal(from_container(child)->name, key, &order)) && !order)
            return child;
    }
    return NULL;
}

static HRESULT WINAPI children_view_lookup(IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key,
        IApplicationDataContainer **out)
{
    if (!out) return E_POINTER;
    if (!(*out = children_view_find(from_children_view(iface), key))) return E_BOUNDS;
    IApplicationDataContainer_AddRef(*out);
    return S_OK;
}

static HRESULT WINAPI children_view_size(IMapView_HSTRING_ApplicationDataContainer *iface, UINT32 *size)
{
    if (!size) return E_POINTER;
    *size = from_children_view(iface)->size;
    return S_OK;
}

static HRESULT WINAPI children_view_has_key(IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key, boolean *found)
{
    if (!found) return E_POINTER;
    *found = !!children_view_find(from_children_view(iface), key);
    return S_OK;
}

static struct children_view *children_view_alloc(SIZE_T count);

static HRESULT WINAPI children_view_split(IMapView_HSTRING_ApplicationDataContainer *iface,
        IMapView_HSTRING_ApplicationDataContainer **first, IMapView_HSTRING_ApplicationDataContainer **second)
{
    struct children_view *view = from_children_view(iface), *left, *right;
    UINT32 middle = view->size / 2;

    if (!first || !second) return E_POINTER;
    *first = *second = NULL;
    if (!middle) return S_OK;
    if (!(left = children_view_alloc(middle))) return E_OUTOFMEMORY;
    if (!(right = children_view_alloc(view->size - middle)))
    {
        IMapView_HSTRING_ApplicationDataContainer_Release(&left->iface);
        return E_OUTOFMEMORY;
    }
    for (UINT32 i = 0; i < view->size; ++i)
    {
        struct children_view *part = i < middle ? left : right;
        IApplicationDataContainer_AddRef(view->entries[i].child);
        part->entries[part->size++].child = view->entries[i].child;
    }
    *first = &left->iface;
    *second = &right->iface;
    return S_OK;
}

static const IMapView_HSTRING_ApplicationDataContainerVtbl children_view_vtbl =
{
    children_view_query, children_view_addref, children_view_release, children_view_iids,
    children_view_class, children_view_trust, children_view_lookup, children_view_size,
    children_view_has_key, children_view_split,
};

static struct children_entry *from_children_entry(IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    return CONTAINING_RECORD(iface, struct children_entry, iface);
}

static HRESULT WINAPI children_entry_query(IKeyValuePair_HSTRING_ApplicationDataContainer *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_ApplicationDataContainer))
        return E_NOINTERFACE;
    IKeyValuePair_HSTRING_ApplicationDataContainer_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI children_entry_addref(IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    return children_view_addref(&from_children_entry(iface)->view->iface);
}

static ULONG WINAPI children_entry_release(IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    return children_view_release(&from_children_entry(iface)->view->iface);
}

static HRESULT WINAPI children_entry_iids(IKeyValuePair_HSTRING_ApplicationDataContainer *iface, ULONG *count, IID **iids)
{
    return copy_iids(&IID_IKeyValuePair_HSTRING_ApplicationDataContainer, 1, count, iids);
}

static HRESULT WINAPI children_entry_class(IKeyValuePair_HSTRING_ApplicationDataContainer *iface, HSTRING *name)
{
    if (!name) return E_POINTER;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI children_entry_trust(IKeyValuePair_HSTRING_ApplicationDataContainer *iface, TrustLevel *trust)
{
    if (!trust) return E_POINTER;
    *trust = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI children_entry_key(IKeyValuePair_HSTRING_ApplicationDataContainer *iface, HSTRING *key)
{
    if (!key) return E_POINTER;
    return WindowsDuplicateString(from_container(from_children_entry(iface)->child)->name, key);
}

static HRESULT WINAPI children_entry_value(IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        IApplicationDataContainer **value)
{
    if (!value) return E_POINTER;
    *value = from_children_entry(iface)->child;
    IApplicationDataContainer_AddRef(*value);
    return S_OK;
}

static const IKeyValuePair_HSTRING_ApplicationDataContainerVtbl children_entry_vtbl =
{
    children_entry_query, children_entry_addref, children_entry_release, children_entry_iids,
    children_entry_class, children_entry_trust, children_entry_key, children_entry_value,
};

struct children_iterator
{
    IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer iface;
    struct children_view *view;
    LONG ref;
    UINT32 index;
};

static struct children_iterator *from_children_iterator(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    return CONTAINING_RECORD(iface, struct children_iterator, iface);
}

static HRESULT WINAPI children_iterator_query(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer))
        return E_NOINTERFACE;
    IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI children_iterator_addref(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    return InterlockedIncrement(&from_children_iterator(iface)->ref);
}

static ULONG WINAPI children_iterator_release(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface)
{
    struct children_iterator *iterator = from_children_iterator(iface);
    ULONG ref = InterlockedDecrement(&iterator->ref);

    if (!ref)
    {
        children_view_release(&iterator->view->iface);
        free(iterator);
    }
    return ref;
}

static HRESULT WINAPI children_iterator_iids(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        ULONG *count, IID **iids)
{
    return copy_iids(&IID_IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer, 1, count, iids);
}

static HRESULT WINAPI children_iterator_class(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        HSTRING *name)
{
    if (!name) return E_POINTER;
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI children_iterator_trust(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        TrustLevel *trust)
{
    if (!trust) return E_POINTER;
    *trust = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI children_iterator_current(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        IKeyValuePair_HSTRING_ApplicationDataContainer **value)
{
    struct children_iterator *iterator = from_children_iterator(iface);

    if (!value) return E_POINTER;
    *value = NULL;
    if (iterator->index >= iterator->view->size) return E_BOUNDS;
    *value = &iterator->view->entries[iterator->index].iface;
    IKeyValuePair_HSTRING_ApplicationDataContainer_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI children_iterator_has_current(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        boolean *current)
{
    struct children_iterator *iterator = from_children_iterator(iface);

    if (!current) return E_POINTER;
    *current = iterator->index < iterator->view->size;
    return S_OK;
}

static HRESULT WINAPI children_iterator_move_next(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        boolean *current)
{
    struct children_iterator *iterator = from_children_iterator(iface);

    if (!current) return E_POINTER;
    if (iterator->index < iterator->view->size) ++iterator->index;
    *current = iterator->index < iterator->view->size;
    return S_OK;
}

static HRESULT WINAPI children_iterator_get_many(IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        UINT32 capacity, IKeyValuePair_HSTRING_ApplicationDataContainer **values, UINT32 *count)
{
    struct children_iterator *iterator = from_children_iterator(iface);
    UINT32 size = min(capacity, iterator->view->size - iterator->index);

    if (!count || (capacity && !values)) return E_POINTER;
    for (UINT32 i = 0; i < size; ++i)
    {
        values[i] = &iterator->view->entries[iterator->index++].iface;
        IKeyValuePair_HSTRING_ApplicationDataContainer_AddRef(values[i]);
    }
    *count = size;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_ApplicationDataContainerVtbl children_iterator_vtbl =
{
    children_iterator_query, children_iterator_addref, children_iterator_release, children_iterator_iids,
    children_iterator_class, children_iterator_trust, children_iterator_current, children_iterator_has_current,
    children_iterator_move_next, children_iterator_get_many,
};

DEFINE_IINSPECTABLE_(children_iterable, IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer,
                    struct children_view, from_children_iterable, iterable, &impl->iface)

static HRESULT WINAPI children_iterable_first(IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer **out)
{
    struct children_iterator *iterator;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->iface.lpVtbl = &children_iterator_vtbl;
    iterator->view = from_children_iterable(iface);
    iterator->ref = 1;
    children_view_addref(&iterator->view->iface);
    *out = &iterator->iface;
    return S_OK;
}

static const IIterable_IKeyValuePair_HSTRING_ApplicationDataContainerVtbl children_iterable_vtbl =
{
    children_iterable_QueryInterface, children_iterable_AddRef, children_iterable_Release,
    children_iterable_GetIids, children_iterable_GetRuntimeClassName, children_iterable_GetTrustLevel,
    children_iterable_first,
};

static struct children_view *children_view_alloc(SIZE_T count)
{
    struct children_view *view;

    if (count > (SIZE_MAX - sizeof(*view)) / sizeof(*view->entries)) return NULL;
    if (!(view = calloc(1, sizeof(*view) + count * sizeof(*view->entries)))) return NULL;
    view->iface.lpVtbl = &children_view_vtbl;
    view->iterable.lpVtbl = &children_iterable_vtbl;
    for (SIZE_T i = 0; i < count; ++i)
    {
        view->entries[i].iface.lpVtbl = &children_entry_vtbl;
        view->entries[i].view = view;
    }
    view->ref = 1;
    return view;
}

static int hex_digit(WCHAR digit)
{
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
    return -1;
}

static BOOL decode_container_name(WCHAR *name, DWORD *length)
{
    if (name[0] != 'c' || *length <= 1 || (*length - 1) % 4) return FALSE;
    *length = (*length - 1) / 4;
    for (DWORD i = 0; i < *length; ++i)
    {
        WCHAR value = 0;

        for (DWORD j = 0; j < 4; ++j)
        {
            int digit = hex_digit(name[1 + i * 4 + j]);

            if (digit < 0) return FALSE;
            value = (value << 4) | digit;
        }
        name[i] = value;
    }
    return TRUE;
}

static HRESULT WINAPI container_children(IApplicationDataContainer *iface, IMapView_HSTRING_ApplicationDataContainer **out)
{
    HKEY key = from_property_set(from_container(iface)->values)->key;
    struct children_view *view;
    DWORD count, max_name, length, index;
    WCHAR *name;
    HRESULT hr = S_OK;
    LONG error;

    TRACE("iface %p, out %p.\n", iface, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if ((error = RegQueryInfoKeyW(key, NULL, NULL, NULL, &count, &max_name, NULL, NULL, NULL, NULL, NULL, NULL)))
        return HRESULT_FROM_WIN32(error);
    if (!(view = children_view_alloc(count))) return E_OUTOFMEMORY;
    if (!(name = malloc((max_name + 1) * sizeof(*name))))
    {
        IMapView_HSTRING_ApplicationDataContainer_Release(&view->iface);
        return E_OUTOFMEMORY;
    }

    for (index = 0; index < count; ++index)
    {
        HSTRING child_name;

        length = max_name + 1;
        if ((error = RegEnumKeyExW(key, index, name, &length, NULL, NULL, NULL, NULL)))
        {
            if (error != ERROR_NO_MORE_ITEMS) hr = HRESULT_FROM_WIN32(error);
            break;
        }
        if (!decode_container_name(name, &length)) continue;
        if (FAILED(hr = WindowsCreateString(name, length, &child_name))) break;
        hr = container_create(iface, child_name, ApplicationDataCreateDisposition_Existing, &view->entries[view->size].child);
        WindowsDeleteString(child_name);
        if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) hr = S_OK;
        else if (FAILED(hr)) break;
        else ++view->size;
    }
    free(name);
    if (FAILED(hr)) IMapView_HSTRING_ApplicationDataContainer_Release(&view->iface);
    else *out = &view->iface;
    return hr;
}

static const IApplicationDataContainerVtbl container_vtbl;
static HRESULT WINAPI container_create(IApplicationDataContainer *iface, HSTRING name, ApplicationDataCreateDisposition disposition, IApplicationDataContainer **out)
{
    struct settings_map *parent = from_property_set(from_container(iface)->values), *set = NULL;
    struct container *child = NULL;
    WCHAR *encoded;
    HKEY key = NULL;
    LONG error;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (WindowsIsStringEmpty(name) || (disposition != ApplicationDataCreateDisposition_Always &&
        disposition != ApplicationDataCreateDisposition_Existing)) return E_INVALIDARG;
    if (!(encoded = key_name(name))) return E_OUTOFMEMORY;
    encoded[0] = 'c';
    if (disposition == ApplicationDataCreateDisposition_Always)
        error = RegCreateKeyExW(parent->key, encoded, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &key, NULL);
    else error = RegOpenKeyExW(parent->key, encoded, 0, KEY_READ | KEY_WRITE, &key);
    free(encoded);
    if (error) return HRESULT_FROM_WIN32(error);
    if (!(set = calloc(1, sizeof(*set))) || !(child = calloc(1, sizeof(*child)))) { hr = E_OUTOFMEMORY; goto done; }
    if (FAILED(hr = WindowsDuplicateString(name, &child->name))) goto done;
    set->property_set.lpVtbl = &set_vtbl; set->map.lpVtbl = &map_vtbl; set->observable.lpVtbl = &observable_vtbl;
    set->ref = 1; set->key = key; key = NULL;
    child->iface.lpVtbl = &container_vtbl; child->ref = 1; child->values = &set->property_set;
    *out = &child->iface; return S_OK;
done:
    if (key) RegCloseKey(key);
    free(set); free(child); return hr;
}
static HRESULT WINAPI container_delete(IApplicationDataContainer *iface, HSTRING name)
{
    struct settings_map *parent = from_property_set(from_container(iface)->values);
    WCHAR *encoded;
    LONG error;
    if (WindowsIsStringEmpty(name)) return E_INVALIDARG;
    if (!(encoded = key_name(name))) return E_OUTOFMEMORY;
    encoded[0] = 'c';
    error = RegDeleteTreeW(parent->key, encoded);
    if (!error) error = RegDeleteKeyW(parent->key, encoded);
    free(encoded);
    if (error == ERROR_FILE_NOT_FOUND) return S_OK;
    return HRESULT_FROM_WIN32(error);
}
static const IApplicationDataContainerVtbl container_vtbl = {container_query, container_addref, container_release,
    container_iids, container_class, container_trust, container_name, container_locality, container_values,
    container_children, container_create, container_delete};
HRESULT application_data_open_settings( REGSAM access, BOOL create, HKEY *key )
{
    static const WCHAR prefix[] = L"Software\\Wine\\Uwp\\PackageSettings\\";
    WCHAR *family, *path;
    UINT32 size = 0;
    LONG error;

    error = GetCurrentPackageFamilyName( &size, NULL );
    if (error != ERROR_INSUFFICIENT_BUFFER || !size)
        return error ? HRESULT_FROM_WIN32(error) : E_UNEXPECTED;
    if (!(family = malloc( size * sizeof(*family) ))) return E_OUTOFMEMORY;

    if (!(error = GetCurrentPackageFamilyName( &size, family )))
    {
        if ((path = malloc( (ARRAY_SIZE(prefix) + wcslen(family)) * sizeof(*path) )))
        {
            wcscpy( path, prefix );
            wcscat( path, family );
            if (create)
                error = RegCreateKeyExW( HKEY_CURRENT_USER, path, 0, NULL, 0, access, NULL, key, NULL );
            else
                error = RegOpenKeyExW( HKEY_CURRENT_USER, path, 0, access, key );
            free( path );
        }
        else error = ERROR_OUTOFMEMORY;
    }
    free( family );
    return HRESULT_FROM_WIN32(error);
}

HRESULT application_data_local_settings(IApplicationDataContainer **out)
{
    struct settings_map *set = NULL;
    struct container *container = NULL;
    HKEY package_key;
    LONG error;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = application_data_open_settings(KEY_CREATE_SUB_KEY, TRUE, &package_key))) return hr;
    if (!(set = calloc(1, sizeof(*set))) || !(container = calloc(1, sizeof(*container))))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    error = RegCreateKeyExW(package_key, L"Local", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &set->key, NULL);
    if (error) { hr = HRESULT_FROM_WIN32(error); goto done; }
    set->property_set.lpVtbl = &set_vtbl; set->map.lpVtbl = &map_vtbl; set->observable.lpVtbl = &observable_vtbl; set->ref = 1;
    if (FAILED(hr = WindowsCreateString(L"Local", 5, &container->name))) goto done;
    container->iface.lpVtbl = &container_vtbl; container->ref = 1; container->values = &set->property_set;
    *out = &container->iface;
    set = NULL; container = NULL; hr = S_OK;
done:
    if (set) { if (set->key) RegCloseKey(set->key); free(set); }
    free(container);
    RegCloseKey(package_key);
    return hr;
}
