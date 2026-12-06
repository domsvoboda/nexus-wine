/* Windows.Graphics.Display.DisplayInformation
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include "winuser.h"
#include "wine/list.h"
#include "weakref.h"
#include <stdlib.h>

typedef ITypedEventHandler_DisplayInformation_IInspectable display_handler;
enum display_event_kind { EVENT_ORIENTATION, EVENT_DPI, EVENT_STEREO, EVENT_COLOR, EVENT_CONTENTS };
struct display_event { struct list entry; display_handler *handler; INT64 token; enum display_event_kind kind; };
struct display_information
{
    IDisplayInformation iface;
    IDisplayInformation2 IDisplayInformation2_iface;
    IDisplayInformation4 IDisplayInformation4_iface;
    struct weak_reference_source weak_source;
    HWND hwnd;
    DisplayOrientations orientation;
    struct list events;
    SRWLOCK lock;
    INT64 next_token;
};
static struct display_information *impl_from_display( IDisplayInformation *iface )
{
    return CONTAINING_RECORD( iface, struct display_information, iface );
}
static HRESULT WINAPI display_QueryInterface( IDisplayInformation *iface, REFIID iid, void **out )
{
    struct display_information *display = impl_from_display(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    { *out = &display->weak_source.IWeakReferenceSource_iface; IWeakReferenceSource_AddRef(*out); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDisplayInformation2 ))
        *out = &display->IDisplayInformation2_iface;
    else if (IsEqualGUID( iid, &IID_IDisplayInformation4 ))
        *out = &display->IDisplayInformation4_iface;
    else if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
             IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IDisplayInformation ))
        *out = iface;
    else return E_NOINTERFACE;
    IDisplayInformation_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI display_AddRef( IDisplayInformation *iface ) { return weak_reference_strong_add_ref( &impl_from_display(iface)->weak_source ); }
static ULONG WINAPI display_Release( IDisplayInformation *iface )
{
    struct display_information *display = impl_from_display( iface );
    ULONG ref = weak_reference_strong_release( &display->weak_source );
    if (!ref)
    {
        struct display_event *event, *next;
        LIST_FOR_EACH_ENTRY_SAFE( event, next, &display->events, struct display_event, entry )
        {
            list_remove( &event->entry );
            ITypedEventHandler_DisplayInformation_IInspectable_Release( event->handler );
            free( event );
        }
        free( display );
    }
    return ref;
}
static HRESULT WINAPI display_GetIids( IDisplayInformation *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI display_GetRuntimeClassName( IDisplayInformation *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.Graphics.Display.DisplayInformation";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, name );
}
static HRESULT WINAPI display_GetTrustLevel( IDisplayInformation *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }

static HRESULT display_orientation( IDisplayInformation *iface, DisplayOrientations *value, BOOL native )
{
    struct display_information *display = impl_from_display( iface );
    MONITORINFOEXW monitor = { .cbSize = sizeof(monitor) };
    DEVMODEW mode = { .dmSize = sizeof(mode) };
    BOOL landscape;
    if (!value) return E_POINTER;
    if (!GetMonitorInfoW( MonitorFromWindow( display->hwnd, MONITOR_DEFAULTTONEAREST ), (MONITORINFO *)&monitor ))
        return HRESULT_FROM_WIN32( GetLastError() );
    landscape = monitor.rcMonitor.right - monitor.rcMonitor.left >= monitor.rcMonitor.bottom - monitor.rcMonitor.top;
    if (!EnumDisplaySettingsW( monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode )) mode.dmDisplayOrientation = DMDO_DEFAULT;
    if (native && (mode.dmDisplayOrientation == DMDO_90 || mode.dmDisplayOrientation == DMDO_270)) landscape = !landscape;
    *value = landscape ? DisplayOrientations_Landscape : DisplayOrientations_Portrait;
    if (!native && mode.dmDisplayOrientation == DMDO_180)
        *value = landscape ? DisplayOrientations_LandscapeFlipped : DisplayOrientations_PortraitFlipped;
    return S_OK;
}
static HRESULT WINAPI display_get_CurrentOrientation( IDisplayInformation *iface, DisplayOrientations *value ) { return display_orientation( iface, value, FALSE ); }
static HRESULT WINAPI display_get_NativeOrientation( IDisplayInformation *iface, DisplayOrientations *value ) { return display_orientation( iface, value, TRUE ); }
static HRESULT add_event( struct list *list, SRWLOCK *lock, INT64 *next, display_handler *handler, EventRegistrationToken *token, enum display_event_kind kind )
{
    struct display_event *event;
    if (!handler || !token) return E_POINTER;
    if (!(event = malloc( sizeof(*event) ))) return E_OUTOFMEMORY;
    ITypedEventHandler_DisplayInformation_IInspectable_AddRef( handler );
    event->handler = handler;
    event->kind = kind;
    AcquireSRWLockExclusive( lock );
    token->value = event->token = ++*next;
    list_add_tail( list, &event->entry );
    ReleaseSRWLockExclusive( lock );
    return S_OK;
}
static HRESULT remove_event( struct list *list, SRWLOCK *lock, EventRegistrationToken token, enum display_event_kind kind )
{
    struct display_event *event, *found = NULL;
    AcquireSRWLockExclusive( lock );
    LIST_FOR_EACH_ENTRY( event, list, struct display_event, entry )
        if (event->token == token.value && event->kind == kind)
        {
            list_remove( &event->entry );
            found = event;
            break;
        }
    ReleaseSRWLockExclusive( lock );
    if (found) { ITypedEventHandler_DisplayInformation_IInspectable_Release( found->handler ); free( found ); }
    return S_OK;
}
#define DISPLAY_EVENT(name, kind) \
static HRESULT WINAPI display_add_##name( IDisplayInformation *iface, display_handler *handler, EventRegistrationToken *token ) \
{ struct display_information *display = impl_from_display(iface); return add_event( &display->events, &display->lock, &display->next_token, handler, token, kind ); } \
static HRESULT WINAPI display_remove_##name( IDisplayInformation *iface, EventRegistrationToken token ) \
{ struct display_information *display = impl_from_display(iface); return remove_event( &display->events, &display->lock, token, kind ); }
DISPLAY_EVENT(OrientationChanged, EVENT_ORIENTATION)
DISPLAY_EVENT(DpiChanged, EVENT_DPI)
DISPLAY_EVENT(StereoEnabledChanged, EVENT_STEREO)
DISPLAY_EVENT(ColorProfileChanged, EVENT_COLOR)
#undef DISPLAY_EVENT
static HRESULT WINAPI display_get_ResolutionScale( IDisplayInformation *iface, ResolutionScale *value )
{ if (!value) return E_POINTER; *value = GetDpiForWindow(impl_from_display(iface)->hwnd) * 100 / 96; return S_OK; }
static HRESULT WINAPI display_get_LogicalDpi( IDisplayInformation *iface, FLOAT *value )
{ if (!value) return E_POINTER; *value = GetDpiForWindow(impl_from_display(iface)->hwnd); return S_OK; }
static HRESULT display_get_raw_dpi( IDisplayInformation *iface, FLOAT *value, BOOL vertical )
{
    struct display_information *display = impl_from_display(iface);
    MONITORINFOEXW info = { .cbSize = sizeof(info) };
    HMONITOR monitor;
    HDC dc = NULL;
    int pixels = 0, mm = 0;
    if (!value) return E_POINTER;
    monitor = MonitorFromWindow(display->hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor && GetMonitorInfoW(monitor, (MONITORINFO *)&info)) dc = CreateDCW(info.szDevice, info.szDevice, NULL, NULL);
    if (dc)
    {
        pixels = GetDeviceCaps(dc, vertical ? VERTRES : HORZRES);
        mm = GetDeviceCaps(dc, vertical ? VERTSIZE : HORZSIZE);
        DeleteDC(dc);
    }
    *value = pixels > 0 && mm > 0 ? pixels * 25.4f / mm : (FLOAT)GetDpiForWindow(display->hwnd);
    return S_OK;
}
static HRESULT WINAPI display_get_RawDpiX( IDisplayInformation *iface, FLOAT *value ) { return display_get_raw_dpi(iface, value, FALSE); }
static HRESULT WINAPI display_get_RawDpiY( IDisplayInformation *iface, FLOAT *value ) { return display_get_raw_dpi(iface, value, TRUE); }
static HRESULT WINAPI display_get_StereoEnabled( IDisplayInformation *iface, boolean *value )
{ if (!value) return E_POINTER; *value = FALSE; return S_OK; }
static HRESULT WINAPI display_GetColorProfileAsync( IDisplayInformation *iface, IAsyncOperation_IRandomAccessStream **value ) { return E_NOTIMPL; }
static const IDisplayInformationVtbl display_vtbl =
{
    display_QueryInterface, display_AddRef, display_Release, display_GetIids, display_GetRuntimeClassName, display_GetTrustLevel,
    display_get_CurrentOrientation, display_get_NativeOrientation, display_add_OrientationChanged, display_remove_OrientationChanged,
    display_get_ResolutionScale, display_get_LogicalDpi, display_get_RawDpiX, display_get_RawDpiY,
    display_add_DpiChanged, display_remove_DpiChanged, display_get_StereoEnabled,
    display_add_StereoEnabledChanged, display_remove_StereoEnabledChanged, display_GetColorProfileAsync,
    display_add_ColorProfileChanged, display_remove_ColorProfileChanged
};

DEFINE_IINSPECTABLE( display2, IDisplayInformation2, struct display_information, iface )

static HRESULT WINAPI display2_get_RawPixelsPerViewPixel( IDisplayInformation2 *iface, DOUBLE *value )
{
    struct display_information *display = impl_from_IDisplayInformation2( iface );

    if (!value) return E_POINTER;
    *value = GetDpiForWindow( display->hwnd ) / 96.0;
    return S_OK;
}

static const IDisplayInformation2Vtbl display2_vtbl =
{
    display2_QueryInterface, display2_AddRef, display2_Release, display2_GetIids,
    display2_GetRuntimeClassName, display2_GetTrustLevel, display2_get_RawPixelsPerViewPixel
};

DEFINE_IINSPECTABLE( display4, IDisplayInformation4, struct display_information, iface )

static HRESULT display4_get_screen_size( IDisplayInformation4 *iface, UINT32 *value, BOOL height )
{
    struct display_information *display = impl_from_IDisplayInformation4( iface );
    MONITORINFOEXW monitor = {.cbSize = sizeof(monitor)};
    DEVMODEW mode = {.dmSize = sizeof(mode)};

    if (!value) return E_POINTER;
    *value = 0;
    if (!GetMonitorInfoW( MonitorFromWindow( display->hwnd, MONITOR_DEFAULTTONEAREST ),
            (MONITORINFO *)&monitor )) return E_FAIL;
    /* Display modes are physical pixels, independent of the caller's DPI awareness. */
    if (!EnumDisplaySettingsW( monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode )) return E_FAIL;
    *value = height ? mode.dmPelsHeight : mode.dmPelsWidth;
    return S_OK;
}

static HRESULT WINAPI display4_get_ScreenWidthInRawPixels( IDisplayInformation4 *iface, UINT32 *value )
{
    return display4_get_screen_size( iface, value, FALSE );
}

static HRESULT WINAPI display4_get_ScreenHeightInRawPixels( IDisplayInformation4 *iface, UINT32 *value )
{
    return display4_get_screen_size( iface, value, TRUE );
}

static const IDisplayInformation4Vtbl display4_vtbl =
{
    display4_QueryInterface, display4_AddRef, display4_Release, display4_GetIids,
    display4_GetRuntimeClassName, display4_GetTrustLevel,
    display4_get_ScreenWidthInRawPixels, display4_get_ScreenHeightInRawPixels
};

HRESULT display_information_create( HWND hwnd, IDisplayInformation **out )
{
    struct display_information *display;
    HRESULT hr;
    if (!(display = calloc( 1, sizeof(*display) ))) return E_OUTOFMEMORY;
    display->iface.lpVtbl = &display_vtbl;
    display->IDisplayInformation2_iface.lpVtbl = &display2_vtbl;
    display->IDisplayInformation4_iface.lpVtbl = &display4_vtbl;
    if (FAILED(hr = weak_reference_source_init(&display->weak_source, (IUnknown *)&display->iface))) { free(display); return hr; }
    display->hwnd = hwnd;
    list_init( &display->events );
    InitializeSRWLock( &display->lock );
    display_orientation( &display->iface, &display->orientation, FALSE );
    *out = &display->iface;
    return S_OK;
}

static struct list contents_events = LIST_INIT(contents_events);
static SRWLOCK contents_lock = SRWLOCK_INIT;
static INT64 contents_next_token;
static void invoke_events( struct list *list, SRWLOCK *lock, IDisplayInformation *display, enum display_event_kind kind )
{
    struct display_event *event;
    display_handler **handlers;
    unsigned int count = 0, i = 0;
    AcquireSRWLockShared( lock );
    LIST_FOR_EACH_ENTRY( event, list, struct display_event, entry ) if (event->kind == kind) ++count;
    if (!count || !(handlers = malloc( count * sizeof(*handlers) ))) { ReleaseSRWLockShared( lock ); return; }
    LIST_FOR_EACH_ENTRY( event, list, struct display_event, entry )
        if (event->kind == kind) { handlers[i++] = event->handler; ITypedEventHandler_DisplayInformation_IInspectable_AddRef( event->handler ); }
    ReleaseSRWLockShared( lock );
    for (i = 0; i < count; ++i)
    {
        ITypedEventHandler_DisplayInformation_IInspectable_Invoke( handlers[i], display, NULL );
        ITypedEventHandler_DisplayInformation_IInspectable_Release( handlers[i] );
    }
    free( handlers );
}
void display_information_notify( IDisplayInformation *iface, UINT message )
{
    DisplayOrientations orientation;
    struct display_information *display = impl_from_display( iface );
    IDisplayInformation_AddRef( iface );
    if (message == WM_DPICHANGED) invoke_events( &display->events, &display->lock, iface, EVENT_DPI );
    else if (message == WM_DISPLAYCHANGE)
    {
        if (SUCCEEDED( display_orientation( iface, &orientation, FALSE ) ) && orientation != display->orientation)
        {
            display->orientation = orientation;
            invoke_events( &display->events, &display->lock, iface, EVENT_ORIENTATION );
        }
    }
    IDisplayInformation_Release( iface );
}
struct display_factory { IActivationFactory activation; IDisplayInformationStatics statics; LONG ref; };
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct display_factory *factory = CONTAINING_RECORD( iface, struct display_factory, activation );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IDisplayInformationStatics )) *out = &factory->statics;
    if (!*out) return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &CONTAINING_RECORD( iface, struct display_factory, activation )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &CONTAINING_RECORD( iface, struct display_factory, activation )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
DEFINE_IINSPECTABLE_( statics, IDisplayInformationStatics, struct display_factory, impl_from_statics, statics, &impl->activation )
static HRESULT WINAPI statics_GetForCurrentView( IDisplayInformationStatics *iface, IDisplayInformation **out ) { return core_window_get_display_information( out ); }
static LONG rotation_preferences;
static HRESULT WINAPI statics_get_AutoRotationPreferences( IDisplayInformationStatics *iface, DisplayOrientations *value )
{
    if (!value) return E_POINTER;
    *value = InterlockedCompareExchange(&rotation_preferences, 0, 0);
    return S_OK;
}
static HRESULT WINAPI statics_put_AutoRotationPreferences( IDisplayInformationStatics *iface, DisplayOrientations value )
{
    if (value & ~15) return E_INVALIDARG;
    InterlockedExchange(&rotation_preferences, value);
    return S_OK;
}
static HRESULT WINAPI statics_add_DisplayContentsInvalidated( IDisplayInformationStatics *iface, display_handler *handler, EventRegistrationToken *token ) { return add_event( &contents_events, &contents_lock, &contents_next_token, handler, token, EVENT_CONTENTS ); }
static HRESULT WINAPI statics_remove_DisplayContentsInvalidated( IDisplayInformationStatics *iface, EventRegistrationToken token ) { return remove_event( &contents_events, &contents_lock, token, EVENT_CONTENTS ); }
static const IDisplayInformationStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetForCurrentView,
    statics_get_AutoRotationPreferences, statics_put_AutoRotationPreferences,
    statics_add_DisplayContentsInvalidated, statics_remove_DisplayContentsInvalidated};
static struct display_factory factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *display_information_factory = &factory.activation;
