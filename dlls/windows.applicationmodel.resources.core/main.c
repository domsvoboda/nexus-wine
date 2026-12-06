/* Windows.ApplicationModel.Resources.Core.ResourceContext.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#define COBJMACROS
#include <stdlib.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "initguid.h"
#include "roapi.h"
#include "activation.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System_UserProfile
#include "windows.system.userprofile.h"
#define WIDL_using_Wine_Resources
#include "resources_private.h"

struct handler
{
    struct handler *next;
    IMapChangedEventHandler_HSTRING_HSTRING *callback;
    INT64 token;
};
struct qualifier_map
{
    IObservableMap_HSTRING_HSTRING observable;
    IMap_HSTRING_HSTRING map;
    LONG ref;
    CRITICAL_SECTION lock;
    struct handler *handlers;
    INT64 next_token;
};
static struct qualifier_map *from_observable(IObservableMap_HSTRING_HSTRING *iface)
{ return CONTAINING_RECORD(iface, struct qualifier_map, observable); }
static struct qualifier_map *from_map(IMap_HSTRING_HSTRING *iface)
{ return CONTAINING_RECORD(iface, struct qualifier_map, map); }
static HRESULT WINAPI observable_query(IObservableMap_HSTRING_HSTRING *iface, REFIID iid, void **out)
{
    struct qualifier_map *map = from_observable(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IObservableMap_HSTRING_HSTRING)) *out = &map->observable;
    else if (IsEqualGUID(iid, &IID_IMap_HSTRING_HSTRING)) *out = &map->map;
    else return E_NOINTERFACE;
    IObservableMap_HSTRING_HSTRING_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI observable_addref(IObservableMap_HSTRING_HSTRING *iface)
{ return InterlockedIncrement(&from_observable(iface)->ref); }
static ULONG WINAPI observable_release(IObservableMap_HSTRING_HSTRING *iface)
{
    struct qualifier_map *map = from_observable(iface);
    struct handler *handler, *next;
    ULONG ref = InterlockedDecrement(&map->ref);
    if (!ref)
    {
        for (handler = map->handlers; handler; handler = next)
        {
            next = handler->next;
            IMapChangedEventHandler_HSTRING_HSTRING_Release(handler->callback);
            free(handler);
        }
        DeleteCriticalSection(&map->lock);
        free(map);
    }
    return ref;
}
static HRESULT WINAPI observable_iids(IObservableMap_HSTRING_HSTRING *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI observable_name(IObservableMap_HSTRING_HSTRING *iface, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(L"Windows.Foundation.Collections.StringMap", 40, name); }
static HRESULT WINAPI observable_trust(IObservableMap_HSTRING_HSTRING *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI observable_add(IObservableMap_HSTRING_HSTRING *iface,
                                    IMapChangedEventHandler_HSTRING_HSTRING *callback, EventRegistrationToken *token)
{
    struct qualifier_map *map = from_observable(iface);
    struct handler *handler;
    if (!callback || !token) return E_POINTER;
    if (!(handler = malloc(sizeof(*handler)))) return E_OUTOFMEMORY;
    IMapChangedEventHandler_HSTRING_HSTRING_AddRef(callback);
    handler->callback = callback;
    EnterCriticalSection(&map->lock);
    handler->token = ++map->next_token;
    handler->next = map->handlers;
    map->handlers = handler;
    token->value = handler->token;
    LeaveCriticalSection(&map->lock);
    return S_OK;
}
static HRESULT WINAPI observable_remove(IObservableMap_HSTRING_HSTRING *iface, EventRegistrationToken token)
{
    struct qualifier_map *map = from_observable(iface);
    struct handler **link, *handler = NULL;
    EnterCriticalSection(&map->lock);
    for (link = &map->handlers; *link; link = &(*link)->next)
        if ((*link)->token == token.value) { handler = *link; *link = handler->next; break; }
    LeaveCriticalSection(&map->lock);
    if (handler) { IMapChangedEventHandler_HSTRING_HSTRING_Release(handler->callback); free(handler); }
    return S_OK;
}
static const IObservableMap_HSTRING_HSTRINGVtbl observable_vtbl = {observable_query, observable_addref,
    observable_release, observable_iids, observable_name, observable_trust, observable_add, observable_remove};
static HRESULT WINAPI map_query(IMap_HSTRING_HSTRING *iface, REFIID iid, void **out)
{ return observable_query(&from_map(iface)->observable, iid, out); }
static ULONG WINAPI map_addref(IMap_HSTRING_HSTRING *iface) { return observable_addref(&from_map(iface)->observable); }
static ULONG WINAPI map_release(IMap_HSTRING_HSTRING *iface) { return observable_release(&from_map(iface)->observable); }
static HRESULT WINAPI map_iids(IMap_HSTRING_HSTRING *iface, ULONG *count, IID **iids)
{ return observable_iids(&from_map(iface)->observable, count, iids); }
static HRESULT WINAPI map_name(IMap_HSTRING_HSTRING *iface, HSTRING *name)
{ return observable_name(&from_map(iface)->observable, name); }
static HRESULT WINAPI map_trust(IMap_HSTRING_HSTRING *iface, TrustLevel *level)
{ return observable_trust(&from_map(iface)->observable, level); }
static const WCHAR *qualifier_value(HSTRING key, WCHAR *locale)
{
    const WCHAR *name = WindowsGetStringRawBuffer(key, NULL);
    if (!wcsicmp(name, L"Language"))
    {
        if (!GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH)) return NULL;
        return locale;
    }
    if (!wcsicmp(name, L"Scale")) return L"100";
    if (!wcsicmp(name, L"Contrast")) return L"standard";
    if (!wcsicmp(name, L"TargetSize")) return L"256";
    if (!wcsicmp(name, L"LayoutDirection")) return L"LTR";
    if (!wcsicmp(name, L"DeviceFamily")) return L"Desktop";
    return NULL;
}
static HRESULT WINAPI map_lookup(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING *out)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    const WCHAR *value;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(value = qualifier_value(key, locale))) return E_BOUNDS;
    return WindowsCreateString(value, wcslen(value), out);
}
static HRESULT WINAPI map_size(IMap_HSTRING_HSTRING *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = 6; return S_OK; }
static HRESULT WINAPI map_has_key(IMap_HSTRING_HSTRING *iface, HSTRING key, boolean *out)
{ WCHAR locale[LOCALE_NAME_MAX_LENGTH]; if (!out) return E_POINTER; *out = !!qualifier_value(key, locale); return S_OK; }
static HRESULT WINAPI map_get_view(IMap_HSTRING_HSTRING *iface, IMapView_HSTRING_HSTRING **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI map_insert(IMap_HSTRING_HSTRING *iface, HSTRING key, HSTRING value, boolean *replaced)
{ if (replaced) *replaced = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI map_remove(IMap_HSTRING_HSTRING *iface, HSTRING key) { return E_NOTIMPL; }
static HRESULT WINAPI map_clear(IMap_HSTRING_HSTRING *iface) { return E_NOTIMPL; }
static const IMap_HSTRING_HSTRINGVtbl map_vtbl = {map_query, map_addref, map_release, map_iids,
    map_name, map_trust, map_lookup, map_size, map_has_key, map_get_view, map_insert, map_remove, map_clear};

struct resource_context
{
    IResourceContext iface;
    LONG ref;
    struct qualifier_map *qualifiers;
    IVectorView_HSTRING *languages;
};
static struct resource_context *context_from_iface(IResourceContext *iface)
{ return CONTAINING_RECORD(iface, struct resource_context, iface); }
static HRESULT WINAPI context_query(IResourceContext *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IResourceContext)) return E_NOINTERFACE;
    *out = iface; IResourceContext_AddRef(iface); return S_OK;
}
static ULONG WINAPI context_addref(IResourceContext *iface) { return InterlockedIncrement(&context_from_iface(iface)->ref); }
static ULONG WINAPI context_release(IResourceContext *iface)
{
    struct resource_context *context = context_from_iface(iface);
    ULONG ref = InterlockedDecrement(&context->ref);
    if (!ref)
    {
        IObservableMap_HSTRING_HSTRING_Release(&context->qualifiers->observable);
        if (context->languages) IVectorView_HSTRING_Release(context->languages);
        free(context);
    }
    return ref;
}
static HRESULT WINAPI context_iids(IResourceContext *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI context_name(IResourceContext *iface, HSTRING *name)
{ static const WCHAR str[] = L"Windows.ApplicationModel.Resources.Core.ResourceContext";
  if (!name) return E_POINTER; return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name); }
static HRESULT WINAPI context_trust(IResourceContext *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI context_qualifiers(IResourceContext *iface, IObservableMap_HSTRING_HSTRING **out)
{ if (!out) return E_POINTER; *out = &context_from_iface(iface)->qualifiers->observable;
  IObservableMap_HSTRING_HSTRING_AddRef(*out); return S_OK; }
static HRESULT WINAPI context_reset(IResourceContext *iface) { return E_NOTIMPL; }
static HRESULT WINAPI context_reset_names(IResourceContext *iface, IInspectable *names) { return E_NOTIMPL; }
static HRESULT WINAPI context_override(IResourceContext *iface, IInspectable *qualifiers) { return E_NOTIMPL; }
static HRESULT WINAPI context_clone(IResourceContext *iface, IResourceContext **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI context_languages(IResourceContext *iface, IVectorView_HSTRING **out)
{
    static const WCHAR class_name[] = L"Windows.System.UserProfile.GlobalizationPreferences";
    struct resource_context *context = context_from_iface(iface);
    IGlobalizationPreferencesStatics *statics;
    HSTRING name;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (context->languages) { *out = context->languages; IVectorView_HSTRING_AddRef(*out); return S_OK; }
    if (FAILED(hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name))) return hr;
    hr = RoGetActivationFactory(name, &IID_IGlobalizationPreferencesStatics, (void **)&statics);
    WindowsDeleteString(name);
    if (FAILED(hr)) return hr;
    hr = IGlobalizationPreferencesStatics_get_Languages(statics, out);
    IGlobalizationPreferencesStatics_Release(statics);
    return hr;
}
static HRESULT WINAPI context_set_languages(IResourceContext *iface, IVectorView_HSTRING *languages)
{
    struct resource_context *context = context_from_iface(iface);
    if (!languages) return E_POINTER;
    IVectorView_HSTRING_AddRef(languages);
    if (context->languages) IVectorView_HSTRING_Release(context->languages);
    context->languages = languages;
    return S_OK;
}
static const IResourceContextVtbl context_vtbl = {context_query, context_addref, context_release,
    context_iids, context_name, context_trust, context_qualifiers, context_reset, context_reset_names,
    context_override, context_clone, context_languages, context_set_languages};
static HRESULT create_context(IResourceContext **out)
{
    struct resource_context *context;
    struct qualifier_map *map;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(context = calloc(1, sizeof(*context)))) return E_OUTOFMEMORY;
    if (!(map = calloc(1, sizeof(*map)))) { free(context); return E_OUTOFMEMORY; }
    map->observable.lpVtbl = &observable_vtbl;
    map->map.lpVtbl = &map_vtbl;
    map->ref = 1;
    InitializeCriticalSection(&map->lock);
    context->iface.lpVtbl = &context_vtbl;
    context->ref = 1;
    context->qualifiers = map;
    *out = &context->iface;
    return S_OK;
}
struct context_factory { IActivationFactory activation; IResourceContextStatics2 statics; LONG ref; };
static struct context_factory *from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct context_factory, activation); }
static struct context_factory *from_statics(IResourceContextStatics2 *iface)
{ return CONTAINING_RECORD(iface, struct context_factory, statics); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct context_factory *factory = from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IResourceContextStatics2)) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{ static const WCHAR str[] = L"Windows.ApplicationModel.Resources.Core.ResourceContext";
  if (!name) return E_POINTER; return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ return create_context((IResourceContext **)out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IResourceContextStatics2 *iface, REFIID iid, void **out)
{ return factory_query(&from_statics(iface)->activation, iid, out); }
static ULONG WINAPI statics_addref(IResourceContextStatics2 *iface) { return factory_addref(&from_statics(iface)->activation); }
static ULONG WINAPI statics_release(IResourceContextStatics2 *iface) { return factory_release(&from_statics(iface)->activation); }
static HRESULT WINAPI statics_iids(IResourceContextStatics2 *iface, ULONG *count, IID **iids)
{ return factory_iids(&from_statics(iface)->activation, count, iids); }
static HRESULT WINAPI statics_name(IResourceContextStatics2 *iface, HSTRING *name)
{ return factory_name(&from_statics(iface)->activation, name); }
static HRESULT WINAPI statics_trust(IResourceContextStatics2 *iface, TrustLevel *level)
{ return factory_trust(&from_statics(iface)->activation, level); }
static HRESULT WINAPI statics_current(IResourceContextStatics2 *iface, IResourceContext **out) { return create_context(out); }
static HRESULT WINAPI statics_set(IResourceContextStatics2 *iface, HSTRING key, HSTRING value) { return E_NOTIMPL; }
static HRESULT WINAPI statics_reset(IResourceContextStatics2 *iface) { return E_NOTIMPL; }
static HRESULT WINAPI statics_reset_names(IResourceContextStatics2 *iface, IInspectable *names) { return E_NOTIMPL; }
static const IResourceContextStatics2Vtbl statics_vtbl = {statics_query, statics_addref, statics_release,
    statics_iids, statics_name, statics_trust, statics_current, statics_set, statics_reset, statics_reset_names, statics_current};
static struct context_factory factory = {{&activation_vtbl}, {&statics_vtbl}, 1};
extern IActivationFactory *resource_loader_factory;
extern IActivationFactory *resource_manager_factory;
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!wcscmp(WindowsGetStringRawBuffer(classid, NULL), L"Windows.ApplicationModel.Resources.Core.ResourceContext"))
        *out = &factory.activation;
    else if (!wcscmp(WindowsGetStringRawBuffer(classid, NULL), L"Windows.ApplicationModel.Resources.ResourceLoader"))
        *out = resource_loader_factory;
    else if (!wcscmp(WindowsGetStringRawBuffer(classid, NULL), L"Windows.ApplicationModel.Resources.Core.ResourceManager"))
        *out = resource_manager_factory;
    else return CLASS_E_CLASSNOTAVAILABLE;
    IActivationFactory_AddRef(*out);
    return S_OK;
}
