/* Windows.Devices.Input.TouchCapabilities
 *
 * Copyright 2026
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License, version 2.1 or later.
 */
#include "private.h"
#include "winuser.h"
#include <stdlib.h>

struct touch_capabilities { ITouchCapabilities iface; LONG ref; };
static struct touch_capabilities *impl_from_touch(ITouchCapabilities *iface)
{ return CONTAINING_RECORD(iface, struct touch_capabilities, iface); }

static HRESULT WINAPI touch_QueryInterface(ITouchCapabilities *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_ITouchCapabilities)) return E_NOINTERFACE;
    *out = iface;
    ITouchCapabilities_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI touch_AddRef(ITouchCapabilities *iface)
{ return InterlockedIncrement(&impl_from_touch(iface)->ref); }
static ULONG WINAPI touch_Release(ITouchCapabilities *iface)
{
    struct touch_capabilities *touch = impl_from_touch(iface);
    ULONG ref = InterlockedDecrement(&touch->ref);
    if (!ref) free(touch);
    return ref;
}
static HRESULT WINAPI touch_GetIids(ITouchCapabilities *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_ITouchCapabilities;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI touch_GetRuntimeClassName(ITouchCapabilities *iface, HSTRING *name)
{
    static const WCHAR str[] = L"Windows.Devices.Input.TouchCapabilities";
    if (!name) return E_POINTER;
    return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name);
}
static HRESULT WINAPI touch_GetTrustLevel(ITouchCapabilities *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI touch_get_TouchPresent(ITouchCapabilities *iface, INT32 *value)
{
    if (!value) return E_POINTER;
    *value = !!(GetSystemMetrics(SM_DIGITIZER) & (NID_INTEGRATED_TOUCH | NID_EXTERNAL_TOUCH));
    return S_OK;
}
static HRESULT WINAPI touch_get_Contacts(ITouchCapabilities *iface, UINT32 *value)
{
    if (!value) return E_POINTER;
    *value = GetSystemMetrics(SM_MAXIMUMTOUCHES);
    return S_OK;
}
static const ITouchCapabilitiesVtbl touch_vtbl = {touch_QueryInterface, touch_AddRef, touch_Release,
    touch_GetIids, touch_GetRuntimeClassName, touch_GetTrustLevel, touch_get_TouchPresent, touch_get_Contacts};

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE;
    *out = iface;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_AddRef(IActivationFactory *iface) { return 2; }
static ULONG WINAPI factory_Release(IActivationFactory *iface) { return 1; }
static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IActivationFactory; *count = 1; return S_OK;
}
static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{ return touch_GetRuntimeClassName(NULL, name); }
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{ return touch_GetTrustLevel(NULL, level); }
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
{
    struct touch_capabilities *touch;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(touch = calloc(1, sizeof(*touch)))) return E_OUTOFMEMORY;
    touch->iface.lpVtbl = &touch_vtbl;
    touch->ref = 1;
    *out = (IInspectable *)&touch->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *touch_capabilities_factory = &factory;
