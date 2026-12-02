/* Tests for the window-backed UWP lifecycle.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#define COBJMACROS
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "appmodel.h"
#include "winstring.h"
#include "winuser.h"
#include "roapi.h"
#include "weakreference.h"
#include "dxgi1_2.h"
#include "d3d11.h"
#include "d2d1_1.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_ViewManagement
#define WIDL_using_Windows_Devices_Input
#define WIDL_using_Windows_System
#include "windows.applicationmodel.core.h"
#include "windows.ui.input.h"
#include "initguid.h"
#include "windows.ui.viewmanagement.h"
#define WIDL_using_Windows_Graphics_Display
#include "windows.graphics.display.h"
#include "wine/uwp_window.h"
#include "wine/test.h"

static unsigned int sequence[8], sequence_count;
static BOOL fail_setwindow;
static ICoreWindow *observed_window;
static ICoreWindow *retained_window;
static ICoreApplication *active_application;
static HWND observed_hwnd;
static unsigned int received_events;
static LONG source_refs = 1, view_refs = 1, handler_refs = 1;
static ICoreApplicationExit *application_exit;
static EventRegistrationToken exiting_token;
static LONG exiting_refs = 1;
static unsigned int exiting_calls;
static HRESULT WINAPI exiting_query( IEventHandler_IInspectable *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IEventHandler_IInspectable)) return E_NOINTERFACE;
    *out = iface;
    IEventHandler_IInspectable_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI exiting_addref( IEventHandler_IInspectable *iface ) { return InterlockedIncrement(&exiting_refs); }
static ULONG WINAPI exiting_release( IEventHandler_IInspectable *iface ) { return InterlockedDecrement(&exiting_refs); }
static HRESULT WINAPI exiting_invoke( IEventHandler_IInspectable *iface, IInspectable *sender, IInspectable *args )
{
    HRESULT hr;
    ++exiting_calls;
    /* Revocation from inside a callback must not deadlock or free the snapshot. */
    hr = ICoreApplicationExit_remove_Exiting(application_exit, exiting_token);
    ok(hr == S_OK && exiting_refs == 2, "Reentrant removal returned %#lx, refs %ld.\n", hr, exiting_refs);
    return S_OK;
}
static const IEventHandler_IInspectableVtbl exiting_vtbl =
{
    exiting_query, exiting_addref, exiting_release, exiting_invoke
};
static IEventHandler_IInspectable exiting_handler = {&exiting_vtbl};
static const IFrameworkViewSourceVtbl source_vtbl;
static const IFrameworkViewVtbl view_vtbl;
static const ITypedEventHandler_CoreApplicationView_IActivatedEventArgsVtbl handler_vtbl;
static IFrameworkViewSource source = {&source_vtbl};
static IFrameworkView view = {&view_vtbl};
static ITypedEventHandler_CoreApplicationView_IActivatedEventArgs handler = {&handler_vtbl};
static LONG display_handler_refs = 1;
static unsigned int display_notifications;
static HRESULT WINAPI display_handler_QueryInterface( ITypedEventHandler_DisplayInformation_IInspectable *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_ITypedEventHandler_DisplayInformation_IInspectable)) return E_NOINTERFACE;
    *out = iface;
    ITypedEventHandler_DisplayInformation_IInspectable_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI display_handler_AddRef( ITypedEventHandler_DisplayInformation_IInspectable *iface ) { return InterlockedIncrement( &display_handler_refs ); }
static ULONG WINAPI display_handler_Release( ITypedEventHandler_DisplayInformation_IInspectable *iface ) { return InterlockedDecrement( &display_handler_refs ); }
static HRESULT WINAPI display_handler_Invoke( ITypedEventHandler_DisplayInformation_IInspectable *iface, IDisplayInformation *sender, IInspectable *args )
{ ++display_notifications; return S_OK; }
static const ITypedEventHandler_DisplayInformation_IInspectableVtbl display_handler_vtbl =
{ display_handler_QueryInterface, display_handler_AddRef, display_handler_Release, display_handler_Invoke };
static ITypedEventHandler_DisplayInformation_IInspectable display_handler = {&display_handler_vtbl};
static LONG back_handler_refs = 1;
static unsigned int back_notifications;
static HRESULT WINAPI back_handler_QueryInterface( IEventHandler_BackRequestedEventArgs *iface, REFIID iid, void **out )
{ if (!out) return E_POINTER; *out = iface; IEventHandler_BackRequestedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI back_handler_AddRef( IEventHandler_BackRequestedEventArgs *iface ) { return InterlockedIncrement(&back_handler_refs); }
static ULONG WINAPI back_handler_Release( IEventHandler_BackRequestedEventArgs *iface ) { return InterlockedDecrement(&back_handler_refs); }
static HRESULT WINAPI back_handler_Invoke( IEventHandler_BackRequestedEventArgs *iface, IInspectable *sender, IBackRequestedEventArgs *args )
{ ++back_notifications; return IBackRequestedEventArgs_put_Handled(args, TRUE); }
static const IEventHandler_BackRequestedEventArgsVtbl back_handler_vtbl =
{back_handler_QueryInterface, back_handler_AddRef, back_handler_Release, back_handler_Invoke};
static IEventHandler_BackRequestedEventArgs back_handler = {&back_handler_vtbl};
static DWORD WINAPI resolve_core_window_thread( void *param )
{
    IAgileReference *reference = param;
    ICoreWindow *window;
    Rect bounds;
    HRESULT hr;
    hr = RoInitialize( RO_INIT_SINGLETHREADED );
    ok( hr == S_OK, "Thread RoInitialize returned %#lx.\n", hr );
    hr = IAgileReference_Resolve( reference, &IID_ICoreWindow, (void **)&window );
    ok( hr == S_OK, "Cross-apartment Resolve returned %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = ICoreWindow_get_Bounds( window, &bounds );
        ok( hr == S_OK && bounds.Width > 0 && bounds.Height > 0,
                "Cross-apartment Bounds returned %#lx (%g x %g).\n", hr, bounds.Width, bounds.Height );
        ICoreWindow_Release( window );
    }
    RoUninitialize();
    return 0;
}

static void record( unsigned int event )
{
    if (sequence_count < ARRAY_SIZE(sequence)) sequence[sequence_count++] = event;
    else ok( 0, "Too many callbacks.\n" );
}
static HRESULT WINAPI source_QueryInterface( IFrameworkViewSource *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IFrameworkViewSource ))
    {
        *out = iface;
        IFrameworkViewSource_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI source_AddRef( IFrameworkViewSource *iface ) { return InterlockedIncrement( &source_refs ); }
static ULONG WINAPI source_Release( IFrameworkViewSource *iface ) { return InterlockedDecrement( &source_refs ); }
static HRESULT WINAPI source_GetIids( IFrameworkViewSource *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI source_GetRuntimeClassName( IFrameworkViewSource *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI source_GetTrustLevel( IFrameworkViewSource *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI source_CreateView( IFrameworkViewSource *iface, IFrameworkView **out )
{
    record( 1 );
    *out = &view;
    IFrameworkView_AddRef( *out );
    return S_OK;
}
static const IFrameworkViewSourceVtbl source_vtbl =
{
    source_QueryInterface, source_AddRef, source_Release, source_GetIids,
    source_GetRuntimeClassName, source_GetTrustLevel, source_CreateView
};

static HRESULT WINAPI view_QueryInterface( IFrameworkView *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IFrameworkView ))
    {
        *out = iface;
        IFrameworkView_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI view_AddRef( IFrameworkView *iface ) { return InterlockedIncrement( &view_refs ); }
static ULONG WINAPI view_Release( IFrameworkView *iface ) { return InterlockedDecrement( &view_refs ); }
static HRESULT WINAPI view_GetIids( IFrameworkView *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetRuntimeClassName( IFrameworkView *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetTrustLevel( IFrameworkView *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI view_Initialize( IFrameworkView *iface, ICoreApplicationView *app_view )
{
    EventRegistrationToken token;
    ICoreApplicationView *current;
    ICoreApplicationView5 *view5;
    IPropertySet *properties, *again;
    HRESULT hr;
    record( 2 );
    hr = ICoreApplication_GetCurrentView( active_application, &current );
    ok( hr == S_OK && current == app_view, "GetCurrentView returned %#lx, %p vs %p.\n", hr, current, app_view );
    if (SUCCEEDED( hr )) ICoreApplicationView_Release( current );
    hr = ICoreApplicationView_QueryInterface( app_view, &IID_ICoreApplicationView5, (void **)&view5 );
    ok( hr == S_OK, "ICoreApplicationView5 returned %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = ICoreApplicationView5_get_Properties(view5, &properties);
        ok(hr == S_OK && properties, "get_Properties returned %#lx, %p.\n", hr, properties);
        if (SUCCEEDED(hr))
        {
            hr = ICoreApplicationView5_get_Properties(view5, &again);
            ok(hr == S_OK && again == properties, "Repeated get_Properties returned %#lx, %p.\n", hr, again);
            if (SUCCEEDED(hr)) IPropertySet_Release(again);
            IPropertySet_Release(properties);
        }
        ICoreApplicationView5_Release(view5);
    }
    hr = ICoreApplicationView_add_Activated( app_view, &handler, &token );
    ok( hr == S_OK, "add_Activated returned %#lx.\n", hr );
    return hr;
}
static void test_core_swapchain( ICoreWindow *window )
{
    struct uwp_window_interop *interop;
    ID3D11Device *device;
    IDXGIDevice *dxgi_device;
    IDXGIAdapter *adapter;
    IDXGIFactory2 *factory;
    IDXGISwapChain1 *swapchain;
    DXGI_SWAP_CHAIN_DESC1 desc = {0};
    ICoreWindow *returned;
    HWND returned_hwnd;
    static const GUID private_guid = {0x9b640f3a,0x9f99,0x40f3,{0x86,0x45,0x52,0x1d,0x27,0x4b,0xf1,0x6d}};
    ULONG_PTR private_value = 0;
    HWND hwnd;
    HRESULT hr;

    hr = ICoreWindow_QueryInterface( window, &uwp_core_window_interop_iid, (void **)&interop );
    ok( hr == S_OK, "CoreWindow interop returned %#lx.\n", hr );
    if (FAILED( hr )) return;
    hr = interop->lpVtbl->get_WindowHandle( interop, &hwnd );
    ok( hr == S_OK && IsWindow( hwnd ), "get_WindowHandle returned %#lx, hwnd %p.\n", hr, hwnd );
    observed_hwnd = hwnd;
    interop->lpVtbl->Release( interop );
    hr = D3D11CreateDevice( NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            NULL, 0, D3D11_SDK_VERSION, &device, NULL, NULL );
    if (FAILED( hr )) { skip( "No D3D11 device, hr %#lx.\n", hr ); return; }
    hr = ID3D11Device_QueryInterface( device, &IID_IDXGIDevice, (void **)&dxgi_device );
    ok( hr == S_OK, "IDXGIDevice returned %#lx.\n", hr );
    if (FAILED( hr )) goto release_device;
    hr = IDXGIDevice_GetAdapter( dxgi_device, &adapter );
    ok( hr == S_OK, "GetAdapter returned %#lx.\n", hr );
    if (FAILED( hr )) goto release_dxgi;
    hr = IDXGIAdapter_GetParent( adapter, &IID_IDXGIFactory2, (void **)&factory );
    ok( hr == S_OK, "IDXGIFactory2 returned %#lx.\n", hr );
    if (FAILED( hr )) goto release_adapter;
    hr = IDXGIFactory2_CreateSwapChainForCoreWindow( factory, (IUnknown *)device, NULL, &desc, NULL, &swapchain );
    ok( hr == DXGI_ERROR_INVALID_CALL, "NULL CoreWindow returned %#lx.\n", hr );
    hr = IDXGIFactory2_CreateSwapChainForCoreWindow( factory, (IUnknown *)device, (IUnknown *)device,
            &desc, NULL, &swapchain );
    ok( hr == DXGI_ERROR_INVALID_CALL, "Non-CoreWindow object returned %#lx.\n", hr );
    desc.Width = desc.Height = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    hr = IDXGIFactory2_CreateSwapChainForCoreWindow( factory, (IUnknown *)device, (IUnknown *)window,
            &desc, NULL, &swapchain );
    ok( hr == DXGI_ERROR_INVALID_CALL, "Non-flip CoreWindow swap effect returned %#lx.\n", hr );
    if (SUCCEEDED( hr )) IDXGISwapChain1_Release( swapchain );
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    hr = IDXGIFactory2_CreateSwapChainForCoreWindow( factory, (IUnknown *)device, (IUnknown *)window,
            &desc, NULL, &swapchain );
    ok( hr == S_OK, "CreateSwapChainForCoreWindow returned %#lx.\n", hr );
    if (SUCCEEDED( hr ))
    {
        DXGI_MODE_ROTATION rotation = DXGI_MODE_ROTATION_UNSPECIFIED;
        hr = IDXGISwapChain1_SetRotation( swapchain, DXGI_MODE_ROTATION_IDENTITY );
        ok( hr == S_OK, "SetRotation identity returned %#lx.\n", hr );
        hr = IDXGISwapChain1_GetRotation( swapchain, &rotation );
        ok( hr == S_OK && rotation == DXGI_MODE_ROTATION_IDENTITY, "GetRotation returned %#lx, %u.\n", hr, rotation );
        returned_hwnd = (HWND)0xdeadbeef;
        hr = IDXGISwapChain1_GetHwnd( swapchain, &returned_hwnd );
        ok( hr == DXGI_ERROR_INVALID_CALL && !returned_hwnd, "GetHwnd returned %#lx, %p.\n", hr, returned_hwnd );
        hr = IDXGISwapChain1_SetFullscreenState( swapchain, TRUE, NULL );
        ok( hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE, "SetFullscreenState returned %#lx.\n", hr );
        hr = IDXGISwapChain1_SetPrivateData( swapchain, &private_guid, sizeof(private_value), &private_value );
        ok( hr == S_OK, "SetPrivateData returned %#lx.\n", hr );
        hr = IDXGISwapChain1_GetCoreWindow( swapchain, &IID_ICoreWindow, (void **)&returned );
        ok( hr == S_OK && returned == window, "GetCoreWindow returned %#lx, %p vs %p.\n", hr, returned, window );
        if (SUCCEEDED( hr )) ICoreWindow_Release( returned );
        {
            ID2D1Factory1 *d2d_factory;
            ID2D1Device *d2d_device;
            ID2D1DeviceContext *context;
            IDXGIResource1 *resource;
            IDXGISurface2 *surface;
            ID2D1Bitmap1 *bitmap;
            D2D1_BITMAP_PROPERTIES1 properties = {{DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED},
                    96.0f, 96.0f, D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, NULL};
            hr = D2D1CreateFactory( D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory1, NULL, (void **)&d2d_factory );
            ok( hr == S_OK, "D2D1CreateFactory returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = ID2D1Factory1_CreateDevice( d2d_factory, dxgi_device, &d2d_device );
                ok( hr == S_OK, "CreateDevice returned %#lx.\n", hr );
                if (SUCCEEDED(hr))
                {
                    hr = ID2D1Device_CreateDeviceContext( d2d_device, D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &context );
                    ok( hr == S_OK, "CreateDeviceContext returned %#lx.\n", hr );
                    if (SUCCEEDED(hr))
                    {
                        hr = IDXGISwapChain1_GetBuffer( swapchain, 0, &IID_IDXGIResource1, (void **)&resource );
                        ok( hr == S_OK, "GetBuffer returned %#lx.\n", hr );
                        if (SUCCEEDED(hr))
                        {
                            hr = IDXGIResource1_CreateSubresourceSurface( resource, 0, &surface );
                            ok( hr == S_OK, "CreateSubresourceSurface returned %#lx.\n", hr );
                            if (SUCCEEDED(hr))
                            {
                                hr = ID2D1DeviceContext_CreateBitmapFromDxgiSurface( context, (IDXGISurface *)surface, &properties, &bitmap );
                                ok( hr == S_OK, "CreateBitmapFromDxgiSurface returned %#lx.\n", hr );
                                if (SUCCEEDED(hr)) ID2D1Bitmap1_Release( bitmap );
                                IDXGISurface2_Release( surface );
                            }
                            IDXGIResource1_Release( resource );
                        }
                        ID2D1DeviceContext_Release( context );
                    }
                    ID2D1Device_Release( d2d_device );
                }
                ID2D1Factory1_Release( d2d_factory );
            }
        }
        IDXGISwapChain1_Release( swapchain );
    }
    IDXGIFactory2_Release( factory );
release_adapter:
    IDXGIAdapter_Release( adapter );
release_dxgi:
    IDXGIDevice_Release( dxgi_device );
release_device:
    ID3D11Device_Release( device );
}
struct event_delegate;
struct event_delegate_vtbl
{
    HRESULT (WINAPI *QueryInterface)( struct event_delegate *, REFIID, void ** );
    ULONG (WINAPI *AddRef)( struct event_delegate * );
    ULONG (WINAPI *Release)( struct event_delegate * );
    HRESULT (WINAPI *Invoke)( struct event_delegate *, ICoreWindow *, IInspectable * );
};
struct event_delegate
{
    const struct event_delegate_vtbl *lpVtbl;
    const IID *iid;
    LONG ref;
    unsigned int kind;
};
static HRESULT WINAPI delegate_QueryInterface( struct event_delegate *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IAgileObject ) &&
        !IsEqualGUID( iid, iface->iid )) return E_NOINTERFACE;
    *out = iface;
    InterlockedIncrement( &iface->ref );
    return S_OK;
}
static ULONG WINAPI delegate_AddRef( struct event_delegate *iface ) { return InterlockedIncrement( &iface->ref ); }
static ULONG WINAPI delegate_Release( struct event_delegate *iface ) { return InterlockedDecrement( &iface->ref ); }
static HRESULT WINAPI delegate_Invoke( struct event_delegate *iface, ICoreWindow *sender, IInspectable *args )
{
    HRESULT hr;
    if (iface->kind != 7) ok( sender == observed_window, "Unexpected event sender %p.\n", sender );
    if (iface->kind == 1)
    {
        ICoreWindowEventArgs *event_args;
        hr = IInspectable_QueryInterface( args, &IID_ICoreWindowEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Closed arguments returned %#lx.\n", hr );
        if (SUCCEEDED( hr )) ICoreWindowEventArgs_Release( event_args );
        received_events |= 1;
    }
    else if (iface->kind == 2)
    {
        IKeyEventArgs *event_args;
        VirtualKey key;
        hr = IInspectable_QueryInterface( args, &IID_IKeyEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Key arguments returned %#lx.\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = IKeyEventArgs_get_VirtualKey( event_args, &key );
            ok( hr == S_OK, "get_VirtualKey returned %#lx.\n", hr );
            if (key == VK_UP) received_events |= 2;
            IKeyEventArgs_Release( event_args );
        }
    }
    else if (iface->kind == 3 || iface->kind == 10 || iface->kind == 11 || iface->kind == 12)
    {
        IPointerEventArgs *event_args;
        IPointerPoint *point;
        IPointerPointProperties *properties;
        IPointerDevice *device;
        PointerDeviceType device_type;
        boolean pressed;
        Point position;
        hr = IInspectable_QueryInterface( args, &IID_IPointerEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Pointer arguments returned %#lx.\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = IPointerEventArgs_get_CurrentPoint( event_args, &point );
            ok( hr == S_OK, "get_CurrentPoint returned %#lx.\n", hr );
            if (SUCCEEDED( hr ))
            {
                hr = IPointerPoint_get_Position( point, &position );
                ok( hr == S_OK, "get_Position returned %#lx.\n", hr );
                if (iface->kind == 3 || iface->kind == 11)
                {
                    hr = IPointerPoint_get_PointerDevice( point, &device );
                    ok( hr == S_OK, "get_PointerDevice returned %#lx.\n", hr );
                    if (SUCCEEDED( hr ))
                    {
                        hr = IPointerDevice_get_PointerDeviceType( device, &device_type );
                        ok( hr == S_OK && device_type == PointerDeviceType_Mouse, "Unexpected device type %#lx, %u.\n", hr, device_type );
                        IPointerDevice_Release( device );
                    }
                    hr = IPointerPoint_get_Properties( point, &properties );
                    ok( hr == S_OK, "get_Properties returned %#lx.\n", hr );
                    if (SUCCEEDED( hr ))
                    {
                        hr = IPointerPointProperties_get_IsLeftButtonPressed( properties, &pressed );
                        ok( hr == S_OK && pressed == (iface->kind == 3), "Unexpected left button %#lx, %u.\n", hr, pressed );
                        IPointerPointProperties_Release( properties );
                    }
                }
                if (iface->kind == 3 && position.X == 12 && position.Y == 34) received_events |= 4;
                else if (iface->kind == 10 && position.X == 12 && position.Y == 34) received_events |= 512;
                else if (iface->kind == 11 && position.X == 12 && position.Y == 34) received_events |= 1024;
                else if (iface->kind == 12) received_events |= 2048;
                IPointerPoint_Release( point );
            }
            IPointerEventArgs_Release( event_args );
        }
    }
    else if (iface->kind == 5)
    {
        ICharacterReceivedEventArgs *event_args;
        UINT32 key;
        CorePhysicalKeyStatus status;
        hr = IInspectable_QueryInterface(args, &IID_ICharacterReceivedEventArgs, (void **)&event_args);
        ok(hr == S_OK, "Character arguments returned %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = ICharacterReceivedEventArgs_get_KeyCode(event_args, &key);
            ok(hr == S_OK && key == '7', "Character key returned %#lx, %u.\n", hr, key);
            hr = ICharacterReceivedEventArgs_get_KeyStatus(event_args, &status);
            ok(hr == S_OK && status.RepeatCount == 1, "Character status returned %#lx, repeat %u.\n", hr, status.RepeatCount);
            if (key == '7') received_events |= 16;
            ICharacterReceivedEventArgs_Release(event_args);
        }
    }
    else if (iface->kind == 7)
    {
        IAcceleratorKeyEventArgs *event_args;
        CoreAcceleratorKeyEventType type;
        VirtualKey key;
        hr = IInspectable_QueryInterface(args, &IID_IAcceleratorKeyEventArgs, (void **)&event_args);
        ok(hr == S_OK, "Accelerator arguments returned %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IAcceleratorKeyEventArgs_get_EventType(event_args, &type);
            ok(hr == S_OK, "Accelerator event type returned %#lx.\n", hr);
            hr = IAcceleratorKeyEventArgs_get_VirtualKey(event_args, &key);
            ok(hr == S_OK, "Accelerator key returned %#lx.\n", hr);
            if (type == CoreAcceleratorKeyEventType_KeyDown && key == VK_UP) received_events |= 64;
            IAcceleratorKeyEventArgs_Release(event_args);
        }
    }
    else if (iface->kind == 6)
    {
        IKeyEventArgs *event_args;
        CorePhysicalKeyStatus status;
        hr = IInspectable_QueryInterface(args, &IID_IKeyEventArgs, (void **)&event_args);
        ok(hr == S_OK, "KeyUp arguments returned %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IKeyEventArgs_get_KeyStatus(event_args, &status);
            ok(hr == S_OK && status.IsKeyReleased, "KeyUp status returned %#lx, released %u.\n", hr, status.IsKeyReleased);
            if (status.IsKeyReleased) received_events |= 32;
            IKeyEventArgs_Release(event_args);
        }
    }
    else if (iface->kind == 8)
    {
        IWindowActivatedEventArgs *event_args;
        CoreWindowActivationState state;
        hr = IInspectable_QueryInterface( args, &IID_IWindowActivatedEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Activation arguments returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IWindowActivatedEventArgs_get_WindowActivationState( event_args, &state );
            ok( hr == S_OK, "Activation state returned %#lx.\n", hr );
            if (state == CoreWindowActivationState_PointerActivated) received_events |= 128;
            IWindowActivatedEventArgs_Release( event_args );
        }
    }
    else if (iface->kind == 9)
    {
        IVisibilityChangedEventArgs *event_args;
        boolean visible;
        hr = IInspectable_QueryInterface( args, &IID_IVisibilityChangedEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Visibility arguments returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IVisibilityChangedEventArgs_get_Visible( event_args, &visible );
            ok( hr == S_OK, "Visibility returned %#lx.\n", hr );
            if (visible) received_events |= 256;
            IVisibilityChangedEventArgs_Release( event_args );
        }
    }
    else
    {
        IWindowSizeChangedEventArgs *event_args;
        Size size;
        hr = IInspectable_QueryInterface( args, &IID_IWindowSizeChangedEventArgs, (void **)&event_args );
        ok( hr == S_OK, "Size arguments returned %#lx.\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = IWindowSizeChangedEventArgs_get_Size( event_args, &size );
            ok( hr == S_OK, "get_Size returned %#lx.\n", hr );
            if (size.Width == 320 && size.Height == 240) received_events |= 8;
            IWindowSizeChangedEventArgs_Release( event_args );
        }
    }
    return S_OK;
}
static const struct event_delegate_vtbl delegate_vtbl =
{
    delegate_QueryInterface, delegate_AddRef, delegate_Release, delegate_Invoke
};
static struct event_delegate window_handlers[] =
{
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_CoreWindowEventArgs, 1, 1},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_KeyEventArgs, 1, 2},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs, 1, 3},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs, 1, 4},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs, 1, 5},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_KeyEventArgs, 1, 6},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs, 1, 7},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_WindowActivatedEventArgs, 1, 8},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs, 1, 9},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs, 1, 10},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs, 1, 11},
    {&delegate_vtbl, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs, 1, 12},
};

static HRESULT WINAPI view_SetWindow( IFrameworkView *iface, ICoreWindow *window )
{
    Rect bounds;
    EventRegistrationToken token;
    HRESULT hr;
    record( 3 );
    if (fail_setwindow) return E_ACCESSDENIED;
    observed_window = window;
    {
        ICoreApplicationView *view;
        ICoreApplicationView2 *view2;
        ICoreDispatcher *dispatcher, *window_dispatcher;

        hr = ICoreApplication_GetCurrentView( active_application, &view );
        ok( hr == S_OK, "GetCurrentView returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = ICoreApplicationView_QueryInterface( view, &IID_ICoreApplicationView2, (void **)&view2 );
            ok( hr == S_OK, "ICoreApplicationView2 returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = ICoreApplicationView2_get_Dispatcher( view2, NULL );
                ok( hr == E_POINTER, "NULL dispatcher returned %#lx.\n", hr );
                hr = ICoreApplicationView2_get_Dispatcher( view2, &dispatcher );
                ok( hr == S_OK, "View dispatcher returned %#lx.\n", hr );
                if (SUCCEEDED(hr))
                {
                    hr = ICoreWindow_get_Dispatcher( window, &window_dispatcher );
                    ok( hr == S_OK && window_dispatcher == dispatcher,
                            "Dispatcher identity returned %#lx, %p vs %p.\n", hr, window_dispatcher, dispatcher );
                    if (SUCCEEDED(hr)) ICoreDispatcher_Release( window_dispatcher );
                    ICoreDispatcher_Release( dispatcher );
                }
                ICoreApplicationView2_Release( view2 );
            }
            ICoreApplicationView_Release( view );
        }
    }
    {
        IApplicationViewStatics2 *statics;
        IApplicationView *app_view, *again;
        IApplicationView2 *view2, *view2_again;
        boolean overlays;
        HSTRING name;
        WindowsCreateString( RuntimeClass_Windows_UI_ViewManagement_ApplicationView,
                ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_ApplicationView) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_IApplicationViewStatics2, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "ApplicationView factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IApplicationViewStatics2_GetForCurrentView( statics, &app_view );
            ok( hr == S_OK, "GetForCurrentView returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = IApplicationView_QueryInterface( app_view, &IID_IApplicationView2, (void **)&view2 );
                ok( hr == S_OK, "IApplicationView2 returned %#lx.\n", hr );
                if (SUCCEEDED(hr))
                {
                    Rect visible, client;
                    hr = IApplicationView2_get_VisibleBounds( view2, NULL );
                    ok( hr == E_POINTER, "NULL visible bounds returned %#lx.\n", hr );
                    hr = ICoreWindow_get_Bounds( window, &client );
                    ok( hr == S_OK, "CoreWindow bounds returned %#lx.\n", hr );
                    hr = IApplicationView2_get_VisibleBounds( view2, &visible );
                    ok( hr == S_OK && visible.X == client.X && visible.Y == client.Y &&
                            visible.Width == client.Width && visible.Height == client.Height,
                            "VisibleBounds returned %#lx, %g,%g %gx%g vs %g,%g %gx%g.\n", hr,
                            visible.X, visible.Y, visible.Width, visible.Height,
                            client.X, client.Y, client.Width, client.Height );
                    hr = IApplicationView2_put_SuppressSystemOverlays( view2, TRUE );
                    ok( hr == S_OK, "put_SuppressSystemOverlays returned %#lx.\n", hr );
                    hr = IApplicationView2_get_SuppressSystemOverlays( view2, &overlays );
                    ok( hr == S_OK && overlays, "get_SuppressSystemOverlays returned %#lx, %u.\n", hr, overlays );
                    hr = IApplicationViewStatics2_GetForCurrentView( statics, &again );
                    ok( hr == S_OK, "second GetForCurrentView returned %#lx.\n", hr );
                    if (SUCCEEDED(hr))
                    {
                        hr = IApplicationView_QueryInterface( again, &IID_IApplicationView2, (void **)&view2_again );
                        ok( hr == S_OK, "second IApplicationView2 returned %#lx.\n", hr );
                        if (SUCCEEDED(hr))
                        {
                            hr = IApplicationView2_get_SuppressSystemOverlays( view2_again, &overlays );
                            ok( hr == S_OK && overlays, "second get returned %#lx, %u.\n", hr, overlays );
                            IApplicationView2_Release( view2_again );
                        }
                        IApplicationView_Release( again );
                    }
                    hr = IApplicationView2_put_SuppressSystemOverlays( view2, FALSE );
                    ok( hr == S_OK, "reset overlays returned %#lx.\n", hr );
                    IApplicationView2_Release( view2 );
                }
                IApplicationView_Release( app_view );
            }
            IApplicationViewStatics2_Release( statics );
        }
    }
    {
        ISystemNavigationManagerStatics *statics;
        ISystemNavigationManager *manager;
        struct uwp_window_interop *interop;
        EventRegistrationToken back_token;
        HSTRING name;
        HWND hwnd;
        WindowsCreateString( RuntimeClass_Windows_UI_Core_SystemNavigationManager,
                ARRAY_SIZE(RuntimeClass_Windows_UI_Core_SystemNavigationManager) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_ISystemNavigationManagerStatics, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "SystemNavigationManager factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = ISystemNavigationManagerStatics_GetForCurrentView( statics, &manager );
            ok( hr == S_OK, "SystemNavigationManager GetForCurrentView returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = ISystemNavigationManager_add_BackRequested( manager, &back_handler, &back_token );
                ok( hr == S_OK && back_handler_refs == 2, "add_BackRequested %#lx, refs %ld.\n", hr, back_handler_refs );
                if (SUCCEEDED(hr))
                {
                    hr = ICoreWindow_QueryInterface( window, &uwp_core_window_interop_iid, (void **)&interop );
                    if (SUCCEEDED(hr))
                    {
                        interop->lpVtbl->get_WindowHandle( interop, &hwnd );
                        back_notifications = 0;
                        ok( SendMessageW(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_BROWSER_BACKWARD)), "Back was not handled.\n" );
                        ok( back_notifications == 1, "Received %u back notifications.\n", back_notifications );
                        interop->lpVtbl->Release( interop );
                    }
                    hr = ISystemNavigationManager_remove_BackRequested( manager, back_token );
                    ok( hr == S_OK && back_handler_refs == 1, "remove_BackRequested %#lx, refs %ld.\n", hr, back_handler_refs );
                }
                ISystemNavigationManager_Release( manager );
            }
            ISystemNavigationManagerStatics_Release( statics );
        }
    }
    {
        IMouseDeviceStatics *statics;
        IMouseDevice *mouse, *same;
        EventRegistrationToken mouse_token;
        HSTRING name;
        WindowsCreateString( RuntimeClass_Windows_Devices_Input_MouseDevice,
                ARRAY_SIZE(RuntimeClass_Windows_Devices_Input_MouseDevice) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_IMouseDeviceStatics, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "MouseDevice factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IMouseDeviceStatics_GetForCurrentView( statics, &mouse );
            ok( hr == S_OK, "MouseDevice GetForCurrentView returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = IMouseDeviceStatics_GetForCurrentView( statics, &same );
                ok( hr == S_OK && same == mouse, "Current mouse returned %#lx, %p.\n", hr, same );
                if (SUCCEEDED(hr)) IMouseDevice_Release( same );
                hr = IMouseDevice_add_MouseMoved( mouse, (ITypedEventHandler_MouseDevice_MouseEventArgs *)&window_handlers[2], &mouse_token );
                ok( hr == S_OK && window_handlers[2].ref == 2, "add_MouseMoved returned %#lx, refs %ld.\n", hr, window_handlers[2].ref );
                if (SUCCEEDED(hr))
                {
                    hr = IMouseDevice_remove_MouseMoved( mouse, mouse_token );
                    ok( hr == S_OK && window_handlers[2].ref == 1, "remove_MouseMoved returned %#lx, refs %ld.\n", hr, window_handlers[2].ref );
                }
                IMouseDevice_Release( mouse );
            }
            IMouseDeviceStatics_Release( statics );
        }
    }
    hr = ICoreWindow_add_Activated( window, (ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *)&window_handlers[7], &token );
    ok( hr == S_OK, "add_Activated returned %#lx.\n", hr );
    hr = ICoreWindow_add_VisibilityChanged( window, (ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *)&window_handlers[8], &token );
    ok( hr == S_OK, "add_VisibilityChanged returned %#lx.\n", hr );
    hr = ICoreWindow_add_PointerMoved( window, (ITypedEventHandler_CoreWindow_PointerEventArgs *)&window_handlers[9], &token );
    ok( hr == S_OK, "add_PointerMoved returned %#lx.\n", hr );
    hr = ICoreWindow_add_PointerReleased( window, (ITypedEventHandler_CoreWindow_PointerEventArgs *)&window_handlers[10], &token );
    ok( hr == S_OK, "add_PointerReleased returned %#lx.\n", hr );
    hr = ICoreWindow_add_PointerExited( window, (ITypedEventHandler_CoreWindow_PointerEventArgs *)&window_handlers[11], &token );
    ok( hr == S_OK, "add_PointerExited returned %#lx.\n", hr );
    {
        IAgileReference *reference = NULL;
        HANDLE thread;
        DWORD index;
        hr = RoGetAgileReference( AGILEREFERENCE_DEFAULT, &IID_ICoreWindow, (IUnknown *)window, &reference );
        ok( hr == S_OK, "CoreWindow agile reference returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            thread = CreateThread( NULL, 0, resolve_core_window_thread, reference, 0, NULL );
            ok( !!thread, "CreateThread failed, error %lu.\n", GetLastError() );
            if (thread)
            {
                hr = CoWaitForMultipleHandles(0, INFINITE, 1, &thread, &index);
                ok(hr == S_OK, "Waiting for cross-apartment resolution returned %#lx.\n", hr);
                CloseHandle(thread);
            }
            IAgileReference_Release( reference );
        }
    }
    {
        IDisplayInformationStatics *statics;
        IDisplayInformation *display, *same;
        IDisplayInformation2 *display2;
        IDisplayInformation4 *display4;
        IWeakReferenceSource *weak_source;
        IWeakReference *weak;
        IInspectable *resolved;
        static const IID weak_source_iid = {0x00000038,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
        struct uwp_window_interop *interop;
        DisplayOrientations orientation;
        EventRegistrationToken display_token;
        FLOAT dpi;
        DOUBLE scale;
        HSTRING name;
        HWND hwnd;
        WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                ARRAY_SIZE(RuntimeClass_Windows_Graphics_Display_DisplayInformation) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_IDisplayInformationStatics, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "DisplayInformation factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IDisplayInformationStatics_GetForCurrentView( statics, &display );
            ok( hr == S_OK, "GetForCurrentView returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = IDisplayInformationStatics_GetForCurrentView( statics, &same );
                ok( hr == S_OK && same == display, "Current display returned %#lx, %p.\n", hr, same );
                if (SUCCEEDED(hr)) IDisplayInformation_Release( same );
                hr = IDisplayInformation_QueryInterface(display, &weak_source_iid, (void **)&weak_source);
                ok(hr == S_OK, "Display weak reference source returned %#lx.\n", hr);
                if (SUCCEEDED(hr))
                {
                    hr = IWeakReferenceSource_GetWeakReference(weak_source, &weak);
                    ok(hr == S_OK, "GetWeakReference returned %#lx.\n", hr);
                    if (SUCCEEDED(hr))
                    {
                        resolved = NULL;
                        hr = IWeakReference_Resolve(weak, &IID_IDisplayInformation, &resolved);
                        ok(hr == S_OK && resolved == (IInspectable *)display, "Resolve returned %#lx, %p.\n", hr, resolved);
                        if (resolved) IInspectable_Release(resolved);
                        IWeakReference_Release(weak);
                    }
                    IWeakReferenceSource_Release(weak_source);
                }
                hr = IDisplayInformation_get_LogicalDpi( display, &dpi );
                ok( hr == S_OK && dpi > 0, "LogicalDpi returned %#lx, %g.\n", hr, dpi );
                hr = IDisplayInformation_QueryInterface( display, &IID_IDisplayInformation2, (void **)&display2 );
                ok( hr == S_OK, "IDisplayInformation2 returned %#lx.\n", hr );
                if (SUCCEEDED(hr))
                {
                    hr = IDisplayInformation2_QueryInterface( display2, &IID_IDisplayInformation, (void **)&same );
                    ok( hr == S_OK && same == display, "Display identity returned %#lx, %p vs %p.\n", hr, same, display );
                    if (SUCCEEDED(hr)) IDisplayInformation_Release( same );
                    hr = IDisplayInformation2_get_RawPixelsPerViewPixel( display2, NULL );
                    ok( hr == E_POINTER, "NULL scale returned %#lx.\n", hr );
                    scale = 0;
                    hr = IDisplayInformation2_get_RawPixelsPerViewPixel( display2, &scale );
                    ok( hr == S_OK && scale > 0 && scale == dpi / 96.0,
                            "RawPixelsPerViewPixel returned %#lx, %g at %g DPI.\n", hr, scale, dpi );
                    IDisplayInformation2_Release( display2 );
                }
                hr = IDisplayInformation_QueryInterface( display, &IID_IDisplayInformation4, (void **)&display4 );
                ok( hr == S_OK, "IDisplayInformation4 returned %#lx.\n", hr );
                if (SUCCEEDED(hr))
                {
                    MONITORINFOEXW monitor = {.cbSize = sizeof(monitor)};
                    DEVMODEW mode = {.dmSize = sizeof(mode)};
                    DPI_AWARENESS_CONTEXT previous;
                    UINT32 width = 0, height = 0;
                    hr = IDisplayInformation4_QueryInterface( display4, &IID_IDisplayInformation, (void **)&same );
                    ok( hr == S_OK && same == display, "Display4 identity returned %#lx, %p.\n", hr, same );
                    if (SUCCEEDED(hr)) IDisplayInformation_Release( same );
                    hr = IDisplayInformation4_get_ScreenWidthInRawPixels( display4, NULL );
                    ok( hr == E_POINTER, "NULL width returned %#lx.\n", hr );
                    hr = IDisplayInformation4_get_ScreenHeightInRawPixels( display4, NULL );
                    ok( hr == E_POINTER, "NULL height returned %#lx.\n", hr );
                    hr = IDisplayInformation4_get_ScreenWidthInRawPixels( display4, &width );
                    ok( hr == S_OK && width, "Screen width returned %#lx, %u.\n", hr, width );
                    hr = IDisplayInformation4_get_ScreenHeightInRawPixels( display4, &height );
                    ok( hr == S_OK && height, "Screen height returned %#lx, %u.\n", hr, height );
                    hr = ICoreWindow_QueryInterface( window, &uwp_core_window_interop_iid, (void **)&interop );
                    ok( hr == S_OK, "Window interop returned %#lx.\n", hr );
                    if (SUCCEEDED(hr))
                    {
                        interop->lpVtbl->get_WindowHandle( interop, &hwnd );
                        interop->lpVtbl->Release( interop );
                        ok( GetMonitorInfoW( MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST ),
                                (MONITORINFO *)&monitor ), "GetMonitorInfoW failed, error %lu.\n", GetLastError() );
                        ok( EnumDisplaySettingsW( monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode ),
                                "EnumDisplaySettingsW failed, error %lu.\n", GetLastError() );
                        ok( width == mode.dmPelsWidth && height == mode.dmPelsHeight,
                                "Screen size %ux%u differs from display mode %lux%lu.\n", width, height,
                                mode.dmPelsWidth, mode.dmPelsHeight );
                        previous = SetThreadDpiAwarenessContext( DPI_AWARENESS_CONTEXT_UNAWARE );
                        ok( !!previous, "SetThreadDpiAwarenessContext failed, error %lu.\n", GetLastError() );
                        if (previous)
                        {
                            hr = IDisplayInformation4_get_ScreenWidthInRawPixels( display4, &width );
                            ok( hr == S_OK && width == mode.dmPelsWidth,
                                    "DPI-unaware width returned %#lx, %u.\n", hr, width );
                            hr = IDisplayInformation4_get_ScreenHeightInRawPixels( display4, &height );
                            ok( hr == S_OK && height == mode.dmPelsHeight,
                                    "DPI-unaware height returned %#lx, %u.\n", hr, height );
                            SetThreadDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE );
                            hr = IDisplayInformation4_get_ScreenWidthInRawPixels( display4, &width );
                            ok( hr == S_OK && width == mode.dmPelsWidth,
                                    "DPI-aware width returned %#lx, %u.\n", hr, width );
                            hr = IDisplayInformation4_get_ScreenHeightInRawPixels( display4, &height );
                            ok( hr == S_OK && height == mode.dmPelsHeight,
                                    "DPI-aware height returned %#lx, %u.\n", hr, height );
                            SetThreadDpiAwarenessContext( previous );
                        }
                    }
                    IDisplayInformation4_Release( display4 );
                }
                hr = IDisplayInformation_get_RawDpiX( display, &dpi );
                ok( hr == S_OK && dpi > 0, "RawDpiX returned %#lx, %g.\n", hr, dpi );
                hr = IDisplayInformation_get_RawDpiY( display, &dpi );
                ok( hr == S_OK && dpi > 0, "RawDpiY returned %#lx, %g.\n", hr, dpi );
                hr = IDisplayInformation_get_CurrentOrientation( display, &orientation );
                ok( hr == S_OK && orientation, "CurrentOrientation returned %#lx, %u.\n", hr, orientation );
                hr = IDisplayInformation_add_OrientationChanged( display, &display_handler, &display_token );
                ok( hr == S_OK && display_handler_refs == 2, "add_OrientationChanged %#lx, refs %ld.\n", hr, display_handler_refs );
                if (SUCCEEDED(hr))
                {
                    hr = ICoreWindow_QueryInterface( window, &uwp_core_window_interop_iid, (void **)&interop );
                    if (SUCCEEDED(hr))
                    {
                        interop->lpVtbl->get_WindowHandle( interop, &hwnd );
                        display_notifications = 0;
                        SendMessageW( hwnd, WM_DISPLAYCHANGE, 0, 0 );
                        ok( !display_notifications, "Received %u orientation notifications without an orientation change.\n", display_notifications );
                        interop->lpVtbl->Release( interop );
                    }
                    hr = IDisplayInformation_remove_OrientationChanged( display, display_token );
                    ok( hr == S_OK && display_handler_refs == 1, "remove_OrientationChanged %#lx, refs %ld.\n", hr, display_handler_refs );
                }
                IDisplayInformation_Release( display );
            }
            IDisplayInformationStatics_Release( statics );
        }
    }
    {
        IPointerVisualizationSettingsStatics *statics;
        IPointerVisualizationSettings *settings, *same;
        boolean value;
        HSTRING name;
        WindowsCreateString( RuntimeClass_Windows_UI_Input_PointerVisualizationSettings,
                ARRAY_SIZE(RuntimeClass_Windows_UI_Input_PointerVisualizationSettings) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_IPointerVisualizationSettingsStatics, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "PointerVisualizationSettings factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = IPointerVisualizationSettingsStatics_GetForCurrentView( statics, &settings );
            ok( hr == S_OK, "GetForCurrentView returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = IPointerVisualizationSettings_put_IsContactFeedbackEnabled( settings, FALSE );
                ok( hr == S_OK, "Setting contact feedback returned %#lx.\n", hr );
                hr = IPointerVisualizationSettingsStatics_GetForCurrentView( statics, &same );
                ok( hr == S_OK && same == settings, "Current view returned %#lx, %p.\n", hr, same );
                if (SUCCEEDED(hr)) IPointerVisualizationSettings_Release( same );
                hr = IPointerVisualizationSettings_get_IsContactFeedbackEnabled( settings, &value );
                ok( hr == S_OK && !value, "Contact feedback returned %#lx, %u.\n", hr, value );
                IPointerVisualizationSettings_Release( settings );
            }
            IPointerVisualizationSettingsStatics_Release( statics );
        }
    }
    {
        ICoreCursor *cursor = NULL, *returned = NULL;
        ICoreCursorFactory *factory;
        HSTRING name;
        WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreCursor,
                ARRAY_SIZE(RuntimeClass_Windows_UI_Core_CoreCursor) - 1, &name );
        hr = RoGetActivationFactory( name, &IID_ICoreCursorFactory, (void **)&factory );
        WindowsDeleteString( name );
        if (SUCCEEDED(hr))
        {
            hr = ICoreCursorFactory_CreateCursor( factory, CoreCursorType_Cross, 0, &cursor );
            if (SUCCEEDED(hr))
            {
                hr = ICoreWindow_put_PointerCursor( window, cursor );
                ok( hr == S_OK, "put_PointerCursor returned %#lx.\n", hr );
                hr = ICoreWindow_get_PointerCursor( window, &returned );
                ok( hr == S_OK && returned == cursor, "get_PointerCursor returned %#lx, %p.\n", hr, returned );
                if (returned) ICoreCursor_Release( returned );
                hr = ICoreWindow_put_PointerCursor( window, NULL );
                ok( hr == S_OK, "Hiding cursor returned %#lx.\n", hr );
                ICoreCursor_Release( cursor );
            }
            ICoreCursorFactory_Release( factory );
        }
    }
    hr = ICoreWindow_add_Closed( window, (ITypedEventHandler_CoreWindow_CoreWindowEventArgs *)&window_handlers[0], &token );
    ok( hr == S_OK, "add_Closed returned %#lx.\n", hr );
    hr = ICoreWindow_add_KeyDown( window, (ITypedEventHandler_CoreWindow_KeyEventArgs *)&window_handlers[1], &token );
    ok( hr == S_OK, "add_KeyDown returned %#lx.\n", hr );
    hr = ICoreWindow_add_PointerPressed( window, (ITypedEventHandler_CoreWindow_PointerEventArgs *)&window_handlers[2], &token );
    ok( hr == S_OK, "add_PointerPressed returned %#lx.\n", hr );
    hr = ICoreWindow_add_SizeChanged( window, (ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *)&window_handlers[3], &token );
    ok( hr == S_OK, "add_SizeChanged returned %#lx.\n", hr );
    hr = ICoreWindow_add_CharacterReceived(window, (ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *)&window_handlers[4], &token);
    ok(hr == S_OK, "add_CharacterReceived returned %#lx.\n", hr);
    hr = ICoreWindow_add_KeyUp(window, (ITypedEventHandler_CoreWindow_KeyEventArgs *)&window_handlers[5], &token);
    ok(hr == S_OK, "add_KeyUp returned %#lx.\n", hr);
    hr = ICoreWindow_get_Bounds( window, &bounds );
    ok( hr == S_OK && bounds.Width > 0 && bounds.Height > 0, "Bounds returned %#lx (%g x %g).\n", hr, bounds.Width, bounds.Height );
    test_core_swapchain( window );
    return S_OK;
}
static HRESULT WINAPI view_Load( IFrameworkView *iface, HSTRING entry_point ) { record( 4 ); return S_OK; }
static LONG dispatched_refs = 1;
static unsigned int dispatched_count;
static HRESULT WINAPI dispatched_query(IDispatchedHandler *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IDispatchedHandler)) return E_NOINTERFACE;
    *out = iface; IDispatchedHandler_AddRef(iface); return S_OK;
}
static ULONG WINAPI dispatched_addref(IDispatchedHandler *iface) { return InterlockedIncrement(&dispatched_refs); }
static ULONG WINAPI dispatched_release(IDispatchedHandler *iface) { return InterlockedDecrement(&dispatched_refs); }
static HRESULT WINAPI dispatched_invoke(IDispatchedHandler *iface) { ++dispatched_count; return S_OK; }
static const IDispatchedHandlerVtbl dispatched_vtbl = {dispatched_query, dispatched_addref, dispatched_release, dispatched_invoke};
static IDispatchedHandler dispatched = {&dispatched_vtbl};
static void test_dispatcher_async(ICoreDispatcher *dispatcher)
{
    IAsyncAction *action = NULL;
    IAsyncInfo *info = NULL;
    AsyncStatus status;
    HRESULT hr;
    dispatched_count = 0;
    hr = ICoreDispatcher_RunAsync(dispatcher, CoreDispatcherPriority_Normal, &dispatched, &action);
    ok(hr == S_OK && action, "RunAsync returned %#lx, %p.\n", hr, action);
    if (FAILED(hr)) return;
    hr = IAsyncAction_QueryInterface(action, &IID_IAsyncInfo, (void **)&info);
    ok(hr == S_OK, "IAsyncInfo returned %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IAsyncInfo_get_Status(info, &status);
        ok(hr == S_OK && status == Started && !dispatched_count, "Before dispatch: %#lx, status %u, calls %u.\n", hr, status, dispatched_count);
        hr = ICoreDispatcher_ProcessEvents(dispatcher, CoreProcessEventsOption_ProcessAllIfPresent);
        ok(hr == S_OK && dispatched_count == 1, "Dispatch returned %#lx, calls %u.\n", hr, dispatched_count);
        hr = IAsyncInfo_get_Status(info, &status);
        ok(hr == S_OK && status == Completed, "After dispatch: %#lx, status %u.\n", hr, status);
        hr = IAsyncAction_GetResults(action);
        ok(hr == S_OK, "GetResults returned %#lx.\n", hr);
        IAsyncInfo_Release(info);
    }
    IAsyncAction_Release(action);
    action = NULL;
    hr = ICoreDispatcher_RunAsync(dispatcher, CoreDispatcherPriority_Normal, &dispatched, &action);
    ok(hr == S_OK && action, "Second RunAsync returned %#lx, %p.\n", hr, action);
    if (SUCCEEDED(hr))
    {
        hr = IAsyncAction_QueryInterface(action, &IID_IAsyncInfo, (void **)&info);
        ok(hr == S_OK, "IAsyncInfo returned %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            IAsyncInfo_Cancel(info);
            ICoreDispatcher_ProcessEvents(dispatcher, CoreProcessEventsOption_ProcessAllIfPresent);
            IAsyncInfo_get_Status(info, &status);
            ok(status == Canceled && dispatched_count == 1, "Canceled status %u, calls %u.\n", status, dispatched_count);
            IAsyncInfo_Release(info);
        }
        IAsyncAction_Release(action);
    }
}
static HRESULT WINAPI view_Run( IFrameworkView *iface )
{
    ICoreDispatcher *dispatcher;
    ICoreAcceleratorKeys *accelerators = NULL;
    EventRegistrationToken accelerator_token;
    boolean access;
    HRESULT hr;
    record( 6 );
    retained_window = observed_window;
    ICoreWindow_AddRef( retained_window );
    hr = ICoreWindow_get_Dispatcher( observed_window, &dispatcher );
    ok( hr == S_OK, "get_Dispatcher returned %#lx.\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = ICoreDispatcher_get_HasThreadAccess( dispatcher, &access );
        ok( hr == S_OK && access, "get_HasThreadAccess returned %#lx, %u.\n", hr, access );
        test_dispatcher_async(dispatcher);
        hr = ICoreDispatcher_QueryInterface(dispatcher, &IID_ICoreAcceleratorKeys, (void **)&accelerators);
        ok(hr == S_OK, "ICoreAcceleratorKeys returned %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = ICoreAcceleratorKeys_add_AcceleratorKeyActivated(accelerators,
                    (ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *)&window_handlers[6], &accelerator_token);
            ok(hr == S_OK, "add_AcceleratorKeyActivated returned %#lx.\n", hr);
        }
        received_events = 0;
        PostMessageW( observed_hwnd, WM_KEYDOWN, VK_UP, 1 );
        PostMessageW( observed_hwnd, WM_CHAR, '7', 1 );
        PostMessageW( observed_hwnd, WM_KEYUP, VK_UP, 0xc0000001 );
        PostMessageW( observed_hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 12, 34 ) );
        PostMessageW( observed_hwnd, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 12, 34 ) );
        PostMessageW( observed_hwnd, WM_LBUTTONUP, 0, MAKELPARAM( 12, 34 ) );
        PostMessageW( observed_hwnd, WM_MOUSELEAVE, 0, 0 );
        PostMessageW( observed_hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM( 320, 240 ) );
        PostMessageW( observed_hwnd, WM_ACTIVATE, WA_CLICKACTIVE, 0 );
        PostMessageW( observed_hwnd, WM_SHOWWINDOW, TRUE, 0 );
        if (application_exit)
        {
            hr = ICoreApplicationExit_Exit(application_exit);
            ok(hr == S_OK, "CoreApplication.Exit returned %#lx.\n", hr);
        }
        else PostMessageW( observed_hwnd, WM_CLOSE, 0, 0 );
        hr = ICoreDispatcher_ProcessEvents( dispatcher, CoreProcessEventsOption_ProcessAllIfPresent );
        ok( hr == S_OK, "ProcessEvents returned %#lx.\n", hr );
        ok( received_events == 4095, "Expected all window events, got %#x.\n", received_events );
        {
            MSG msg;
            BOOL quit = PeekMessageW( &msg, NULL, WM_QUIT, WM_QUIT, PM_NOREMOVE );
            ok( quit, "Closing the CoreWindow did not post WM_QUIT.\n" );
            if (quit)
            {
                hr = ICoreDispatcher_ProcessEvents( dispatcher, CoreProcessEventsOption_ProcessUntilQuit );
                ok( hr == S_OK, "ProcessUntilQuit returned %#lx.\n", hr );
                PeekMessageW( &msg, NULL, WM_QUIT, WM_QUIT, PM_REMOVE );
            }
        }
        if (accelerators) { ICoreAcceleratorKeys_remove_AcceleratorKeyActivated(accelerators, accelerator_token); ICoreAcceleratorKeys_Release(accelerators); }
        ICoreDispatcher_Release( dispatcher );
    }
    return S_OK;
}
static HRESULT WINAPI view_Uninitialize( IFrameworkView *iface ) { record( 7 ); return S_OK; }
static const IFrameworkViewVtbl view_vtbl =
{
    view_QueryInterface, view_AddRef, view_Release, view_GetIids, view_GetRuntimeClassName,
    view_GetTrustLevel, view_Initialize, view_SetWindow, view_Load, view_Run, view_Uninitialize
};

static HRESULT WINAPI handler_QueryInterface( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ITypedEventHandler_CoreApplicationView_IActivatedEventArgs ))
    {
        *out = iface;
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI handler_AddRef( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface ) { return InterlockedIncrement( &handler_refs ); }
static ULONG WINAPI handler_Release( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface ) { return InterlockedDecrement( &handler_refs ); }
static HRESULT WINAPI handler_Invoke( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface,
        ICoreApplicationView *sender, IActivatedEventArgs *args )
{
    ICoreWindowStatic *statics;
    ILaunchActivatedEventArgs *launch;
    ISplashScreen *splash = NULL;
    IActivatedEventArgsWithUser *with_user = NULL;
    IPrelaunchActivatedEventArgs *prelaunch = NULL;
    ICoreWindow *window;
    ActivationKind kind;
    HSTRING class_name;
    HRESULT hr;
    record( 5 );
    hr = IActivatedEventArgs_get_Kind( args, &kind );
    ok( hr == S_OK && kind == ActivationKind_Launch, "get_Kind returned %#lx, %d.\n", hr, kind );
    hr = IActivatedEventArgs_get_SplashScreen( args, &splash );
    ok( hr == S_OK && splash, "get_SplashScreen returned %#lx, %p.\n", hr, splash );
    if (splash) ISplashScreen_Release(splash);
    hr = IActivatedEventArgs_QueryInterface(args, &IID_IActivatedEventArgsWithUser, (void **)&with_user);
    ok(hr == S_OK && with_user, "IActivatedEventArgsWithUser returned %#lx, %p.\n", hr, with_user);
    if (with_user)
    {
        __x_ABI_CWindows_CSystem_CIUser *user = NULL;
        hr = IActivatedEventArgsWithUser_get_User(with_user, &user);
        ok(hr == S_OK && user, "get_User returned %#lx, %p.\n", hr, user);
        if (user) __x_ABI_CWindows_CSystem_CIUser_Release(user);
        IActivatedEventArgsWithUser_Release(with_user);
    }
    hr = IActivatedEventArgs_QueryInterface(args, &IID_IPrelaunchActivatedEventArgs, (void **)&prelaunch);
    ok(hr == S_OK && prelaunch, "IPrelaunchActivatedEventArgs returned %#lx, %p.\n", hr, prelaunch);
    if (prelaunch)
    {
        boolean value = TRUE;
        hr = IPrelaunchActivatedEventArgs_get_PrelaunchActivated(prelaunch, &value);
        ok(hr == S_OK && !value, "get_PrelaunchActivated returned %#lx, %d.\n", hr, value);
        IPrelaunchActivatedEventArgs_Release(prelaunch);
    }
    hr = IActivatedEventArgs_QueryInterface( args, &IID_ILaunchActivatedEventArgs, (void **)&launch );
    ok( hr == S_OK, "ILaunchActivatedEventArgs returned %#lx.\n", hr );
    if (SUCCEEDED( hr ))
    {
        HSTRING arguments;
        hr = ILaunchActivatedEventArgs_get_Arguments( launch, &arguments );
        ok( hr == S_OK, "get_Arguments returned %#lx.\n", hr );
        if (SUCCEEDED( hr )) WindowsDeleteString( arguments );
        ILaunchActivatedEventArgs_Release( launch );
    }
    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
            ARRAY_SIZE(RuntimeClass_Windows_UI_Core_CoreWindow) - 1, &class_name );
    ok( hr == S_OK, "WindowsCreateString returned %#lx.\n", hr );
    hr = RoGetActivationFactory( class_name, &IID_ICoreWindowStatic, (void **)&statics );
    WindowsDeleteString( class_name );
    ok( hr == S_OK, "CoreWindow factory returned %#lx.\n", hr );
    if (FAILED( hr )) return hr;
    hr = ICoreWindowStatic_GetForCurrentThread( statics, &window );
    ok( hr == S_OK && window == observed_window, "GetForCurrentThread returned %#lx, %p vs %p.\n", hr, window, observed_window );
    if (window) ICoreWindow_Release( window );
    ICoreWindowStatic_Release( statics );
    return hr;
}
static const ITypedEventHandler_CoreApplicationView_IActivatedEventArgsVtbl handler_vtbl =
{
    handler_QueryInterface, handler_AddRef, handler_Release, handler_Invoke
};

static DWORD WINAPI release_window_thread( void *arg )
{
    ICoreWindow_Release( arg );
    return 0;
}

START_TEST(core)
{
    static const unsigned int complete[] = {1,2,3,4,5,6,7};
    static const unsigned int failed[] = {1,2,3,7};
    ICoreApplication *application;
    HSTRING name;
    unsigned int i;
    HRESULT hr;

    if (strcmp( winetest_platform, "wine" )) { win_skip( "Requires a Wine UWP process.\n" ); return; }
    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize returned %#lx.\n", hr );
    hr = WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
            ARRAY_SIZE(RuntimeClass_Windows_ApplicationModel_Core_CoreApplication) - 1, &name );
    ok( hr == S_OK, "WindowsCreateString returned %#lx.\n", hr );
    hr = RoGetActivationFactory( name, &IID_ICoreApplication, (void **)&application );
    WindowsDeleteString( name );
    ok( hr == S_OK, "CoreApplication factory returned %#lx.\n", hr );
    if (FAILED( hr )) { RoUninitialize(); return; }

    {
        WCHAR aumid[512], *id;
        UINT32 length = ARRAY_SIZE(aumid);
        LONG error = GetCurrentApplicationUserModelId( &length, aumid );
        HSTRING app_id = NULL;

        hr = ICoreApplication_get_Id( application, &app_id );
        if (!error && (id = wcschr( aumid, '!' )))
        {
            ok( hr == S_OK, "get_Id returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
                ok( !wcscmp( WindowsGetStringRawBuffer( app_id, NULL ), id + 1 ), "unexpected application ID.\n" );
        }
        else ok( FAILED(hr), "get_Id unexpectedly returned %#lx.\n", hr );
        WindowsDeleteString( app_id );
    }

    {
        ICoreCursorFactory *factory = NULL;
        ICoreCursor *cursor = NULL;
        CoreCursorType type;
        UINT32 id;
        hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreCursor,
                ARRAY_SIZE(RuntimeClass_Windows_UI_Core_CoreCursor) - 1, &name );
        ok( hr == S_OK, "WindowsCreateString returned %#lx.\n", hr );
        hr = RoGetActivationFactory( name, &IID_ICoreCursorFactory, (void **)&factory );
        WindowsDeleteString( name );
        ok( hr == S_OK, "CoreCursor factory returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            hr = ICoreCursorFactory_CreateCursor( factory, CoreCursorType_Arrow, 0, &cursor );
            ok( hr == S_OK, "CreateCursor returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                hr = ICoreCursor_get_Type( cursor, &type );
                ok( hr == S_OK && type == CoreCursorType_Arrow, "Cursor type %#lx, %u.\n", hr, type );
                hr = ICoreCursor_get_Id( cursor, &id );
                ok( hr == S_OK && !id, "Cursor id %#lx, %u.\n", hr, id );
                ICoreCursor_Release( cursor );
            }
            ICoreCursorFactory_Release( factory );
        }
    }

    {
        EventRegistrationToken suspend, resume;
        hr = ICoreApplication_add_Suspending( application, (IEventHandler_SuspendingEventArgs *)&handler, &suspend );
        ok( hr == S_OK, "add_Suspending returned %#lx.\n", hr );
        if (SUCCEEDED(hr))
        {
            ok( handler_refs == 2, "Suspending handler refcount %ld.\n", handler_refs );
            hr = ICoreApplication_add_Resuming( application, (IEventHandler_IInspectable *)&handler, &resume );
            ok( hr == S_OK, "add_Resuming returned %#lx.\n", hr );
            if (SUCCEEDED(hr))
            {
                ok( suspend.value != resume.value, "Event tokens are identical.\n" );
                ok( handler_refs == 3, "Lifecycle handler refcount %ld.\n", handler_refs );
                hr = ICoreApplication_remove_Resuming( application, resume );
                ok( hr == S_OK && handler_refs == 2, "remove_Resuming returned %#lx, refs %ld.\n", hr, handler_refs );
            }
            hr = ICoreApplication_remove_Suspending( application, suspend );
            ok( hr == S_OK && handler_refs == 1, "remove_Suspending returned %#lx, refs %ld.\n", hr, handler_refs );
        }
    }

    hr = ICoreApplication_QueryInterface(application, &IID_ICoreApplicationExit, (void **)&application_exit);
    ok(hr == S_OK, "ICoreApplicationExit returned %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        EventRegistrationToken removed;
        IUnknown *first, *second;
        ICoreApplication_QueryInterface(application, &IID_IUnknown, (void **)&first);
        ICoreApplicationExit_QueryInterface(application_exit, &IID_IUnknown, (void **)&second);
        ok(first == second, "CoreApplication interfaces have different identities.\n");
        IUnknown_Release(first);
        IUnknown_Release(second);
        hr = ICoreApplicationExit_add_Exiting(application_exit, &exiting_handler, &removed);
        ok(hr == S_OK && exiting_refs == 2, "add_Exiting returned %#lx, refs %ld.\n", hr, exiting_refs);
        hr = ICoreApplicationExit_add_Exiting(application_exit, &exiting_handler, &exiting_token);
        ok(hr == S_OK && exiting_refs == 3, "Second add_Exiting returned %#lx, refs %ld.\n", hr, exiting_refs);
        ok(removed.value != exiting_token.value, "Exiting tokens are identical.\n");
        hr = ICoreApplicationExit_remove_Exiting(application_exit, removed);
        ok(hr == S_OK && exiting_refs == 2, "remove_Exiting returned %#lx, refs %ld.\n", hr, exiting_refs);
    }

    active_application = application;
    sequence_count = 0;
    fail_setwindow = TRUE;
    hr = ICoreApplication_Run( application, &source );
    ok( hr == E_ACCESSDENIED, "Run failed callback returned %#lx.\n", hr );
    ok( sequence_count == ARRAY_SIZE(failed), "Failure sequence length %u.\n", sequence_count );
    for (i = 0; i < sequence_count && i < ARRAY_SIZE(failed); ++i)
        ok( sequence[i] == failed[i], "Failure event %u was %u.\n", i, sequence[i] );

    ok(!exiting_calls, "Failed initialization delivered Exiting.\n");
    sequence_count = 0;
    fail_setwindow = FALSE;
    hr = ICoreApplication_Run( application, &source );
    ok( hr == S_OK, "Run returned %#lx.\n", hr );
    ok( sequence_count == ARRAY_SIZE(complete), "Sequence length %u.\n", sequence_count );
    {
        ICoreApplicationView *current;
        ICoreWindowStatic *statics;
        ICoreWindow *window = (void *)0xdeadbeef;
        HANDLE thread;
        hr = ICoreApplication_GetCurrentView( application, &current );
        ok( hr == E_ILLEGAL_METHOD_CALL, "GetCurrentView after Run returned %#lx.\n", hr );
        hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                ARRAY_SIZE(RuntimeClass_Windows_UI_Core_CoreWindow) - 1, &name );
        ok( hr == S_OK, "WindowsCreateString returned %#lx.\n", hr );
        hr = RoGetActivationFactory( name, &IID_ICoreWindowStatic, (void **)&statics );
        WindowsDeleteString( name );
        ok( hr == S_OK, "CoreWindow factory returned %#lx.\n", hr );
        if (SUCCEEDED( hr ))
        {
            hr = ICoreWindowStatic_GetForCurrentThread( statics, &window );
            ok( hr == S_OK && !window, "Window remained attached after Run: %#lx, %p.\n", hr, window );
            ICoreWindowStatic_Release( statics );
        }
        thread = CreateThread( NULL, 0, release_window_thread, retained_window, 0, NULL );
        ok( !!thread, "CreateThread failed, error %lu.\n", GetLastError() );
        if (thread) { WaitForSingleObject( thread, INFINITE ); CloseHandle( thread ); }
        else ICoreWindow_Release( retained_window );
    }
    for (i = 0; i < sequence_count && i < ARRAY_SIZE(complete); ++i)
        ok( sequence[i] == complete[i], "Event %u was %u.\n", i, sequence[i] );
    ok( source_refs == 1 && view_refs == 1 && handler_refs == 1,
            "Unexpected refs source %ld, view %ld, handler %ld.\n", source_refs, view_refs, handler_refs );
    for (i = 0; i < ARRAY_SIZE(window_handlers); ++i)
        ok( window_handlers[i].ref == 1, "Handler %u refcount %ld.\n", i, window_handlers[i].ref );
    if (application_exit)
    {
        ok(exiting_calls == 1 && exiting_refs == 1, "Exiting calls %u, refs %ld.\n", exiting_calls, exiting_refs);
        ICoreApplicationExit_Release(application_exit);
    }
    ICoreApplication_Release( application );
    RoUninitialize();
}
