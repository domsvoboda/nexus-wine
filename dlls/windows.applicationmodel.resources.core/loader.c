/* Package resource string loader. */
#define COBJMACROS
#include <stdlib.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "activation.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Wine_Resources
#include "resources_private.h"
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(resource);
HRESULT WINAPI __wine_get_package_resource(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
struct loader { IResourceLoader iface; LONG ref; HSTRING map; };
static struct loader *from_loader(IResourceLoader *iface) { return CONTAINING_RECORD(iface, struct loader, iface); }
static HRESULT WINAPI loader_query(IResourceLoader *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IResourceLoader)) return E_NOINTERFACE;
    *out = iface; IResourceLoader_AddRef(iface); return S_OK;
}
static ULONG WINAPI loader_addref(IResourceLoader *iface) { return InterlockedIncrement(&from_loader(iface)->ref); }
static ULONG WINAPI loader_release(IResourceLoader *iface)
{ struct loader *loader = from_loader(iface); ULONG ref = InterlockedDecrement(&loader->ref); if (!ref) { WindowsDeleteString(loader->map); free(loader); } return ref; }
static HRESULT WINAPI loader_iids(IResourceLoader *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI loader_name(IResourceLoader *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.ApplicationModel.Resources.ResourceLoader"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI loader_trust(IResourceLoader *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI loader_string(IResourceLoader *iface, HSTRING key, HSTRING *out)
{
    const WCHAR *map, *name;
    WCHAR *path, *wide = NULL;
    UINT32 map_len, name_len, size, type;
    BYTE *data = NULL;
    int count;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    map = WindowsGetStringRawBuffer(from_loader(iface)->map, &map_len);
    name = WindowsGetStringRawBuffer(key, &name_len);
    if (!name_len || map_len > 32767 || name_len > 32767 || !(path = malloc(((SIZE_T)map_len + name_len + 2) * sizeof(*path)))) return E_INVALIDARG;
    memcpy(path, map, map_len * sizeof(*path)); path[map_len] = '/';
    memcpy(path + map_len + 1, name, name_len * sizeof(*path)); path[map_len + name_len + 1] = 0;
    TRACE("resource %s\n", debugstr_w(path));
    hr = __wine_get_package_resource(path, &data, &size, &type);
    free(path);
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) return S_OK;
    if (FAILED(hr)) return hr;
    if (type == 0 && !(size % sizeof(WCHAR)))
    {
        count = size / sizeof(WCHAR);
        if (count && !((WCHAR *)data)[count - 1]) --count;
        hr = WindowsCreateString((WCHAR *)data, count, out);
    }
    else if (type == 3 || type == 4)
    {
        count = MultiByteToWideChar(type == 4 ? CP_UTF8 : CP_ACP, 0, (char *)data, size, NULL, 0);
        if (!count || !(wide = malloc((SIZE_T)count * sizeof(WCHAR)))) hr = E_FAIL;
        else
        {
            MultiByteToWideChar(type == 4 ? CP_UTF8 : CP_ACP, 0, (char *)data, size, wide, count);
            if (count && !wide[count - 1]) --count;
            hr = WindowsCreateString(wide, count, out);
        }
    }
    else hr = E_NOTIMPL;
    CoTaskMemFree(data); free(wide);
    return hr;
}
static const IResourceLoaderVtbl loader_vtbl = {loader_query, loader_addref, loader_release, loader_iids, loader_name, loader_trust, loader_string};
static HRESULT create_loader(HSTRING name, IResourceLoader **out)
{
    static const WCHAR default_map[] = L"Resources";
    struct loader *loader;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(loader = calloc(1, sizeof(*loader)))) return E_OUTOFMEMORY;
    loader->iface.lpVtbl = &loader_vtbl; loader->ref = 1;
    hr = name ? WindowsDuplicateString(name, &loader->map) : WindowsCreateString(default_map, ARRAY_SIZE(default_map)-1, &loader->map);
    if (FAILED(hr)) { free(loader); return hr; }
    *out = &loader->iface; return S_OK;
}
struct loader_factory { IActivationFactory activation; IResourceLoaderFactory factory; IResourceLoaderStatics2 statics; LONG ref; };
static struct loader_factory *from_activation(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct loader_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct loader_factory *factory = from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IResourceLoaderFactory)) *out = &factory->factory;
    else if (IsEqualGUID(iid, &IID_IResourceLoaderStatics2)) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return loader_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return loader_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return create_loader(NULL, (IResourceLoader **)out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
#define FORWARD(prefix, type, member) \
static struct loader_factory *prefix##_from(type *iface) { return CONTAINING_RECORD(iface, struct loader_factory, member); } \
static HRESULT WINAPI prefix##_query(type *iface, REFIID iid, void **out) { return factory_query(&prefix##_from(iface)->activation, iid, out); } \
static ULONG WINAPI prefix##_addref(type *iface) { return factory_addref(&prefix##_from(iface)->activation); } \
static ULONG WINAPI prefix##_release(type *iface) { return factory_release(&prefix##_from(iface)->activation); } \
static HRESULT WINAPI prefix##_iids(type *iface, ULONG *count, IID **iids) { return factory_iids(&prefix##_from(iface)->activation, count, iids); } \
static HRESULT WINAPI prefix##_name(type *iface, HSTRING *out) { return factory_name(&prefix##_from(iface)->activation, out); } \
static HRESULT WINAPI prefix##_trust(type *iface, TrustLevel *out) { return factory_trust(&prefix##_from(iface)->activation, out); }
FORWARD(named, IResourceLoaderFactory, factory)
FORWARD(statics, IResourceLoaderStatics2, statics)
static HRESULT WINAPI named_create(IResourceLoaderFactory *iface, HSTRING name, IResourceLoader **out) { return create_loader(name, out); }
static HRESULT WINAPI statics_default(IResourceLoaderStatics2 *iface, IResourceLoader **out) { return create_loader(NULL, out); }
static HRESULT WINAPI statics_named(IResourceLoaderStatics2 *iface, HSTRING name, IResourceLoader **out) { return create_loader(name, out); }
static const IResourceLoaderFactoryVtbl named_vtbl = {named_query, named_addref, named_release, named_iids, named_name, named_trust, named_create};
static const IResourceLoaderStatics2Vtbl statics_vtbl = {statics_query, statics_addref, statics_release, statics_iids, statics_name, statics_trust,
    statics_default, statics_named, statics_default, statics_named};
static struct loader_factory factory = {{&activation_vtbl}, {&named_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *resource_loader_factory = &factory.activation;
