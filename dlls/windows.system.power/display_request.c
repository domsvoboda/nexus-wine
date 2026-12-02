/* Windows.System.Display.DisplayRequest
 *
 * Copyright 2026
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License, version 2.1 or later.
 */
#define COBJMACROS
#include "objbase.h"
#include "activation.h"
#include "winstring.h"
#include "wine/debug.h"

#define WIDL_using_Windows_System_Display
#include "windows.system.display.h"

#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(power);

struct display_request
{
    IDisplayRequest iface;
    LONG ref;
    HANDLE handle;
    SRWLOCK lock;
    UINT active;
};

static struct display_request *impl_from_request(IDisplayRequest *iface)
{ return CONTAINING_RECORD(iface, struct display_request, iface); }

static HRESULT WINAPI request_QueryInterface(IDisplayRequest *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IDisplayRequest)) return E_NOINTERFACE;
    *out = iface;
    IDisplayRequest_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI request_AddRef(IDisplayRequest *iface)
{ return InterlockedIncrement(&impl_from_request(iface)->ref); }
static ULONG WINAPI request_Release(IDisplayRequest *iface)
{
    struct display_request *request = impl_from_request(iface);
    ULONG ref = InterlockedDecrement(&request->ref);
    if (!ref)
    {
        if (request->active) PowerClearRequest( request->handle, PowerRequestDisplayRequired );
        CloseHandle( request->handle );
        free( request );
    }
    return ref;
}
static HRESULT WINAPI request_GetIids(IDisplayRequest *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IDisplayRequest;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI request_GetRuntimeClassName(IDisplayRequest *iface, HSTRING *name)
{
    static const WCHAR str[] = L"Windows.System.Display.DisplayRequest";
    if (!name) return E_POINTER;
    return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name);
}
static HRESULT WINAPI request_GetTrustLevel(IDisplayRequest *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI request_RequestActive( IDisplayRequest *iface )
{
    struct display_request *request = impl_from_request( iface );
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive( &request->lock );
    if (request->active == UINT_MAX) hr = E_UNEXPECTED;
    else if (!request->active && !PowerSetRequest( request->handle, PowerRequestDisplayRequired ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else
    {
        if (!request->active) FIXME( "Host display inhibition is not implemented.\n" );
        ++request->active;
    }
    ReleaseSRWLockExclusive( &request->lock );
    return hr;
}
static HRESULT WINAPI request_RequestRelease( IDisplayRequest *iface )
{
    struct display_request *request = impl_from_request( iface );
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive( &request->lock );
    if (!request->active) hr = E_FAIL;
    else if (request->active == 1 && !PowerClearRequest( request->handle, PowerRequestDisplayRequired ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else --request->active;
    ReleaseSRWLockExclusive( &request->lock );
    return hr;
}
static const IDisplayRequestVtbl request_vtbl =
{
    request_QueryInterface, request_AddRef, request_Release, request_GetIids,
    request_GetRuntimeClassName, request_GetTrustLevel, request_RequestActive, request_RequestRelease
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
{ return request_GetRuntimeClassName(NULL, name); }
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{ return request_GetTrustLevel(NULL, level); }
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
{
    static WCHAR reason[] = L"Windows Runtime display request";
    REASON_CONTEXT context =
    {
        .Version = POWER_REQUEST_CONTEXT_VERSION,
        .Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING,
        .Reason.SimpleReasonString = reason,
    };
    struct display_request *request;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(request = calloc(1, sizeof(*request)))) return E_OUTOFMEMORY;
    request->handle = PowerCreateRequest( &context );
    if (!request->handle || request->handle == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        free( request );
        return hr;
    }
    InitializeSRWLock( &request->lock );
    request->iface.lpVtbl = &request_vtbl;
    request->ref = 1;
    *out = (IInspectable *)&request->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *display_request_factory = &factory;
