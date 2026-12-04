/* Windows.Devices.Input.KeyboardCapabilities
 *
 * Copyright 2026
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License, version 2.1 or later.
 */
#include "private.h"
#include "winuser.h"
#include <stdlib.h>

struct keyboard_capabilities { IKeyboardCapabilities iface; LONG ref; };
static struct keyboard_capabilities *impl_from_keyboard(IKeyboardCapabilities *iface)
{ return CONTAINING_RECORD(iface, struct keyboard_capabilities, iface); }

static HRESULT WINAPI keyboard_QueryInterface(IKeyboardCapabilities *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IKeyboardCapabilities)) return E_NOINTERFACE;
    *out = iface;
    IKeyboardCapabilities_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI keyboard_AddRef(IKeyboardCapabilities *iface)
{ return InterlockedIncrement(&impl_from_keyboard(iface)->ref); }
static ULONG WINAPI keyboard_Release(IKeyboardCapabilities *iface)
{
    struct keyboard_capabilities *keyboard = impl_from_keyboard(iface);
    ULONG ref = InterlockedDecrement(&keyboard->ref);
    if (!ref) free(keyboard);
    return ref;
}
static HRESULT WINAPI keyboard_GetIids(IKeyboardCapabilities *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IKeyboardCapabilities;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI keyboard_GetRuntimeClassName(IKeyboardCapabilities *iface, HSTRING *name)
{
    static const WCHAR str[] = L"Windows.Devices.Input.KeyboardCapabilities";
    if (!name) return E_POINTER;
    return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name);
}
static HRESULT WINAPI keyboard_GetTrustLevel(IKeyboardCapabilities *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI keyboard_get_KeyboardPresent( IKeyboardCapabilities *iface, INT32 *value )
{
    RAWINPUTDEVICELIST *devices;
    UINT count, result, i;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    for (;;)
    {
        if (GetRawInputDeviceList( NULL, &count, sizeof(*devices) ) == (UINT)-1)
            return HRESULT_FROM_WIN32( GetLastError() );
        if (!count) return S_OK;
        if (!(devices = calloc( count, sizeof(*devices) ))) return E_OUTOFMEMORY;
        result = GetRawInputDeviceList( devices, &count, sizeof(*devices) );
        if (result != (UINT)-1) break;
        hr = HRESULT_FROM_WIN32( GetLastError() );
        free( devices );
        if (hr != HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER )) return hr;
    }
    for (i = 0; i < result; ++i)
        if (devices[i].dwType == RIM_TYPEKEYBOARD)
        {
            *value = 1;
            break;
        }
    free( devices );
    return S_OK;
}
static const IKeyboardCapabilitiesVtbl keyboard_vtbl =
{
    keyboard_QueryInterface, keyboard_AddRef, keyboard_Release, keyboard_GetIids,
    keyboard_GetRuntimeClassName, keyboard_GetTrustLevel, keyboard_get_KeyboardPresent
};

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
{ return keyboard_GetRuntimeClassName(NULL, name); }
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{ return keyboard_GetTrustLevel(NULL, level); }
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
{
    struct keyboard_capabilities *keyboard;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(keyboard = calloc(1, sizeof(*keyboard)))) return E_OUTOFMEMORY;
    keyboard->iface.lpVtbl = &keyboard_vtbl;
    keyboard->ref = 1;
    *out = (IInspectable *)&keyboard->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *keyboard_capabilities_factory = &factory;
