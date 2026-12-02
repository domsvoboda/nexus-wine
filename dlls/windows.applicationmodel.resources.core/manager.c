/* ResourceManager access to the existing prepared-package PRI resolver.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <stdlib.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "activation.h"
#include "appmodel.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Wine_Resources
#include "resources_private.h"
#include "wine/debug.h"
#include "resource-language.h"
WINE_DEFAULT_DEBUG_CHANNEL(resource);
HRESULT WINAPI __wine_get_package_resource(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
HRESULT package_resource_map_exists(const WCHAR *);
HRESULT package_resource_for_language(const WCHAR *, const WCHAR *, BYTE **, UINT32 *, UINT32 *, struct selected_resource_language *);

struct resource_object
{
    IInspectable iface;
    LONG ref;
    const IID *iid;
    const WCHAR *name;
    HSTRING value;
    IInspectable iterable;
    HSTRING language;
    unsigned int language_fallback;
    BOOL language_matches;
};
static struct resource_object *from_object(IInspectable *iface)
{ return CONTAINING_RECORD(iface, struct resource_object, iface); }
static BOOL query_resource_map_iterable(struct resource_object *, REFIID, void **);
static void init_resource_map_iterable(struct resource_object *);

static HRESULT WINAPI object_query(IInspectable *iface, REFIID iid, void **out)
{
    struct resource_object *object = from_object(iface);
    TRACE("%s QueryInterface %s\n", debugstr_w(object->name), debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (query_resource_map_iterable(object, iid, out)) return S_OK;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable)
        && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, object->iid)) return E_NOINTERFACE;
    *out = iface;
    IInspectable_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI object_addref(IInspectable *iface)
{ return InterlockedIncrement(&from_object(iface)->ref); }
static ULONG WINAPI object_release(IInspectable *iface)
{
    struct resource_object *object = from_object(iface);
    ULONG ref = InterlockedDecrement(&object->ref);
    if (!ref) { WindowsDeleteString(object->value); WindowsDeleteString(object->language); free(object); }
    return ref;
}
static HRESULT WINAPI object_iids(IInspectable *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out) return E_OUTOFMEMORY;
    **out = *from_object(iface)->iid;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI object_name(IInspectable *iface, HSTRING *out)
{
    const WCHAR *name = from_object(iface)->name;
    if (!out) return E_POINTER;
    return WindowsCreateString(name, wcslen(name), out);
}
static HRESULT WINAPI object_trust(IInspectable *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define OBJECT_BASE(prefix, type) \
static HRESULT WINAPI prefix##_query(type *iface, REFIID iid, void **out) { return object_query((IInspectable *)iface, iid, out); } \
static ULONG WINAPI prefix##_addref(type *iface) { return object_addref((IInspectable *)iface); } \
static ULONG WINAPI prefix##_release(type *iface) { return object_release((IInspectable *)iface); } \
static HRESULT WINAPI prefix##_iids(type *iface, ULONG *count, IID **out) { return object_iids((IInspectable *)iface, count, out); } \
static HRESULT WINAPI prefix##_name(type *iface, HSTRING *out) { return object_name((IInspectable *)iface, out); } \
static HRESULT WINAPI prefix##_trust(type *iface, TrustLevel *out) { return object_trust((IInspectable *)iface, out); }
#define BASE_VTBL(prefix) prefix##_query, prefix##_addref, prefix##_release, prefix##_iids, prefix##_name, prefix##_trust
static HRESULT create_object(const void *vtbl, const IID *iid, const WCHAR *name, HSTRING value, void **out)
{
    struct resource_object *object;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(object = calloc(1, sizeof(*object)))) return E_OUTOFMEMORY;
    object->iface.lpVtbl = vtbl;
    object->ref = 1;
    object->iid = iid;
    if (IsEqualGUID(iid, &IID_IResourceMap)) init_resource_map_iterable(object);
    object->name = name;
    if (FAILED(hr = WindowsDuplicateString(value, &object->value))) { free(object); return hr; }
    *out = &object->iface;
    return S_OK;
}

OBJECT_BASE(candidate, IResourceCandidate)
#include "qualifier-vector.inc"
static HRESULT WINAPI candidate_qualifiers(IResourceCandidate *iface, IInspectable **out)
{
    return create_qualifier_view(from_object((IInspectable *)iface), out);
}
static HRESULT WINAPI candidate_match(IResourceCandidate *iface, boolean *out)
{ if (!out) return E_POINTER; *out = TRUE; return S_OK; }
static HRESULT WINAPI candidate_default(IResourceCandidate *iface, boolean *out)
{
    WARN("ResourceCandidate default flags are not implemented.\n");
    if (!out) return E_POINTER;
    return E_NOTIMPL;
}
static HRESULT WINAPI candidate_string(IResourceCandidate *iface, HSTRING *out)
{
    if (!out) return E_POINTER;
    return WindowsDuplicateString(from_object((IInspectable *)iface)->value, out);
}
static HRESULT WINAPI candidate_file(IResourceCandidate *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI candidate_qualifier(IResourceCandidate *iface, HSTRING name, HSTRING *out)
{
    const WCHAR *qualifier = WindowsGetStringRawBuffer(name, NULL);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!wcsicmp(qualifier, L"Language"))
        return WindowsDuplicateString(from_object((IInspectable *)iface)->language, out);
    WARN("Unsupported resource qualifier %s.\n", debugstr_hstring(name));
    return E_NOTIMPL;
}
static const IResourceCandidateVtbl candidate_vtbl =
{
    BASE_VTBL(candidate), candidate_qualifiers, candidate_match, candidate_default,
    candidate_default, candidate_string, candidate_file, candidate_qualifier
};

/* The resolver already selects locale/scale candidates and validates file
 * payload ownership. Keep its failure behavior; never invent a file path. */
static HRESULT resource_string(const BYTE *data, UINT32 size, UINT32 type, HSTRING *out)
{
    WCHAR *wide;
    UINT32 count;
    int chars;
    HRESULT hr;
    *out = NULL;
    if (type == 0)
    {
        if (size % sizeof(WCHAR)) return E_INVALIDARG;
        count = size / sizeof(WCHAR);
        if (count && !((const WCHAR *)data)[count - 1]) count--;
        return WindowsCreateString((const WCHAR *)data, count, out);
    }
    if (type != 3 && type != 4 && type != 5) return E_NOTIMPL;
    if (size && !data[size - 1]) size--;
    if (!size) return S_OK;
    chars = MultiByteToWideChar(type == 3 ? CP_ACP : CP_UTF8,
                              type == 3 ? 0 : MB_ERR_INVALID_CHARS, (const char *)data, size, NULL, 0);
    if (!chars) return HRESULT_FROM_WIN32(GetLastError());
    if (!(wide = malloc((SIZE_T)chars * sizeof(*wide)))) return E_OUTOFMEMORY;
    MultiByteToWideChar(type == 3 ? CP_ACP : CP_UTF8, type == 3 ? 0 : MB_ERR_INVALID_CHARS,
                       (const char *)data, size, wide, chars);
    hr = WindowsCreateString(wide, chars, out);
    free(wide);
    return hr;
}
static HRESULT map_path(IResourceMap *iface, HSTRING name, HSTRING *out)
{
    HSTRING prefix = from_object((IInspectable *)iface)->value;
    UINT32 prefix_len, name_len, i;
    const WCHAR *base = WindowsGetStringRawBuffer(prefix, &prefix_len);
    const WCHAR *key = WindowsGetStringRawBuffer(name, &name_len);
    WCHAR *path;
    HRESULT hr;
    *out = NULL;
    if (!name_len || prefix_len + (SIZE_T)name_len + 1 > 32767
        || wcslen(key) != name_len || wcslen(base) != prefix_len) return E_INVALIDARG;
    if (!(path = malloc((prefix_len + (SIZE_T)name_len + 2) * sizeof(*path)))) return E_OUTOFMEMORY;
    memcpy(path, base, prefix_len * sizeof(*path));
    if (prefix_len) path[prefix_len++] = '/';
    memcpy(path + prefix_len, key, name_len * sizeof(*path));
    for (i = 0; i < prefix_len + name_len; i++) if (path[i] == '\\') path[i] = '/';
    hr = WindowsCreateString(path, prefix_len + name_len, out);
    free(path);
    return hr;
}
OBJECT_BASE(map, IResourceMap)
static HRESULT WINAPI map_uri(IResourceMap *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT resource_candidate_from_path(HSTRING path, IResourceContext *context, IResourceCandidate **out)
{
    BYTE *data = NULL;
    UINT32 size, type;
    HSTRING value = NULL, language = NULL;
    struct selected_resource_language resolved_language;
    IVectorView_HSTRING *languages;
    UINT32 count;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (context)
    {
        if (FAILED(hr = IResourceContext_get_Languages(context, &languages))) return hr;
        hr = IVectorView_HSTRING_get_Size(languages, &count);
        if (SUCCEEDED(hr) && count) hr = IVectorView_HSTRING_GetAt(languages, 0, &language);
        IVectorView_HSTRING_Release(languages);
        if (FAILED(hr)) return hr;
    }
    TRACE("ResourceMap.GetValue %s in %s.\n", debugstr_hstring(path), debugstr_hstring(language));
    hr = package_resource_for_language(WindowsGetStringRawBuffer(path, NULL),
            language ? WindowsGetStringRawBuffer(language, NULL) : NULL, &data, &size, &type, &resolved_language);
    if (FAILED(hr)) WARN("Cannot resolve %s in %s: %#lx.\n", debugstr_hstring(path), debugstr_hstring(language), hr);
    WindowsDeleteString(language);
    if (SUCCEEDED(hr))
    {
        hr = resource_string(data, size, type, &value);
        if (FAILED(hr)) WARN("Cannot convert %s resource type %u: %#lx.\n", debugstr_hstring(path), type, hr);
    }
    CoTaskMemFree(data);
    if (SUCCEEDED(hr)) hr = create_object(&candidate_vtbl, &IID_IResourceCandidate,
        L"Windows.ApplicationModel.Resources.Core.ResourceCandidate", value, (void **)out);
    if (SUCCEEDED(hr))
    {
        struct resource_object *candidate = from_object((IInspectable *)*out);
        candidate->language_fallback = resolved_language.fallback;
        candidate->language_matches = resolved_language.matches;
        hr = WindowsCreateString(resolved_language.name, wcslen(resolved_language.name), &candidate->language);
        if (FAILED(hr))
        {
            IResourceCandidate_Release(*out);
            *out = NULL;
        }
    }
    WindowsDeleteString(value);
    return hr;
}
static HRESULT WINAPI map_value(IResourceMap *iface, HSTRING name, IResourceCandidate **out)
{
    HSTRING path;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = map_path(iface, name, &path))) return hr;
    hr = resource_candidate_from_path(path, NULL, out);
    WindowsDeleteString(path);
    return hr;
}

#include "map-iteration.inc"

static void init_resource_map_iterable(struct resource_object *object)
{
    object->iterable.lpVtbl = &iterable_vtbl.inspectable;
}

static BOOL query_resource_map_iterable(struct resource_object *object, REFIID iid, void **out)
{
    if (!IsEqualGUID(object->iid, &IID_IResourceMap) || !IsEqualGUID(iid, &resource_iterable_iid)) return FALSE;
    *out = &object->iterable;
    object_addref(&object->iface);
    return TRUE;
}

static HRESULT WINAPI map_value_context(IResourceMap *iface, HSTRING name, IResourceContext *context, IResourceCandidate **out)
{
    HSTRING path;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = map_path(iface, name, &path))) return hr;
    hr = resource_candidate_from_path(path, context, out);
    WindowsDeleteString(path);
    return hr;
}
static const IResourceMapVtbl map_vtbl;
static HRESULT WINAPI map_subtree(IResourceMap *iface, HSTRING name, IResourceMap **out)
{
    HSTRING path;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = map_path(iface, name, &path))) return hr;
    TRACE("ResourceMap.GetSubtree %s\n", debugstr_hstring(path));
    hr = package_resource_map_exists(WindowsGetStringRawBuffer(path, NULL));
    if (SUCCEEDED(hr)) hr = create_object(&map_vtbl, &IID_IResourceMap,
        L"Windows.ApplicationModel.Resources.Core.ResourceMap", path, (void **)out);
    WindowsDeleteString(path);
    return hr;
}
static const IResourceMapVtbl map_vtbl = {BASE_VTBL(map), map_uri, map_value, map_value_context, map_subtree};

OBJECT_BASE(manager, IResourceManager)
static HRESULT WINAPI manager_map(IResourceManager *iface, IResourceMap **out)
{
    TRACE("MainResourceMap\n");
    return create_object(&map_vtbl, &IID_IResourceMap,
        L"Windows.ApplicationModel.Resources.Core.ResourceMap", NULL, (void **)out);
}
static HRESULT WINAPI manager_maps(IResourceManager *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI manager_context(IResourceManager *iface, IResourceContext **out)
{
    static const WCHAR name[] = L"Windows.ApplicationModel.Resources.Core.ResourceContext";
    IResourceContextStatics2 *statics;
    HSTRING str;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = WindowsCreateString(name, ARRAY_SIZE(name) - 1, &str))) return hr;
    hr = RoGetActivationFactory(str, &IID_IResourceContextStatics2, (void **)&statics);
    WindowsDeleteString(str);
    if (FAILED(hr)) return hr;
    hr = IResourceContextStatics2_GetForCurrentView(statics, out);
    IResourceContextStatics2_Release(statics);
    return hr;
}
static HRESULT WINAPI manager_load(IResourceManager *iface, IInspectable *files) { return E_NOTIMPL; }
static const IResourceManagerVtbl manager_vtbl =
{BASE_VTBL(manager), manager_map, manager_maps, manager_context, manager_load, manager_load};
static struct resource_object current_manager =
{
    {(const IInspectableVtbl *)&manager_vtbl}, 1, &IID_IResourceManager,
    L"Windows.ApplicationModel.Resources.Core.ResourceManager", NULL
};

struct manager_factory { IActivationFactory activation; IResourceManagerStatics statics; };
static struct manager_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IResourceManagerStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{ return object_name(&current_manager.iface, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out)
{ return object_trust(&current_manager.iface, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl =
{factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IResourceManagerStatics *iface, REFIID iid, void **out)
{ return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IResourceManagerStatics *iface) { return 2; }
static HRESULT WINAPI statics_iids(IResourceManagerStatics *iface, ULONG *count, IID **out)
{ return factory_iids(&factory.activation, count, out); }
static HRESULT WINAPI statics_name(IResourceManagerStatics *iface, HSTRING *out)
{ return factory_name(&factory.activation, out); }
static HRESULT WINAPI statics_trust(IResourceManagerStatics *iface, TrustLevel *out)
{ return factory_trust(&factory.activation, out); }
static HRESULT WINAPI statics_current(IResourceManagerStatics *iface, IResourceManager **out)
{
    if (!out) return E_POINTER;
    *out = (IResourceManager *)&current_manager.iface;
    IResourceManager_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI statics_reference(IResourceManagerStatics *iface, HSTRING name, boolean *out)
{
    if (!out) return E_POINTER;
    *out = !_wcsnicmp(WindowsGetStringRawBuffer(name, NULL), L"ms-resource:", 12);
    return S_OK;
}
static const IResourceManagerStaticsVtbl statics_vtbl =
{statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust, statics_current, statics_reference};
static struct manager_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *resource_manager_factory = &factory.activation;
