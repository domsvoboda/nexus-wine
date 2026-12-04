/* XAML resource dictionary. */
#include "private.h"
#include "appmodel.h"
#include "weakreference.h"
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.ui.viewmanagement.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct resource_entry
{
    struct resource_entry *next;
    HSTRING key;
    IInspectable *value;
};
struct resource_inflight { struct resource_inflight *next; HSTRING key; };
struct deferred_resource { struct deferred_resource *next; HSTRING key; UINT32 offset, end; };
struct resource_dictionary
{
    IInspectable inner;
    IResourceDictionary dictionary;
    IMap_IInspectable_IInspectable map;
    LONG ref;
    IInspectable *outer;
    IInspectable *dependency_inner, *dependency;
    CRITICAL_SECTION lock;
    struct resource_entry *entries;
    struct resource_inflight *inflight;
    struct deferred_resource *deferred;
    BYTE *deferred_xbf;
    UINT32 deferred_size;
    IWeakReference *deferred_component;
    IInspectable *themes;
    IResourceDictionaryVector *merged;
    IInspectable *source;
    HSTRING theme_name;
    BYTE *xbf;
    UINT32 xbf_size;
    BYTE *generic_xbf;
    UINT32 generic_size;
    BOOL generic_checked;
    UINT32 xbf_scope;
    BOOL loaded;
    BOOL application;
    BOOL merged_loaded, merged_loading;
    DWORD merged_thread;
};
static HRESULT ensure_application_merged(struct resource_dictionary *dictionary);
static struct resource_dictionary *from_dictionary(IResourceDictionary *iface)
{ return CONTAINING_RECORD(iface, struct resource_dictionary, dictionary); }
static struct resource_dictionary *from_map(IMap_IInspectable_IInspectable *iface)
{ return CONTAINING_RECORD(iface, struct resource_dictionary, map); }
static HRESULT WINAPI dictionary_query(IResourceDictionary *iface, REFIID iid, void **out)
{
    struct resource_dictionary *dictionary = from_dictionary(iface);
    TRACE("dictionary %p iid %s\n", dictionary, debugstr_guid(iid));
    if (dictionary->outer) return IInspectable_QueryInterface(dictionary->outer, iid, out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IResourceDictionary)) *out = &dictionary->dictionary;
    else if (IsEqualGUID(iid, &IID_IMap_IInspectable_IInspectable)) *out = &dictionary->map;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = dictionary->dependency;
    else return E_NOINTERFACE;
    IResourceDictionary_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI dictionary_addref(IResourceDictionary *iface)
{ struct resource_dictionary *dictionary = from_dictionary(iface); return dictionary->outer ? IInspectable_AddRef(dictionary->outer) : InterlockedIncrement(&dictionary->ref); }
static ULONG release_inner_reference(struct resource_dictionary *dictionary)
{
    struct resource_entry *entry, *next;
    ULONG ref = InterlockedDecrement(&dictionary->ref);
    if (!ref)
    {
        struct deferred_resource *resource, *next_resource;
        for (entry = dictionary->entries; entry; entry = next)
        {
            next = entry->next;
            WindowsDeleteString(entry->key);
            if (entry->value) IInspectable_Release(entry->value);
            free(entry);
        }
        for (resource = dictionary->deferred; resource; resource = next_resource)
        { next_resource = resource->next; WindowsDeleteString(resource->key); free(resource); }
        free(dictionary->deferred_xbf);
        if (dictionary->deferred_component) IWeakReference_Release(dictionary->deferred_component);
        CoTaskMemFree(dictionary->xbf);
        CoTaskMemFree(dictionary->generic_xbf);
        if (dictionary->themes) IInspectable_Release(dictionary->themes);
        if (dictionary->merged) IResourceDictionaryVector_Release(dictionary->merged);
        if (dictionary->source) IInspectable_Release(dictionary->source);
        if (dictionary->dependency_inner) IInspectable_Release(dictionary->dependency_inner);
        WindowsDeleteString(dictionary->theme_name);
        DeleteCriticalSection(&dictionary->lock);
        free(dictionary);
    }
    return ref;
}
static ULONG WINAPI dictionary_release(IResourceDictionary *iface)
{
    struct resource_dictionary *dictionary = from_dictionary(iface);
    return dictionary->outer ? IInspectable_Release(dictionary->outer) : release_inner_reference(dictionary);
}
static HRESULT WINAPI dictionary_iids(IResourceDictionary *iface, ULONG *count, IID **iids);
static HRESULT WINAPI dictionary_name(IResourceDictionary *iface, HSTRING *name);
static HRESULT WINAPI dictionary_trust(IResourceDictionary *iface, TrustLevel *level);
static struct resource_dictionary *from_inner(IInspectable *iface)
{ return CONTAINING_RECORD(iface, struct resource_dictionary, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{
    struct resource_dictionary *dictionary = from_inner(iface);
    TRACE("dictionary inner %p outer %p iid %s\n", dictionary, dictionary->outer, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable))
    { *out = iface; IInspectable_AddRef(iface); }
    else if (IsEqualGUID(iid, &IID_IResourceDictionary))
    { *out = &dictionary->dictionary; IResourceDictionary_AddRef(&dictionary->dictionary); }
    else if (IsEqualGUID(iid, &IID_IMap_IInspectable_IInspectable))
    { *out = &dictionary->map; IMap_IInspectable_IInspectable_AddRef(&dictionary->map); }
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object))
    { *out = dictionary->dependency; IInspectable_AddRef(dictionary->dependency); }
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface)
{ return release_inner_reference(from_inner(iface)); }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return dictionary_iids(&from_inner(iface)->dictionary, count, iids); }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *name)
{ return dictionary_name(&from_inner(iface)->dictionary, name); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *level)
{ return dictionary_trust(&from_inner(iface)->dictionary, level); }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
static HRESULT WINAPI dictionary_iids(IResourceDictionary *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dictionary_name(IResourceDictionary *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.Xaml.ResourceDictionary"; if (!name) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, name); }
static HRESULT WINAPI dictionary_trust(IResourceDictionary *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI dictionary_get_source(IResourceDictionary *iface, IInspectable **out)
{
    struct resource_dictionary *dictionary = from_dictionary(iface);
    if (!out) return E_POINTER;
    EnterCriticalSection(&dictionary->lock);
    *out = dictionary->source;
    if (*out) IInspectable_AddRef(*out);
    LeaveCriticalSection(&dictionary->lock);
    return S_OK;
}
static BOOL is_current_package(const WCHAR *name)
{
    PACKAGE_ID *id;
    UINT32 size = 0;
    BOOL match = FALSE;
    if (GetCurrentPackageId(&size, NULL) != ERROR_INSUFFICIENT_BUFFER || !size || size > 65536) return FALSE;
    if (!(id = malloc(size))) return FALSE;
    if (!GetCurrentPackageId(&size, (BYTE *)id) && id->name) match = !_wcsicmp(name, id->name);
    free(id);
    return match;
}
static HRESULT WINAPI dictionary_set_source(IResourceDictionary *iface, IInspectable *source)
{
    HRESULT (WINAPI *read_package)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    HRESULT (WINAPI *read_framework)(const WCHAR *, const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    HRESULT (WINAPI *read_root)(const BYTE *, UINT32, UINT16 *, INT32 *);
    struct resource_dictionary *dictionary = from_dictionary(iface);
    struct resource_entry *entry, *next;
    IInspectable *old_source = NULL, *old_themes = NULL;
    IUriRuntimeClass *uri = NULL;
    HSTRING raw_string = NULL;
    const WCHAR *raw, *slash;
    WCHAR *authority = NULL, *resource = NULL;
    BYTE *data = NULL, *old_data = NULL;
    HSTRING old_theme_name = NULL;
    UINT32 length, size, type;
    UINT16 root_type;
    INT32 connection;
    HMODULE module = NULL;
    HRESULT hr;

    if (!source) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(source, &IID_IUriRuntimeClass, (void **)&uri))) return hr;
    if (FAILED(hr = IUriRuntimeClass_get_RawUri(uri, &raw_string))) goto done;
    raw = WindowsGetStringRawBuffer(raw_string, &length);
    TRACE("dictionary source %s\n", debugstr_hstring(raw_string));
    if (length < 12 || _wcsnicmp(raw, L"ms-appx://", 10) || !(slash = wcschr(raw + 10, '/')) || !slash[1] ||
        wcschr(slash, '?') || wcschr(slash, '#') || wcschr(slash, '%') || wcschr(slash, '\\') || wcsstr(slash, L".."))
    { hr = E_NOTIMPL; goto done; }
    if (!(authority = malloc(((SIZE_T)(slash - raw - 10) + 1) * sizeof(*authority))) ||
        !(resource = malloc((wcslen(slash) + 6) * sizeof(*resource)))) { hr = E_OUTOFMEMORY; goto done; }
    memcpy(authority, raw + 10, (slash - raw - 10) * sizeof(*authority)); authority[slash - raw - 10] = 0;
    wcscpy(resource, L"Files"); wcscat(resource, slash);
    length = wcslen(resource);
    if (length < 5 || _wcsicmp(resource + length - 5, L".xaml")) { hr = E_NOTIMPL; goto done; }
    wcscpy(resource + length - 5, L".xbf");
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(read_package = (void *)GetProcAddress(module, "__wine_get_package_resource")) ||
        !(read_framework = (void *)GetProcAddress(module, "__wine_get_framework_resource")) ||
        !(read_root = (void *)GetProcAddress(module, "__wine_xbf_root_connection"))) { hr = E_NOTIMPL; goto done; }
    if (*authority && !is_current_package(authority)) hr = read_framework(authority, resource, &data, &size, &type);
    else hr = read_package(resource, &data, &size, &type);
    if (FAILED(hr)) goto done;
    if (type != 2 || FAILED(hr = read_root(data, size, &root_type, &connection)) || root_type != 0x8173 || connection != -1)
    { hr = E_NOTIMPL; goto done; }
    EnterCriticalSection(&dictionary->lock);
    if (dictionary->inflight || dictionary->merged_loading) { LeaveCriticalSection(&dictionary->lock); hr = E_ILLEGAL_METHOD_CALL; goto done; }
    entry = dictionary->entries;
    dictionary->entries = NULL;
    old_themes = dictionary->themes; dictionary->themes = NULL;
    IInspectable_AddRef(source);
    old_source = dictionary->source;
    dictionary->source = source;
    old_theme_name = dictionary->theme_name; dictionary->theme_name = NULL;
    CoTaskMemFree(dictionary->generic_xbf); dictionary->generic_xbf = NULL; dictionary->generic_size = 0; dictionary->generic_checked = FALSE;
    old_data = dictionary->xbf; dictionary->xbf = data; data = NULL;
    dictionary->xbf_scope = 0;
    dictionary->xbf_size = size; dictionary->loaded = TRUE;
    LeaveCriticalSection(&dictionary->lock);
    for (; entry; entry = next)
    { next = entry->next; WindowsDeleteString(entry->key); if (entry->value) IInspectable_Release(entry->value); free(entry); }
    if (old_themes) IInspectable_Release(old_themes);
    if (old_source) IInspectable_Release(old_source);
    WindowsDeleteString(old_theme_name);
    CoTaskMemFree(old_data);
    hr = S_OK;
done:
    if (module) FreeLibrary(module);
    CoTaskMemFree(data);
    free(authority); free(resource);
    WindowsDeleteString(raw_string);
    IUriRuntimeClass_Release(uri);
    return hr;
}
static HRESULT WINAPI dictionary_merged(IResourceDictionary *iface, IInspectable **out)
{
    struct resource_dictionary *dictionary = from_dictionary(iface);
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = ensure_application_merged(dictionary))) return hr;
    *out = (IInspectable *)dictionary->merged;
    IResourceDictionaryVector_AddRef(dictionary->merged);
    return S_OK;
}
static HRESULT load_application_xbf(struct resource_dictionary *dictionary)
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    HMODULE module;
    UINT32 type;
    HRESULT hr;
    if (dictionary->loaded || !dictionary->application) return S_OK;
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll"))) return E_NOTIMPL;
    read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource");
    hr = read_resource ? read_resource(L"Files/App.xbf", &dictionary->xbf, &dictionary->xbf_size, &type) : E_NOTIMPL;
    FreeLibrary(module);
    if (FAILED(hr)) return hr;
    if (type != 2) { CoTaskMemFree(dictionary->xbf); dictionary->xbf = NULL; return E_FAIL; }
    dictionary->loaded = TRUE;
    return S_OK;
}

static HRESULT ensure_application_merged(struct resource_dictionary *dictionary)
{
    HRESULT (WINAPI *get_entry)(const BYTE *, UINT32, UINT32, UINT16 *, UINT32 *);
    IResourceDictionaryVector *pending = NULL;
    IInspectable *item = NULL;
    HSTRING type_name = NULL;
    HMODULE module = NULL;
    BYTE *data = NULL;
    IInspectable **combined = NULL;
    UINT32 size = 0, ordinal, scope, count = 0, existing = 0, actual = 0, total = 0, i;
    UINT16 type;
    HRESULT hr = S_OK;
    if (!dictionary->application) return S_OK;
    EnterCriticalSection(&dictionary->lock);
    if (dictionary->merged_loaded) { LeaveCriticalSection(&dictionary->lock); return S_OK; }
    if (dictionary->merged_loading)
    {
        hr = dictionary->merged_thread == GetCurrentThreadId() ? S_OK : E_ILLEGAL_METHOD_CALL;
        LeaveCriticalSection(&dictionary->lock);
        return hr;
    }
    hr = load_application_xbf(dictionary);
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) hr = S_OK;
    if (SUCCEEDED(hr) && dictionary->xbf)
    {
        size = dictionary->xbf_size;
        if (!(data = malloc(size))) hr = E_OUTOFMEMORY;
        else memcpy(data, dictionary->xbf, size);
    }
    if (SUCCEEDED(hr)) { dictionary->merged_loading = TRUE; dictionary->merged_thread = GetCurrentThreadId(); }
    LeaveCriticalSection(&dictionary->lock);
    if (FAILED(hr)) return hr;
    if (!data) goto finish;
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(get_entry = (void *)GetProcAddress(module, "__wine_xbf_get_merged_entry"))) { hr = E_NOTIMPL; goto finish; }
    if (FAILED(hr = xaml_resource_vector_create(&pending))) goto finish;
    for (ordinal = 0; ordinal < 256; ++ordinal)
    {
        hr = get_entry(data, size, ordinal, &type, &scope);
        if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS)) { hr = S_OK; break; }
        if (FAILED(hr)) break;
        if (scope)
        {
            if (type != 0x8173) { hr = E_NOTIMPL; break; }
            hr = xaml_create_scoped_resource_dictionary(data, size, scope, &item);
        }
        else
        {
            hr = xaml_xbf_type_name(data, size, type, &type_name);
            if (SUCCEEDED(hr)) hr = RoActivateInstance(type_name, &item);
            WindowsDeleteString(type_name); type_name = NULL;
        }
        if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_Append(pending, item);
        if (item) { IInspectable_Release(item); item = NULL; }
        if (FAILED(hr)) break;
    }
    if (ordinal == 256 && SUCCEEDED(hr)) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_get_Size(pending, &count);
    if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_get_Size(dictionary->merged, &existing);
    if (SUCCEEDED(hr) && count > ~(UINT32)0 - existing) hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr))
    {
        total = existing + count;
        if (total && !(combined = calloc(total, sizeof(*combined)))) hr = E_OUTOFMEMORY;
    }
    if (SUCCEEDED(hr))
    {
        hr = IResourceDictionaryVector_GetMany(dictionary->merged, 0, existing, combined, &actual);
        if (SUCCEEDED(hr) && actual != existing) hr = E_CHANGED_STATE;
    }
    for (ordinal = 0; SUCCEEDED(hr) && ordinal < count; ++ordinal)
        hr = IResourceDictionaryVector_GetAt(pending, ordinal, &combined[existing + ordinal]);
    if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_ReplaceAll(dictionary->merged, total, combined);
    if (combined)
    {
        for (i = 0; i < total; ++i) if (combined[i]) IInspectable_Release(combined[i]);
        free(combined);
    }
finish:
    if (pending) IResourceDictionaryVector_Release(pending);
    if (module) FreeLibrary(module);
    free(data);
    EnterCriticalSection(&dictionary->lock);
    dictionary->merged_loading = FALSE; dictionary->merged_thread = 0;
    if (SUCCEEDED(hr)) dictionary->merged_loaded = TRUE;
    LeaveCriticalSection(&dictionary->lock);
    return hr;
}

static HRESULT create_theme_map(struct resource_dictionary *dictionary, IInspectable **out)
{
    HRESULT (WINAPI *get_theme_name)(const BYTE *, UINT32, UINT32, WCHAR **);
    HRESULT (WINAPI *get_scoped_theme_name)(const BYTE *, UINT32, UINT32, UINT32, WCHAR **);
    IInspectable *created = NULL, *child = NULL, *key = NULL;
    IMap_IInspectable_IInspectable *map = NULL;
    IPropertyValueStatics *statics = NULL;
    struct resource_dictionary *child_dictionary;
    HSTRING classid = NULL, text = NULL;
    WCHAR *name = NULL;
    HMODULE module = NULL;
    UINT32 i;
    boolean replaced;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = xaml_create_resource_dictionary(FALSE, &created))) return hr;
    hr = IInspectable_QueryInterface(created, &IID_IMap_IInspectable_IInspectable, (void **)&map);
    IInspectable_Release(created);
    if (FAILED(hr)) return hr;
    if (!dictionary->xbf) goto success;
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(get_theme_name = (void *)GetProcAddress(module, "__wine_xbf_get_theme_name")) ||
        !(get_scoped_theme_name = (void *)GetProcAddress(module, "__wine_xbf_get_scoped_theme_name"))) { hr = E_NOTIMPL; goto done; }
    if (FAILED(hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
            ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid))) goto done;
    if (FAILED(hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics))) goto done;
    for (i = 0; i < 256; ++i)
    {
        hr = dictionary->xbf_scope ? get_scoped_theme_name(dictionary->xbf, dictionary->xbf_size, dictionary->xbf_scope, i, &name) :
                                    get_theme_name(dictionary->xbf, dictionary->xbf_size, i, &name);
        if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS)) { hr = S_OK; break; }
        if (FAILED(hr)) break;
        hr = WindowsCreateString(name, wcslen(name), &text);
        CoTaskMemFree(name); name = NULL;
        if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, text, &key);
        if (SUCCEEDED(hr)) hr = xaml_create_resource_dictionary(FALSE, &child);
        if (SUCCEEDED(hr))
        {
            child_dictionary = from_dictionary((IResourceDictionary *)child);
            if (!(child_dictionary->xbf = CoTaskMemAlloc(dictionary->xbf_size))) hr = E_OUTOFMEMORY;
            else
            {
                memcpy(child_dictionary->xbf, dictionary->xbf, dictionary->xbf_size);
                child_dictionary->xbf_size = dictionary->xbf_size;
                child_dictionary->xbf_scope = dictionary->xbf_scope;
                child_dictionary->loaded = TRUE;
                hr = WindowsDuplicateString(text, &child_dictionary->theme_name);
            }
        }
        if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Insert(map, key, child, &replaced);
        if (child) { IInspectable_Release(child); child = NULL; }
        if (key) { IInspectable_Release(key); key = NULL; }
        WindowsDeleteString(text); text = NULL;
        if (FAILED(hr)) break;
    }
    if (i == 256 && SUCCEEDED(hr)) hr = E_NOTIMPL;
    if (FAILED(hr)) goto done;
success:
    *out = (IInspectable *)map; map = NULL;
done:
    if (child) IInspectable_Release(child);
    if (key) IInspectable_Release(key);
    if (statics) IPropertyValueStatics_Release(statics);
    if (map) IMap_IInspectable_IInspectable_Release(map);
    WindowsDeleteString(text); WindowsDeleteString(classid); CoTaskMemFree(name);
    if (module) FreeLibrary(module);
    return hr;
}
static HRESULT WINAPI dictionary_themes(IResourceDictionary *iface, IInspectable **out)
{
    struct resource_dictionary *dictionary = from_dictionary(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    EnterCriticalSection(&dictionary->lock);
    if (dictionary->theme_name) { LeaveCriticalSection(&dictionary->lock); return E_NOTIMPL; }
    if (!dictionary->loaded && dictionary->application)
    {
        hr = load_application_xbf(dictionary);
        if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) hr = S_OK;
    }
    if (!dictionary->themes)
    {
        if (SUCCEEDED(hr)) hr = create_theme_map(dictionary, &dictionary->themes);
    }
    if (SUCCEEDED(hr)) { *out = dictionary->themes; IInspectable_AddRef(*out); }
    LeaveCriticalSection(&dictionary->lock);
    return hr;
}
static const IResourceDictionaryVtbl dictionary_vtbl = {dictionary_query, dictionary_addref, dictionary_release,
    dictionary_iids, dictionary_name, dictionary_trust, dictionary_get_source, dictionary_set_source,
    dictionary_merged, dictionary_themes};
static HRESULT WINAPI map_query(IMap_IInspectable_IInspectable *iface, REFIID iid, void **out)
{ return dictionary_query(&from_map(iface)->dictionary, iid, out); }
static ULONG WINAPI map_addref(IMap_IInspectable_IInspectable *iface) { return dictionary_addref(&from_map(iface)->dictionary); }
static ULONG WINAPI map_release(IMap_IInspectable_IInspectable *iface) { return dictionary_release(&from_map(iface)->dictionary); }
static HRESULT WINAPI map_iids(IMap_IInspectable_IInspectable *iface, ULONG *count, IID **iids)
{ return dictionary_iids(&from_map(iface)->dictionary, count, iids); }
static HRESULT WINAPI map_name(IMap_IInspectable_IInspectable *iface, HSTRING *name)
{ return dictionary_name(&from_map(iface)->dictionary, name); }
static HRESULT WINAPI map_trust(IMap_IInspectable_IInspectable *iface, TrustLevel *level)
{ return dictionary_trust(&from_map(iface)->dictionary, level); }
static HRESULT string_key(IInspectable *key, HSTRING *out)
{
    IPropertyValue *value;
    HRESULT hr;
    if (!key || !out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(key, &IID_IPropertyValue, (void **)&value))) return hr;
    hr = IPropertyValue_GetString(value, out);
    IPropertyValue_Release(value);
    return hr;
}
static HRESULT box_double(double value, IInspectable **out)
{
    IPropertyValueStatics *statics;
    HSTRING classid;
    HRESULT hr;
    if (FAILED(hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                                         ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid))) return hr;
    hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
    WindowsDeleteString(classid);
    if (FAILED(hr)) return hr;
    hr = IPropertyValueStatics_CreateDouble(statics, value, out);
    IPropertyValueStatics_Release(statics);
    return hr;
}
/* Select the initial system theme. Live theme changes require resource bindings. */
static const WCHAR *initial_theme(void)
{
    static const GUID settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
    IInspectable *settings = NULL;
    IUISettings3 *settings3 = NULL;
    HSTRING name = NULL;
    Color color;
    BOOL light = FALSE;
    HRESULT hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
            ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings3_iid, (void **)&settings3);
    if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, UIColorType_Background, &color);
    if (SUCCEEDED(hr)) light = color.R * 299 + color.G * 587 + color.B * 114 >= 128000;
    if (settings3) IUISettings3_Release(settings3);
    if (settings) IInspectable_Release(settings);
    WindowsDeleteString(name);
    return light ? L"Light" : L"Default";
}
HRESULT xaml_resource_dictionary_defer(IInspectable *object, IInspectable *component, const BYTE *data,
        UINT32 size, HSTRING key, UINT32 offset, UINT32 end)
{
    IResourceDictionary *iface = NULL;
    IWeakReferenceSource *source = NULL;
    struct resource_dictionary *dictionary;
    struct deferred_resource *resource;
    BYTE *copy = NULL;
    IWeakReference *weak = NULL;
    HRESULT hr;
    if (!object || !component || !data || !size || !key || offset >= end || end > size) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IResourceDictionary, (void **)&iface))) return hr;
    if (iface->lpVtbl != &dictionary_vtbl) { IResourceDictionary_Release(iface); return E_NOTIMPL; }
    dictionary = from_dictionary(iface);
    if (!(resource = calloc(1, sizeof(*resource)))) { IResourceDictionary_Release(iface); return E_OUTOFMEMORY; }
    if (FAILED(hr = WindowsDuplicateString(key, &resource->key))) goto done;
    if (FAILED(hr = IInspectable_QueryInterface(component, &IID_IWeakReferenceSource, (void **)&source))) goto done;
    hr = IWeakReferenceSource_GetWeakReference(source, &weak);
    IWeakReferenceSource_Release(source);
    if (FAILED(hr)) goto done;
    if (!(copy = malloc(size))) { hr = E_OUTOFMEMORY; goto done; }
    memcpy(copy, data, size);
    EnterCriticalSection(&dictionary->lock);
    if (dictionary->deferred_xbf && (dictionary->deferred_size != size || memcmp(dictionary->deferred_xbf, data, size))) hr = E_INVALIDARG;
    else
    {
        if (!dictionary->deferred_xbf) { dictionary->deferred_xbf = copy; copy = NULL; dictionary->deferred_size = size; dictionary->deferred_component = weak; weak = NULL; }
        resource->offset = offset; resource->end = end; resource->next = dictionary->deferred; dictionary->deferred = resource; resource = NULL;
        hr = S_OK;
    }
    LeaveCriticalSection(&dictionary->lock);
done:
    if (weak) IWeakReference_Release(weak);
    free(copy);
    if (resource) { WindowsDeleteString(resource->key); free(resource); }
    IResourceDictionary_Release(iface);
    return hr;
}

/* Framework theme dictionaries have a companion generic dictionary containing
 * the implicit control styles. Keep it in the same lookup scope as the theme. */
static HRESULT lookup_framework_generic(struct resource_dictionary *dictionary, HSTRING key, HMODULE module, IInspectable **out)
{
    static const WCHAR suffix[] = L"_themeresources.xaml";
    HRESULT (WINAPI *read_framework)(const WCHAR *, const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    HRESULT (WINAPI *find_resource)(const BYTE *, UINT32, const WCHAR *, UINT32 *, UINT32 *);
    IUriRuntimeClass *uri = NULL;
    IInspectable *application = NULL;
    HSTRING raw_string = NULL;
    const WCHAR *raw, *slash;
    WCHAR *authority = NULL, *path = NULL;
    UINT32 length, type, offset, end;
    HRESULT hr = E_BOUNDS;
    if (!dictionary->source || dictionary->theme_name || dictionary->xbf_scope) return E_BOUNDS;
    if (!dictionary->generic_checked)
    {
        if (!wcschr(WindowsGetStringRawBuffer(key, NULL), '.')) return E_BOUNDS;
        dictionary->generic_checked = TRUE;
        if (FAILED(IInspectable_QueryInterface(dictionary->source, &IID_IUriRuntimeClass, (void **)&uri)) ||
            FAILED(IUriRuntimeClass_get_RawUri(uri, &raw_string))) goto done;
        raw = WindowsGetStringRawBuffer(raw_string, &length);
        if (length < 10 + ARRAY_SIZE(suffix) || _wcsnicmp(raw, L"ms-appx://", 10) ||
            !(slash = wcschr(raw + 10, '/')) || slash == raw + 10 ||
            _wcsicmp(raw + length - (ARRAY_SIZE(suffix) - 1), suffix)) goto done;
        if (!(authority = malloc(((SIZE_T)(slash - raw - 10) + 1) * sizeof(WCHAR))) ||
            !(path = malloc(((SIZE_T)length + 16) * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
        memcpy(authority, raw + 10, (slash - raw - 10) * sizeof(WCHAR)); authority[slash - raw - 10] = 0;
        if (is_current_package(authority)) goto done;
        wcscpy(path, L"Files"); wcscat(path, slash);
        path[wcslen(path) - (ARRAY_SIZE(suffix) - 1)] = 0;
        wcscat(path, L"_generic.xbf");
        read_framework = (void *)GetProcAddress(module, "__wine_get_framework_resource");
        if (!read_framework || FAILED(read_framework(authority, path, &dictionary->generic_xbf, &dictionary->generic_size, &type)) || type != 2)
        { CoTaskMemFree(dictionary->generic_xbf); dictionary->generic_xbf = NULL; goto done; }
    }
    if (!dictionary->generic_xbf || !(find_resource = (void *)GetProcAddress(module, "__wine_xbf_find_resource"))) goto done;
    hr = find_resource(dictionary->generic_xbf, dictionary->generic_size, WindowsGetStringRawBuffer(key, NULL), &offset, &end);
    if (SUCCEEDED(hr)) hr = xaml_lifecycle_get_application(&application);
    if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
    if (SUCCEEDED(hr)) hr = xaml_load_xbf_resource(application, (IInspectable *)&dictionary->dictionary,
            dictionary->generic_xbf, dictionary->generic_size, offset, end, out);
    TRACE("framework generic resource %s result %#lx\n", debugstr_hstring(key), hr);
done:
    if (application) IInspectable_Release(application);
    if (uri) IUriRuntimeClass_Release(uri);
    WindowsDeleteString(raw_string);
    free(authority); free(path);
    return hr;
}

static HRESULT lookup_xbf(struct resource_dictionary *dictionary, HSTRING key, IInspectable **out)
{
    HRESULT (WINAPI *read_double)(const BYTE *, UINT32, const WCHAR *, double *);
    HRESULT (WINAPI *find_resource)(const BYTE *, UINT32, const WCHAR *, UINT32 *, UINT32 *);
    HRESULT (WINAPI *find_application)(const BYTE *, UINT32, const WCHAR *, UINT32 *, UINT32 *);
    HRESULT (WINAPI *find_theme)(const BYTE *, UINT32, const WCHAR *, const WCHAR *, UINT32 *, UINT32 *);
    HRESULT (WINAPI *find_scoped)(const BYTE *, UINT32, UINT32, const WCHAR *, const WCHAR *, UINT32 *, UINT32 *);
    IInspectable *application = NULL;
    UINT32 offset, end;
    HMODULE module;
    double value;
    HRESULT hr = E_BOUNDS;
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll"))) return hr;
    read_double = (void *)GetProcAddress(module, "__wine_xbf_lookup_double");
    find_resource = (void *)GetProcAddress(module, "__wine_xbf_find_resource");
    find_application = (void *)GetProcAddress(module, "__wine_xbf_find_application_resource");
    find_theme = (void *)GetProcAddress(module, "__wine_xbf_find_theme_resource");
    find_scoped = (void *)GetProcAddress(module, "__wine_xbf_find_scoped_resource");
    if (!read_double || !find_resource || !find_application || !find_theme || !find_scoped) goto done;
    if (FAILED(hr = load_application_xbf(dictionary))) goto done;
    if (!dictionary->xbf) { hr = E_BOUNDS; goto done; }
    hr = dictionary->theme_name || dictionary->xbf_scope ? E_NOTIMPL :
         read_double(dictionary->xbf, dictionary->xbf_size, WindowsGetStringRawBuffer(key, NULL), &value);
    if (SUCCEEDED(hr)) hr = box_double(value, out);
    else if (hr == E_NOTIMPL)
    {
        if (dictionary->xbf_scope)
            hr = find_scoped(dictionary->xbf, dictionary->xbf_size, dictionary->xbf_scope,
                    dictionary->theme_name ? WindowsGetStringRawBuffer(dictionary->theme_name, NULL) : NULL,
                    WindowsGetStringRawBuffer(key, NULL), &offset, &end);
        else if (dictionary->theme_name)
            hr = find_theme(dictionary->xbf, dictionary->xbf_size, WindowsGetStringRawBuffer(dictionary->theme_name, NULL),
                    WindowsGetStringRawBuffer(key, NULL), &offset, &end);
        else hr = (dictionary->application ? find_application : find_resource)(dictionary->xbf, dictionary->xbf_size,
                     WindowsGetStringRawBuffer(key, NULL), &offset, &end);
        /* A key found only in a theme dictionary must be resolved in the
         * current theme, with Default as the documented fallback. */
        if ((hr == E_NOTIMPL || hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) && !dictionary->theme_name)
        {
            HRESULT original_hr = hr;
            const WCHAR *theme = initial_theme();
            if (dictionary->xbf_scope)
                hr = find_scoped(dictionary->xbf, dictionary->xbf_size, dictionary->xbf_scope, theme,
                        WindowsGetStringRawBuffer(key, NULL), &offset, &end);
            else
                hr = find_theme(dictionary->xbf, dictionary->xbf_size, theme,
                        WindowsGetStringRawBuffer(key, NULL), &offset, &end);
            if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND) && wcscmp(theme, L"Default"))
                hr = dictionary->xbf_scope ? find_scoped(dictionary->xbf, dictionary->xbf_size, dictionary->xbf_scope,
                        L"Default", WindowsGetStringRawBuffer(key, NULL), &offset, &end) :
                    find_theme(dictionary->xbf, dictionary->xbf_size, L"Default",
                        WindowsGetStringRawBuffer(key, NULL), &offset, &end);
            /* The original result can also mean an unsupported XBF construct,
             * so do not turn a failed theme probe into a false missing key. */
            if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) hr = original_hr;
        }
        if (SUCCEEDED(hr)) TRACE("XBF resource %s offset %#x end %#x opcode %#x bytes %#x %#x %#x %#x %#x %#x\n", debugstr_hstring(key), offset, end, dictionary->xbf[offset],
                end - offset > 1 ? dictionary->xbf[offset + 1] : 0, end - offset > 2 ? dictionary->xbf[offset + 2] : 0,
                end - offset > 3 ? dictionary->xbf[offset + 3] : 0, end - offset > 4 ? dictionary->xbf[offset + 4] : 0,
                end - offset > 5 ? dictionary->xbf[offset + 5] : 0, end - offset > 6 ? dictionary->xbf[offset + 6] : 0);
        else TRACE("XBF resource %s lookup failed %#lx\n", debugstr_hstring(key), hr);
        if (SUCCEEDED(hr)) hr = xaml_lifecycle_get_application(&application);
        if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
        if (SUCCEEDED(hr)) hr = xaml_load_xbf_resource(application, (IInspectable *)&dictionary->dictionary,
                dictionary->xbf, dictionary->xbf_size, offset, end, out);
        if (application) IInspectable_Release(application);
    }
    if ((hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND) || hr == E_BOUNDS || hr == E_NOTIMPL) && !*out)
    {
        HRESULT generic_hr = lookup_framework_generic(dictionary, key, module, out);
        if (SUCCEEDED(generic_hr)) hr = generic_hr;
    }
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) hr = E_BOUNDS;
done:
    FreeLibrary(module);
    return hr;
}
struct merge_lookup_frame { struct resource_dictionary *dictionary; struct merge_lookup_frame *previous; };
static INIT_ONCE merge_tls_once = INIT_ONCE_STATIC_INIT;
static DWORD merge_tls = TLS_OUT_OF_INDEXES;
static BOOL CALLBACK initialize_merge_tls(INIT_ONCE *once, void *parameter, void **context)
{ merge_tls = TlsAlloc(); return merge_tls != TLS_OUT_OF_INDEXES; }
static HRESULT lookup_merged(struct resource_dictionary *dictionary, IInspectable *key, IInspectable **out)
{
    struct merge_lookup_frame frame, *previous;
    IResourceDictionaryVector *vector = dictionary->merged;
    IMap_IInspectable_IInspectable *map;
    IInspectable **items = NULL;
    UINT32 count = 0, actual = 0, i;
    HRESULT hr;
    if (!InitOnceExecuteOnce(&merge_tls_once, initialize_merge_tls, NULL, NULL)) return E_OUTOFMEMORY;
    previous = TlsGetValue(merge_tls);
    for (frame.previous = previous; frame.previous; frame.previous = frame.previous->previous)
        if (frame.previous->dictionary == dictionary) return E_BOUNDS;
    frame.dictionary = dictionary; frame.previous = previous;
    if (!TlsSetValue(merge_tls, &frame)) return E_OUTOFMEMORY;
    hr = IResourceDictionaryVector_get_Size(vector, &count);
    if (SUCCEEDED(hr) && count && !(items = calloc(count, sizeof(*items)))) hr = E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) hr = IResourceDictionaryVector_GetMany(vector, 0, count, items, &actual);
    if (SUCCEEDED(hr))
    {
        hr = E_BOUNDS;
        for (i = actual; i; --i)
        {
            HRESULT item_hr = IInspectable_QueryInterface(items[i - 1], &IID_IMap_IInspectable_IInspectable, (void **)&map);
            if (SUCCEEDED(item_hr))
            {
                item_hr = IMap_IInspectable_IInspectable_Lookup(map, key, out);
                IMap_IInspectable_IInspectable_Release(map);
            }
            if (item_hr != E_BOUNDS) { hr = item_hr; break; }
        }
    }
    for (i = 0; i < actual; ++i) IInspectable_Release(items[i]);
    free(items);
    TlsSetValue(merge_tls, previous);
    return hr;
}

static HRESULT lookup_local_theme(struct resource_dictionary *dictionary, IInspectable *key, IInspectable **out)
{
    IMap_IInspectable_IInspectable *themes = NULL, *selected = NULL;
    IPropertyValueStatics *statics = NULL;
    IInspectable *theme_key = NULL, *theme = NULL, *theme_map;
    HSTRING classid = NULL, name = NULL;
    const WCHAR *theme_name;
    HRESULT hr;
    EnterCriticalSection(&dictionary->lock);
    theme_map = dictionary->themes;
    if (theme_map) IInspectable_AddRef(theme_map);
    LeaveCriticalSection(&dictionary->lock);
    if (!theme_map) return E_BOUNDS;
    theme_name = initial_theme();
    hr = IInspectable_QueryInterface(theme_map, &IID_IMap_IInspectable_IInspectable, (void **)&themes);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
            ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(theme_name, wcslen(theme_name), &name);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, name, &theme_key);
    if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Lookup(themes, theme_key, &theme);
    if (hr == E_BOUNDS && wcscmp(theme_name, L"Default"))
    {
        IInspectable_Release(theme_key); theme_key = NULL; WindowsDeleteString(name); name = NULL;
        hr = WindowsCreateString(L"Default", 7, &name);
        if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, name, &theme_key);
        if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Lookup(themes, theme_key, &theme);
    }
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(theme, &IID_IMap_IInspectable_IInspectable, (void **)&selected);
    if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Lookup(selected, key, out);
    if (selected) IMap_IInspectable_IInspectable_Release(selected); if (theme) IInspectable_Release(theme);
    if (theme_key) IInspectable_Release(theme_key); if (statics) IPropertyValueStatics_Release(statics);
    if (themes) IMap_IInspectable_IInspectable_Release(themes); IInspectable_Release(theme_map);
    WindowsDeleteString(name); WindowsDeleteString(classid); return hr;
}
/* System XAML brushes are available even when an application has no matching
 * resource. Resolve this text brush from the host's current window colors. */
static HRESULT lookup_system_resource(HSTRING key, IInspectable **out)
{
    __x_ABI_CWine_CXaml_CXamlColor color;
    COLORREF system_color;
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"HyperlinkButtonBorderThemeThickness"))
    {
        __x_ABI_CWine_CXaml_CXamlThickness thickness = {0, 0, 0, 0};
        return xaml_box_thickness(thickness, out);
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"BodyTextBlockStyle") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"BaseTextBlockStyle") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"TitleTextBlockStyle"))
    {
        IInspectable *object = NULL, *size = NULL, *family = NULL, *weight = NULL, *wrapping = NULL;
        IPropertyValueStatics *statics = NULL;
        IStyle *style = NULL;
        HSTRING owner = NULL, property = NULL, literal = NULL, classid = NULL;
        TypeName target = {0};
        HRESULT hr = IActivationFactory_ActivateInstance(xaml_style_factory, &object);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &IID_IStyle, (void **)&style);
        if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.TextBlock", ARRAY_SIZE(L"Windows.UI.Xaml.Controls.TextBlock") - 1, &target.Name);
        target.Kind = TypeKind_Metadata;
        if (SUCCEEDED(hr)) hr = IStyle_put_TargetType(style, target);
        if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.TextBlock", ARRAY_SIZE(L"Windows.UI.Xaml.Controls.TextBlock") - 1, &owner);
        if (SUCCEEDED(hr)) hr = WindowsCreateString(L"FontSize", 8, &property);
        if (SUCCEEDED(hr)) hr = box_double(!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"TitleTextBlockStyle") ? 24 : 14, &size);
        if (SUCCEEDED(hr)) hr = xaml_style_add_setter(style, owner, property, size, FALSE, FALSE);
        if (SUCCEEDED(hr) && wcscmp(WindowsGetStringRawBuffer(key, NULL), L"BodyTextBlockStyle"))
        {
            WindowsDeleteString(property); property = NULL;
            hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue, ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid);
            if (SUCCEEDED(hr)) hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(L"XamlAutoFontFamily", 18, &literal);
            if (SUCCEEDED(hr)) hr = xaml_create_xaml_font_family(literal, &family);
            WindowsDeleteString(literal); literal = NULL;
            if (SUCCEEDED(hr)) hr = WindowsCreateString(L"FontFamily", 10, &property);
            if (SUCCEEDED(hr)) hr = xaml_style_add_setter(style, owner, property, family, FALSE, FALSE);
            WindowsDeleteString(property); property = NULL;
            if (SUCCEEDED(hr)) hr = WindowsCreateString(!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"TitleTextBlockStyle") ? L"SemiLight" : L"SemiBold",
                    !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"TitleTextBlockStyle") ? 9 : 8, &literal);
            if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, literal, &weight);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(L"FontWeight", 10, &property);
            if (SUCCEEDED(hr)) hr = xaml_style_add_setter(style, owner, property, weight, FALSE, FALSE);
            WindowsDeleteString(property); property = NULL;
            if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(statics, 2, &wrapping);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(L"TextWrapping", 12, &property);
            if (SUCCEEDED(hr)) hr = xaml_style_add_setter(style, owner, property, wrapping, FALSE, FALSE);
        }
        if (SUCCEEDED(hr)) { *out = object; object = NULL; }
        if (statics) IPropertyValueStatics_Release(statics); if (family) IInspectable_Release(family); if (weight) IInspectable_Release(weight); if (wrapping) IInspectable_Release(wrapping);
        if (size) IInspectable_Release(size); if (style) IStyle_Release(style); if (object) IInspectable_Release(object);
        WindowsDeleteString(target.Name); WindowsDeleteString(owner); WindowsDeleteString(property); WindowsDeleteString(literal); WindowsDeleteString(classid);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SymbolThemeFontFamily") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"ContentControlThemeFontFamily"))
    {
        const WCHAR *family = !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SymbolThemeFontFamily") ?
                L"Segoe MDL2 Assets" : L"Segoe UI";
        HSTRING name = NULL;
        HRESULT hr = WindowsCreateString(family, wcslen(family), &name);
        if (SUCCEEDED(hr)) hr = xaml_create_font_family(name, out);
        WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundBaseMediumBrush"))
    {
        static const GUID settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
        IInspectable *settings = NULL; IUISettings3 *settings3 = NULL; HSTRING name = NULL; Color foreground; HRESULT hr;
        hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
                ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings3_iid, (void **)&settings3);
        if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, UIColorType_Foreground, &foreground);
        if (SUCCEEDED(hr)) { color.a = 0x99; color.r = foreground.R; color.g = foreground.G; color.b = foreground.B; hr = xaml_create_solid_color_brush(color, out); }
        if (settings3) IUISettings3_Release(settings3); if (settings) IInspectable_Release(settings); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlBackgroundAltMediumHighBrush"))
    {
        static const GUID settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
        IInspectable *settings = NULL; IUISettings3 *settings3 = NULL; HSTRING name = NULL; Color background; HRESULT hr;
        hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
                ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings3_iid, (void **)&settings3);
        if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, UIColorType_Background, &background);
        if (SUCCEEDED(hr)) { color.a = 0xcc; color.r = background.R; color.g = background.G; color.b = background.B; hr = xaml_create_solid_color_brush(color, out); }
        if (settings3) IUISettings3_Release(settings3); if (settings) IInspectable_Release(settings); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundListLowBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightListLowBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightListMediumBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlBackgroundListLowBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlBackgroundListMediumBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundListMediumBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundChromeDisabledLowBrush"))
    {
        static const GUID settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
        IInspectable *settings = NULL; IUISettings3 *settings3 = NULL; HSTRING name = NULL; Color foreground; HRESULT hr;
        hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
                ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings3_iid, (void **)&settings3);
        if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, UIColorType_Foreground, &foreground);
        if (SUCCEEDED(hr))
        {
            if (wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundChromeDisabledLowBrush"))
            { color.a = wcsstr(WindowsGetStringRawBuffer(key, NULL), L"ListMedium") ? 0x33 : 0x19;
              color.r = foreground.R; color.g = foreground.G; color.b = foreground.B; }
            else { color.a = 255; color.r = color.g = color.b = foreground.R ? 0x85 : 0x7a; }
            hr = xaml_create_solid_color_brush(color, out);
        }
        if (settings3) IUISettings3_Release(settings3); if (settings) IInspectable_Release(settings); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundAccentBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightAccentBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightListAccentHighBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightListAccentMediumBrush") ||
        !wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightListAccentLowBrush"))
    {
        static const GUID settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
        IInspectable *settings = NULL; IUISettings3 *settings3 = NULL; HSTRING name = NULL; Color accent; HRESULT hr;
        hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
                ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings3_iid, (void **)&settings3);
        if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, UIColorType_Accent, &accent);
        if (SUCCEEDED(hr))
        {
            const WCHAR *resource = WindowsGetStringRawBuffer(key, NULL);
            color.a = wcsstr(resource, L"ListAccentHigh") ? 0xb3 : wcsstr(resource, L"ListAccentMedium") ? 0x99 :
                      wcsstr(resource, L"ListAccentLow") ? 0x66 : accent.A;
            color.r = accent.R; color.g = accent.G; color.b = accent.B; hr = xaml_create_solid_color_brush(color, out);
        }
        if (settings3) IUISettings3_Release(settings3); if (settings) IInspectable_Release(settings); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundTransparentBrush"))
    {
        color.a = color.r = color.g = color.b = 0;
        return xaml_create_solid_color_brush(color, out);
    }
    if (!wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightAltAltHighBrush"))
    {
        system_color = GetSysColor(COLOR_WINDOW);
        color.a = 255; color.r = GetRValue(system_color); color.g = GetGValue(system_color); color.b = GetBValue(system_color);
        return xaml_create_solid_color_brush(color, out);
    }
    if (wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundBaseHighBrush") &&
        wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlHighlightAltBaseHighBrush") &&
        wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlPageTextBaseHighBrush") &&
        wcscmp(WindowsGetStringRawBuffer(key, NULL), L"SystemControlForegroundChromeHighBrush")) return E_BOUNDS;
    system_color = GetSysColor(COLOR_WINDOWTEXT);
    color.a = 255; color.r = GetRValue(system_color); color.g = GetGValue(system_color); color.b = GetBValue(system_color);
    return xaml_create_solid_color_brush(color, out);
}
static HRESULT WINAPI map_lookup(IMap_IInspectable_IInspectable *iface, IInspectable *key, IInspectable **out)
{
    struct resource_dictionary *dictionary = from_map(iface);
    struct resource_entry *entry;
    struct deferred_resource *resource;
    struct resource_inflight *loading, current;
    IInspectable *component = NULL;
    HSTRING text;
    HRESULT hr;
    INT32 comparison;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = string_key(key, &text))) return hr;
    TRACE("resource key %s\n", debugstr_w(WindowsGetStringRawBuffer(text, NULL)));
    EnterCriticalSection(&dictionary->lock);
    for (entry = dictionary->entries; entry; entry = entry->next)
        if (SUCCEEDED(WindowsCompareStringOrdinal(entry->key, text, &comparison)) && !comparison) break;
    for (resource = dictionary->deferred; resource; resource = resource->next)
        if (SUCCEEDED(WindowsCompareStringOrdinal(resource->key, text, &comparison)) && !comparison) break;
    if (entry) { *out = entry->value; if (*out) IInspectable_AddRef(*out); hr = S_OK; }
    else if (!resource && !dictionary->application && !dictionary->xbf) hr = E_BOUNDS;
    else
    {
        for (loading = dictionary->inflight; loading; loading = loading->next)
            if (SUCCEEDED(WindowsCompareStringOrdinal(loading->key, text, &comparison)) && !comparison) break;
        if (loading) hr = E_FAIL;
        else
        {
            current.key = text; current.next = dictionary->inflight; dictionary->inflight = &current;
            if (resource)
            {
                hr = IWeakReference_Resolve(dictionary->deferred_component, &IID_IInspectable, &component);
                if (SUCCEEDED(hr) && !component) hr = E_FAIL;
                if (SUCCEEDED(hr)) hr = xaml_load_xbf_resource(component, (IInspectable *)&dictionary->dictionary,
                        dictionary->deferred_xbf, dictionary->deferred_size, resource->offset, resource->end, out);
                if (component) IInspectable_Release(component);
            }
            else hr = lookup_xbf(dictionary, text, out);
            dictionary->inflight = current.next;
            if (SUCCEEDED(hr))
            {
                for (entry = dictionary->entries; entry; entry = entry->next)
                    if (SUCCEEDED(WindowsCompareStringOrdinal(entry->key, text, &comparison)) && !comparison) break;
                if (entry)
                {
                    if (*out) IInspectable_Release(*out);
                    *out = entry->value;
                    if (*out) IInspectable_AddRef(*out);
                }
                else if (!(entry = calloc(1, sizeof(*entry)))) hr = E_OUTOFMEMORY;
                else if (FAILED(hr = WindowsDuplicateString(text, &entry->key))) free(entry);
                else
                {
                    entry->value = *out;
                    if (entry->value) IInspectable_AddRef(entry->value);
                    entry->next = dictionary->entries;
                    dictionary->entries = entry;
                }
                if (FAILED(hr) && *out) { IInspectable_Release(*out); *out = NULL; }
            }
        }
    }
    LeaveCriticalSection(&dictionary->lock);
    if (hr == E_BOUNDS)
    {
        hr = lookup_local_theme(dictionary, key, out);
        if (hr == E_BOUNDS) hr = ensure_application_merged(dictionary);
        else if (SUCCEEDED(hr)) goto found;
        if (SUCCEEDED(hr)) hr = lookup_merged(dictionary, key, out);
        if (hr == E_BOUNDS && dictionary->application) hr = lookup_system_resource(text, out);
    }
found:
    TRACE("resource lookup result %#lx value %p\n", hr, *out);
    WindowsDeleteString(text);
    return hr;
}
static HRESULT WINAPI map_size(IMap_IInspectable_IInspectable *iface, UINT32 *out)
{
    struct resource_dictionary *dictionary = from_map(iface);
    struct resource_entry *entry;
    UINT32 count = 0;
    if (!out) return E_POINTER;
    *out = 0;
    EnterCriticalSection(&dictionary->lock);
    if ((dictionary->application && !dictionary->loaded) || dictionary->xbf || dictionary->deferred)
    {
        LeaveCriticalSection(&dictionary->lock);
        return E_NOTIMPL;
    }
    for (entry = dictionary->entries; entry; entry = entry->next) ++count;
    LeaveCriticalSection(&dictionary->lock);
    *out = count;
    return S_OK;
}
static HRESULT WINAPI map_has_key(IMap_IInspectable_IInspectable *iface, IInspectable *key, boolean *out)
{
    IInspectable *value = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = FALSE;
    hr = map_lookup(iface, key, &value);
    if (SUCCEEDED(hr)) { *out = TRUE; if (value) IInspectable_Release(value); return S_OK; }
    if (hr == E_BOUNDS) return S_OK;
    return hr;
}
static HRESULT WINAPI map_get_view(IMap_IInspectable_IInspectable *iface, IMapView_IInspectable_IInspectable **out)
{ TRACE("dictionary map view requested\n"); if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI map_insert(IMap_IInspectable_IInspectable *iface, IInspectable *key, IInspectable *value, boolean *replaced)
{
    struct resource_dictionary *dictionary = from_map(iface);
    struct resource_entry *entry;
    IInspectable *old = NULL;
    HSTRING text;
    HRESULT hr;
    INT32 comparison;
    if (!replaced) return E_POINTER;
    *replaced = FALSE;
    if (FAILED(hr = string_key(key, &text))) return hr;
    EnterCriticalSection(&dictionary->lock);
    for (entry = dictionary->entries; entry; entry = entry->next)
        if (SUCCEEDED(WindowsCompareStringOrdinal(entry->key, text, &comparison)) && !comparison) break;
    if (entry)
    {
        if (value) IInspectable_AddRef(value);
        old = entry->value;
        entry->value = value;
        *replaced = TRUE;
    }
    else if (!(entry = calloc(1, sizeof(*entry)))) hr = E_OUTOFMEMORY;
    else
    {
        entry->key = text; text = NULL;
        entry->value = value; if (value) IInspectable_AddRef(value);
        entry->next = dictionary->entries; dictionary->entries = entry;
    }
    LeaveCriticalSection(&dictionary->lock);
    if (old) IInspectable_Release(old);
    WindowsDeleteString(text);
    return hr;
}
static HRESULT WINAPI map_remove(IMap_IInspectable_IInspectable *iface, IInspectable *key) { TRACE("dictionary map remove requested\n"); return E_NOTIMPL; }
static HRESULT WINAPI map_clear(IMap_IInspectable_IInspectable *iface)
{
    struct resource_dictionary *dictionary = from_map(iface);
    struct resource_entry *entry, *next;
    struct deferred_resource *resource, *next_resource;
    IWeakReference *component;
    BYTE *xbf, *deferred_xbf;
    EnterCriticalSection(&dictionary->lock);
    if (dictionary->inflight || dictionary->merged_loading) { LeaveCriticalSection(&dictionary->lock); return E_ILLEGAL_METHOD_CALL; }
    entry = dictionary->entries; dictionary->entries = NULL;
    xbf = dictionary->xbf; dictionary->xbf = NULL; dictionary->xbf_size = 0; dictionary->xbf_scope = 0;
    resource = dictionary->deferred; dictionary->deferred = NULL;
    deferred_xbf = dictionary->deferred_xbf; dictionary->deferred_xbf = NULL; dictionary->deferred_size = 0;
    component = dictionary->deferred_component; dictionary->deferred_component = NULL;
    dictionary->loaded = TRUE;
    LeaveCriticalSection(&dictionary->lock);
    CoTaskMemFree(xbf);
    free(deferred_xbf);
    if (component) IWeakReference_Release(component);
    for (; resource; resource = next_resource)
    {
        next_resource = resource->next;
        WindowsDeleteString(resource->key);
        free(resource);
    }
    for (; entry; entry = next)
    {
        next = entry->next;
        WindowsDeleteString(entry->key);
        if (entry->value) IInspectable_Release(entry->value);
        free(entry);
    }
    return S_OK;
}
static const IMap_IInspectable_IInspectableVtbl map_vtbl = {map_query, map_addref, map_release, map_iids,
    map_name, map_trust, map_lookup, map_size, map_has_key, map_get_view, map_insert, map_remove, map_clear};
HRESULT xaml_create_resource_dictionary(BOOL application, IInspectable **out)
{
    struct resource_dictionary *dictionary;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(dictionary = calloc(1, sizeof(*dictionary)))) return E_OUTOFMEMORY;
    dictionary->inner.lpVtbl = &inner_vtbl;
    dictionary->dictionary.lpVtbl = &dictionary_vtbl;
    dictionary->map.lpVtbl = &map_vtbl;
    dictionary->ref = 1;
    dictionary->application = application;
    InitializeCriticalSection(&dictionary->lock);
    if (FAILED(hr = xaml_resource_vector_create(&dictionary->merged)))
    { DeleteCriticalSection(&dictionary->lock); free(dictionary); return hr; }
    if (FAILED(hr = xaml_create_dependency_base((IInspectable *)&dictionary->dictionary,
            &dictionary->dependency_inner, &dictionary->dependency)))
    { IResourceDictionaryVector_Release(dictionary->merged); DeleteCriticalSection(&dictionary->lock); free(dictionary); return hr; }
    /* The inner owns the base; the returned delegating interface must not
     * retain the controlling dictionary. */
    IInspectable_Release(dictionary->dependency);
    *out = (IInspectable *)&dictionary->dictionary;
    return S_OK;
}
HRESULT xaml_create_scoped_resource_dictionary(const BYTE *data, UINT32 size, UINT32 scope, IInspectable **out)
{
    struct resource_dictionary *dictionary;
    HRESULT hr;
    if (!data || !size || !scope || scope >= size || !out) return E_INVALIDARG;
    if (FAILED(hr = xaml_create_resource_dictionary(FALSE, out))) return hr;
    dictionary = from_dictionary((IResourceDictionary *)*out);
    if (!(dictionary->xbf = CoTaskMemAlloc(size)))
    { IInspectable_Release(*out); *out = NULL; return E_OUTOFMEMORY; }
    memcpy(dictionary->xbf, data, size);
    dictionary->xbf_size = size; dictionary->xbf_scope = scope; dictionary->loaded = TRUE;
    return S_OK;
}
struct dictionary_factory { IActivationFactory activation; IResourceDictionaryFactory composable; };
static struct dictionary_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    TRACE("dictionary factory iid %s\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IResourceDictionaryFactory)) *out = &factory.composable;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return dictionary_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return dictionary_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return dictionary_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return xaml_create_resource_dictionary(FALSE, out); }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IResourceDictionaryFactory, struct dictionary_factory, from_factory, composable, &impl->activation)
static HRESULT WINAPI composable_create(IResourceDictionaryFactory *iface, IInspectable *outer, IInspectable **inner, IResourceDictionary **out)
{
    struct resource_dictionary *dictionary;
    IInspectable *object;
    HRESULT hr;
    TRACE("outer %p inner %p out %p\n", outer, inner, out);
    if (!inner || !out) return E_POINTER;
    *inner = NULL; *out = NULL;
    if (FAILED(hr = xaml_create_resource_dictionary(FALSE, &object))) return hr;
    dictionary = from_dictionary((IResourceDictionary *)object);
    dictionary->outer = outer;
    *inner = &dictionary->inner;
    *out = &dictionary->dictionary;
    IResourceDictionary_AddRef(*out);
    return S_OK;
}
static const IResourceDictionaryFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef,
    composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct dictionary_factory factory = {{&factory_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_resource_dictionary_factory = &factory.activation;
