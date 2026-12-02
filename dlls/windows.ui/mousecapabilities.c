/* Windows.Devices.Input.MouseCapabilities
 *
 * Copyright 2026
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License, version 2.1 or later.
 */
#include "private.h"
#include "winuser.h"
#include <stdlib.h>

struct mouse_capabilities { IMouseCapabilities iface; LONG ref; };
static struct mouse_capabilities *impl_from_mouse(IMouseCapabilities *iface)
{ return CONTAINING_RECORD(iface, struct mouse_capabilities, iface); }

static HRESULT WINAPI mouse_QueryInterface(IMouseCapabilities *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IMouseCapabilities)) return E_NOINTERFACE;
    *out = iface;
    IMouseCapabilities_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI mouse_AddRef(IMouseCapabilities *iface)
{ return InterlockedIncrement(&impl_from_mouse(iface)->ref); }
static ULONG WINAPI mouse_Release(IMouseCapabilities *iface)
{
    struct mouse_capabilities *mouse = impl_from_mouse(iface);
    ULONG ref = InterlockedDecrement(&mouse->ref);
    if (!ref) free(mouse);
    return ref;
}
static HRESULT WINAPI mouse_GetIids(IMouseCapabilities *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IMouseCapabilities;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI mouse_GetRuntimeClassName(IMouseCapabilities *iface, HSTRING *name)
{
    static const WCHAR str[] = L"Windows.Devices.Input.MouseCapabilities";
    if (!name) return E_POINTER;
    return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name);
}
static HRESULT WINAPI mouse_GetTrustLevel(IMouseCapabilities *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT query_mouse_capabilities( UINT32 *buttons, BOOL *horizontal_wheel )
{
    RAWINPUTDEVICELIST *devices;
    UINT count, size, i;
    BOOL found = FALSE;
    DWORD error;

    *buttons = 0;
    *horizontal_wheel = FALSE;
    for (;;)
    {
        if (GetRawInputDeviceList( NULL, &count, sizeof(*devices) ) == (UINT)-1)
            return HRESULT_FROM_WIN32( GetLastError() );
        if (!count) break;
        if (!(devices = calloc( count, sizeof(*devices) ))) return E_OUTOFMEMORY;
        size = GetRawInputDeviceList( devices, &count, sizeof(*devices) );
        if (size != (UINT)-1)
        {
            for (i = 0; i < size; ++i)
            {
                RID_DEVICE_INFO info = { .cbSize = sizeof(info) };
                UINT length = sizeof(info);

                if (devices[i].dwType != RIM_TYPEMOUSE ||
                    GetRawInputDeviceInfoW( devices[i].hDevice, RIDI_DEVICEINFO, &info, &length ) == (UINT)-1)
                    continue;
                found = TRUE;
                *buttons = max( *buttons, info.mouse.dwNumberOfButtons );
                *horizontal_wheel |= info.mouse.fHasHorizontalWheel;
            }
            free( devices );
            break;
        }
        error = GetLastError();
        free( devices );
        if (error != ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32( error );
    }
    /* An emulated desktop pointer can exist without an enumerable raw device. */
    if (!found)
    {
        *buttons = GetSystemMetrics( SM_CMOUSEBUTTONS );
        *horizontal_wheel = !!GetSystemMetrics( SM_MOUSEHORIZONTALWHEELPRESENT );
    }
    return S_OK;
}

static HRESULT WINAPI mouse_get_MousePresent( IMouseCapabilities *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = !!GetSystemMetrics( SM_MOUSEPRESENT );
    return S_OK;
}
static HRESULT WINAPI mouse_get_VerticalWheelPresent( IMouseCapabilities *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = !!GetSystemMetrics( SM_MOUSEWHEELPRESENT );
    return S_OK;
}
static HRESULT WINAPI mouse_get_HorizontalWheelPresent( IMouseCapabilities *iface, INT32 *value )
{
    BOOL horizontal_wheel;
    UINT32 buttons;
    HRESULT hr;

    if (!value) return E_POINTER;
    if (FAILED(hr = query_mouse_capabilities( &buttons, &horizontal_wheel ))) return hr;
    *value = !!horizontal_wheel;
    return S_OK;
}
static HRESULT WINAPI mouse_get_SwapButtons( IMouseCapabilities *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = !!GetSystemMetrics( SM_SWAPBUTTON );
    return S_OK;
}
static HRESULT WINAPI mouse_get_NumberOfButtons( IMouseCapabilities *iface, UINT32 *value )
{
    BOOL horizontal_wheel;

    if (!value) return E_POINTER;
    return query_mouse_capabilities( value, &horizontal_wheel );
}
static const IMouseCapabilitiesVtbl mouse_vtbl =
{
    mouse_QueryInterface, mouse_AddRef, mouse_Release, mouse_GetIids, mouse_GetRuntimeClassName,
    mouse_GetTrustLevel, mouse_get_MousePresent, mouse_get_VerticalWheelPresent, mouse_get_HorizontalWheelPresent,
    mouse_get_SwapButtons, mouse_get_NumberOfButtons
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
{ return mouse_GetRuntimeClassName(NULL, name); }
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{ return mouse_GetTrustLevel(NULL, level); }
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
{
    struct mouse_capabilities *mouse;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(mouse = calloc(1, sizeof(*mouse)))) return E_OUTOFMEMORY;
    mouse->iface.lpVtbl = &mouse_vtbl;
    mouse->ref = 1;
    *out = (IInspectable *)&mouse->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *mouse_capabilities_factory = &factory;
