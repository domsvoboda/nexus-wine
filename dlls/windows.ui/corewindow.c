/* Window-backed UWP CoreWindow support
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 * This library is distributed WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 */

#include "private.h"
#include "roapi.h"
#include "winuser.h"
#include "wine/debug.h"
#include "corewindow_private.h"
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include "wine/uwp_launch.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

static INIT_ONCE tls_once = INIT_ONCE_STATIC_INIT;
static DWORD window_tls = TLS_OUT_OF_INDEXES;

static BOOL CALLBACK init_window_tls( INIT_ONCE *once, void *param, void **context )
{
    window_tls = TlsAlloc();
    return window_tls != TLS_OUT_OF_INDEXES;
}

static struct core_window *current_window(void)
{
    if (!InitOnceExecuteOnce( &tls_once, init_window_tls, NULL, NULL )) return NULL;
    return TlsGetValue( window_tls );
}

static struct core_window *impl_from_window( ICoreWindow *iface )
{
    return CONTAINING_RECORD( iface, struct core_window, ICoreWindow_iface );
}

static HRESULT WINAPI window_QueryInterface( ICoreWindow *iface, REFIID iid, void **out )
{
    TRACE("CoreWindow %p iid %s\n", iface, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_ICoreWindow2 ))
    {
        *out = &impl_from_window( iface )->window2;
        ICoreWindow_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ICoreWindow4 ))
    {
        *out = &impl_from_window( iface )->window4;
        ICoreWindow_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &uwp_core_window_interop_iid ))
    {
        *out = &impl_from_window( iface )->interop;
        ICoreWindow_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreWindow ))
    {
        *out = iface;
        ICoreWindow_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI window_AddRef( ICoreWindow *iface )
{
    return InterlockedIncrement( &impl_from_window( iface )->ref );
}
void core_window_event_release(struct window_event *event)
{
    if (InterlockedDecrement(&event->ref)) return;
    if (event->reference) IAgileReference_Release(event->reference);
    if (event->handler) IUnknown_Release(event->handler);
    free(event);
}

static ULONG WINAPI window_Release( ICoreWindow *iface )
{
    struct core_window *window = impl_from_window( iface );
    ULONG ref = InterlockedDecrement( &window->ref );
    if (!ref)
    {
        struct window_event *event, *next;
        LIST_FOR_EACH_ENTRY_SAFE( event, next, &window->events, struct window_event, entry )
        {
            list_remove( &event->entry );
            core_window_event_release(event);
        }
        if (GetCurrentThreadId() == window->thread_id && current_window() == window)
            TlsSetValue( window_tls, NULL );
        if (window->hwnd) DestroyWindow( window->hwnd );
        if (window->package_icon) DestroyIcon( window->package_icon );
        if (window->cursor) ICoreCursor_Release( window->cursor );
        if (window->application_titlebar) IInspectable_Release( window->application_titlebar );
        if (window->pointer_visualization) IPointerVisualizationSettings_Release( window->pointer_visualization );
        if (window->display_information) IDisplayInformation_Release( window->display_information );
        if (window->mouse_device) IMouseDevice_Release( window->mouse_device );
        if (window->system_navigation) ISystemNavigationManager_Release( window->system_navigation );
        IUnknown_Release( window->dispatcher_marshaler );
        DeleteCriticalSection( &window->dispatch_lock );
        free( window );
    }
    return ref;
}
HRESULT core_window_get_pointer_visualization( IPointerVisualizationSettings **out )
{
    struct core_window *window = current_window();
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!window) return E_ILLEGAL_METHOD_CALL;
    if (!window->pointer_visualization && FAILED( hr = pointer_visualization_create( &window->pointer_visualization ))) return hr;
    *out = window->pointer_visualization;
    IPointerVisualizationSettings_AddRef( *out );
    return S_OK;
}
HRESULT core_window_get_display_information( IDisplayInformation **out )
{
    struct core_window *window = current_window();
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!window) return E_ILLEGAL_METHOD_CALL;
    if (!window->display_information && FAILED( hr = display_information_create( window->hwnd, &window->display_information ))) return hr;
    *out = window->display_information;
    IDisplayInformation_AddRef( *out );
    return S_OK;
}
HRESULT core_window_get_mouse_device( IMouseDevice **out )
{
    struct core_window *window = current_window();
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!window) return E_ILLEGAL_METHOD_CALL;
    if (!window->mouse_device && FAILED( hr = mouse_device_create( window->hwnd, &window->mouse_device ))) return hr;
    *out = window->mouse_device;
    IMouseDevice_AddRef( *out );
    return S_OK;
}
HRESULT core_window_get_system_navigation( ISystemNavigationManager **out )
{
    struct core_window *window = current_window();
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!window) return E_ILLEGAL_METHOD_CALL;
    if (!window->system_navigation && FAILED( hr = system_navigation_create( &window->system_navigation ))) return hr;
    *out = window->system_navigation;
    ISystemNavigationManager_AddRef( *out );
    return S_OK;
}
static struct core_window *impl_from_interop( struct uwp_window_interop *iface )
{
    return CONTAINING_RECORD( iface, struct core_window, interop );
}
static HRESULT WINAPI interop_QueryInterface( struct uwp_window_interop *iface, REFIID iid, void **out )
{
    return ICoreWindow_QueryInterface( &impl_from_interop( iface )->ICoreWindow_iface, iid, out );
}
static ULONG WINAPI interop_AddRef( struct uwp_window_interop *iface )
{
    return ICoreWindow_AddRef( &impl_from_interop( iface )->ICoreWindow_iface );
}
static ULONG WINAPI interop_Release( struct uwp_window_interop *iface )
{
    return ICoreWindow_Release( &impl_from_interop( iface )->ICoreWindow_iface );
}
static HRESULT WINAPI interop_get_WindowHandle( struct uwp_window_interop *iface, HWND *hwnd )
{
    if (!hwnd) return E_POINTER;
    *hwnd = impl_from_interop( iface )->hwnd;
    return S_OK;
}
static HRESULT WINAPI interop_put_MessageHandled( struct uwp_window_interop *iface, boolean handled )
{
    impl_from_interop( iface )->message_handled = handled;
    return S_OK;
}
static const struct uwp_window_interop_vtbl interop_vtbl =
{
    interop_QueryInterface, interop_AddRef, interop_Release,
    interop_get_WindowHandle, interop_put_MessageHandled
};

static struct core_window *impl_from_dispatcher( ICoreDispatcher *iface )
{
    return CONTAINING_RECORD( iface, struct core_window, dispatcher );
}
static HRESULT WINAPI dispatcher_QueryInterface( ICoreDispatcher *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreDispatcher ) || IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        ICoreDispatcher_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICoreAcceleratorKeys))
    {
        *out = &impl_from_dispatcher(iface)->accelerator_keys;
        ICoreDispatcher_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return IUnknown_QueryInterface( impl_from_dispatcher(iface)->dispatcher_marshaler, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI dispatcher_AddRef( ICoreDispatcher *iface )
{
    return ICoreWindow_AddRef( &impl_from_dispatcher( iface )->ICoreWindow_iface );
}
static ULONG WINAPI dispatcher_Release( ICoreDispatcher *iface )
{
    return ICoreWindow_Release( &impl_from_dispatcher( iface )->ICoreWindow_iface );
}
static HRESULT WINAPI dispatcher_GetIids( ICoreDispatcher *iface, ULONG *count, IID **iids )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI dispatcher_GetRuntimeClassName( ICoreDispatcher *iface, HSTRING *name )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreDispatcher,
            ARRAY_SIZE( RuntimeClass_Windows_UI_Core_CoreDispatcher ) - 1, name );
}
static HRESULT WINAPI dispatcher_GetTrustLevel( ICoreDispatcher *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI dispatcher_get_HasThreadAccess( ICoreDispatcher *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = GetCurrentThreadId() == impl_from_dispatcher( iface )->thread_id;
    return S_OK;
}
static HRESULT WINAPI dispatcher_ProcessEvents( ICoreDispatcher *iface, CoreProcessEventsOption option )
{
    MSG msg;
    BOOL got;
    if (GetCurrentThreadId() != impl_from_dispatcher( iface )->thread_id) return RPC_E_WRONG_THREAD;
    if (option < CoreProcessEventsOption_ProcessOneAndAllPending || option > CoreProcessEventsOption_ProcessAllIfPresent)
        return E_INVALIDARG;
    do
    {
        if (option == CoreProcessEventsOption_ProcessUntilQuit || option == CoreProcessEventsOption_ProcessOneAndAllPending)
        {
            got = GetMessageW( &msg, NULL, 0, 0 );
            if (got == -1) return HRESULT_FROM_WIN32( GetLastError() );
            if (!got) { PostQuitMessage( msg.wParam ); return S_OK; }
        }
        else if (!PeekMessageW( &msg, NULL, 0, 0, PM_REMOVE )) return S_OK;
        if (msg.message == WM_QUIT) { PostQuitMessage( msg.wParam ); return S_OK; }
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
        if (option == CoreProcessEventsOption_ProcessOneIfPresent) break;
        if (option == CoreProcessEventsOption_ProcessOneAndAllPending)
            option = CoreProcessEventsOption_ProcessAllIfPresent;
    } while (option != CoreProcessEventsOption_ProcessOneIfPresent);
    return S_OK;
}
static HRESULT WINAPI dispatcher_RunAsync( ICoreDispatcher *iface, CoreDispatcherPriority priority,
        IDispatchedHandler *handler, IAsyncAction **action )
{
    if (priority < CoreDispatcherPriority_Idle || priority > CoreDispatcherPriority_High) return E_INVALIDARG;
    return core_dispatch_async(impl_from_dispatcher(iface), handler, action);
}
static HRESULT WINAPI dispatcher_RunIdleAsync( ICoreDispatcher *iface, IIdleDispatchedHandler *handler,
        IAsyncAction **action ) { return core_dispatch_idle_async(impl_from_dispatcher(iface), handler, action); }
static const ICoreDispatcherVtbl dispatcher_vtbl =
{
    dispatcher_QueryInterface, dispatcher_AddRef, dispatcher_Release, dispatcher_GetIids,
    dispatcher_GetRuntimeClassName, dispatcher_GetTrustLevel, dispatcher_get_HasThreadAccess,
    dispatcher_ProcessEvents, dispatcher_RunAsync, dispatcher_RunIdleAsync
};

static HRESULT WINAPI window_GetRuntimeClassName( ICoreWindow *iface, HSTRING *name )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
            ARRAY_SIZE( RuntimeClass_Windows_UI_Core_CoreWindow ) - 1, name );
}
static HRESULT WINAPI window_GetTrustLevel( ICoreWindow *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI window_get_Bounds( ICoreWindow *iface, Rect *bounds )
{
    RECT rect;
    if (!bounds) return E_POINTER;
    if (!GetClientRect( impl_from_window( iface )->hwnd, &rect )) return HRESULT_FROM_WIN32( GetLastError() );
    bounds->X = bounds->Y = 0;
    bounds->Width = rect.right - rect.left;
    bounds->Height = rect.bottom - rect.top;
    return S_OK;
}
static HRESULT WINAPI window_get_Visible( ICoreWindow *iface, boolean *visible )
{
    if (!visible) return E_POINTER;
    *visible = IsWindowVisible( impl_from_window( iface )->hwnd );
    return S_OK;
}
HRESULT WINAPI __wine_resize_core_window( ICoreWindow *iface, const Size *size, boolean *success );
HRESULT WINAPI __wine_core_window_fullscreen( ICoreWindow *iface, int operation, boolean *result );

static HRESULT WINAPI window_Activate( ICoreWindow *iface )
{
    struct core_window *window = impl_from_window( iface );
    HKEY key;
    DWORD mode = 0, type, bytes = sizeof(mode);
    Size size;
    boolean resized;

    if (!IsWindowVisible( window->hwnd ) && !uwp_launch_open_key( KEY_READ, &key ))
    {
        if (!RegQueryValueExW( key, L"Mode", NULL, &type, (BYTE *)&mode, &bytes ) &&
            type == REG_DWORD && bytes == sizeof(mode))
        {
            if (mode == ApplicationViewWindowingMode_FullScreen)
                __wine_core_window_fullscreen( iface, 1, &resized );
            else if (mode == ApplicationViewWindowingMode_PreferredLaunchViewSize)
            {
                bytes = sizeof(size);
                if (!RegQueryValueExW( key, L"Size", NULL, &type, (BYTE *)&size, &bytes ) &&
                    type == REG_BINARY && bytes == sizeof(size))
                    __wine_resize_core_window( iface, &size, &resized );
            }
        }
        RegCloseKey( key );
    }
    ShowWindow( window->hwnd, SW_SHOW );
    return S_OK;
}
static HRESULT WINAPI window_Close( ICoreWindow *iface )
{
    if (!PostMessageW( impl_from_window( iface )->hwnd, WM_CLOSE, 0, 0 )) return HRESULT_FROM_WIN32( GetLastError() );
    return S_OK;
}

static HRESULT window_add_event( ICoreWindow *iface, IUnknown *handler, EventRegistrationToken *token,
        enum core_window_event_kind kind, const IID *iid )
{
    struct core_window *window = impl_from_window( iface );
    struct window_event *event;
    HRESULT hr;

    if (!handler || !token) return E_POINTER;
    if (!(event = calloc(1, sizeof(*event)))) return E_OUTOFMEMORY;
    event->ref = 1;
    event->kind = kind;
    event->iid = iid;
    /* The view thread owns dispatch. Marshal registrations made by other apartments. */
    if (GetCurrentThreadId() == window->thread_id)
    {
        event->handler = handler;
        IUnknown_AddRef(handler);
    }
    else if (FAILED(hr = RoGetAgileReference(AGILEREFERENCE_DEFAULT, iid, handler, &event->reference)))
    {
        WARN("Cannot marshal CoreWindow event %u: %#lx.\n", kind, hr);
        free(event);
        return hr;
    }

    AcquireSRWLockExclusive(&window->event_lock);
    event->token = ++window->next_token;
    list_add_tail(&window->events, &event->entry);
    token->value = event->token;
    ReleaseSRWLockExclusive(&window->event_lock);
    return S_OK;
}

static HRESULT window_remove_event( ICoreWindow *iface, EventRegistrationToken token, enum core_window_event_kind kind )
{
    struct core_window *window = impl_from_window( iface );
    struct window_event *event, *removed = NULL;

    AcquireSRWLockExclusive(&window->event_lock);
    LIST_FOR_EACH_ENTRY( event, &window->events, struct window_event, entry )
    {
        if (event->token != token.value || event->kind != kind) continue;
        if (!event->reference && GetCurrentThreadId() != window->thread_id)
        {
            ReleaseSRWLockExclusive(&window->event_lock);
            return RPC_E_WRONG_THREAD;
        }
        list_remove(&event->entry);
        removed = event;
        break;
    }
    ReleaseSRWLockExclusive(&window->event_lock);
    if (removed) core_window_event_release(removed);
    return S_OK;
}
DEFINE_IINSPECTABLE_( window2, ICoreWindow2, struct core_window, impl_from_window2, window2,
        &impl->ICoreWindow_iface )

static HRESULT WINAPI window2_put_PointerPosition( ICoreWindow2 *iface, Point value )
{
    struct core_window *window = impl_from_window2(iface);
    double x, y;
    POINT point;
    UINT dpi;

    if (GetCurrentThreadId() != window->thread_id) return RPC_E_WRONG_THREAD;
    dpi = GetDpiForWindow( window->hwnd );
    if (!dpi) return HRESULT_FROM_WIN32( GetLastError() );
    x = round( value.X * dpi / 96.0 );
    y = round( value.Y * dpi / 96.0 );
    if (!isfinite(x) || !isfinite(y) || x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
        return E_INVALIDARG;
    point.x = x;
    point.y = y;
    if (!ClientToScreen( window->hwnd, &point ) || !SetCursorPos( point.x, point.y ))
        return HRESULT_FROM_WIN32( GetLastError() );
    return S_OK;
}

static const ICoreWindow2Vtbl window2_vtbl =
{
    window2_QueryInterface, window2_AddRef, window2_Release, window2_GetIids,
    window2_GetRuntimeClassName, window2_GetTrustLevel, window2_put_PointerPosition
};

DEFINE_IINSPECTABLE_( window4, ICoreWindow4, struct core_window, impl_from_window4, window4,
        &impl->ICoreWindow_iface )

static HRESULT WINAPI window4_add_ResizeStarted( ICoreWindow4 *iface,
        ITypedEventHandler_CoreWindow_IInspectable *handler, EventRegistrationToken *token )
{
    return window_add_event( &impl_from_window4(iface)->ICoreWindow_iface, (IUnknown *)handler,
                             token, CORE_WINDOW_RESIZE_STARTED, &IID_ITypedEventHandler_CoreWindow_IInspectable );
}

static HRESULT WINAPI window4_remove_ResizeStarted( ICoreWindow4 *iface, EventRegistrationToken token )
{
    return window_remove_event( &impl_from_window4(iface)->ICoreWindow_iface, token, CORE_WINDOW_RESIZE_STARTED );
}

static HRESULT WINAPI window4_add_ResizeCompleted( ICoreWindow4 *iface,
        ITypedEventHandler_CoreWindow_IInspectable *handler, EventRegistrationToken *token )
{
    return window_add_event( &impl_from_window4(iface)->ICoreWindow_iface, (IUnknown *)handler,
                             token, CORE_WINDOW_RESIZE_COMPLETED, &IID_ITypedEventHandler_CoreWindow_IInspectable );
}

static HRESULT WINAPI window4_remove_ResizeCompleted( ICoreWindow4 *iface, EventRegistrationToken token )
{
    return window_remove_event( &impl_from_window4(iface)->ICoreWindow_iface, token, CORE_WINDOW_RESIZE_COMPLETED );
}

static const ICoreWindow4Vtbl window4_vtbl =
{
    window4_QueryInterface, window4_AddRef, window4_Release, window4_GetIids,
    window4_GetRuntimeClassName, window4_GetTrustLevel, window4_add_ResizeStarted,
    window4_remove_ResizeStarted, window4_add_ResizeCompleted, window4_remove_ResizeCompleted
};

DEFINE_IINSPECTABLE_(accelerator_keys, ICoreAcceleratorKeys, struct core_window, impl_from_accelerator_keys, accelerator_keys, &impl->dispatcher)
static HRESULT WINAPI accelerator_keys_add(ICoreAcceleratorKeys *iface, ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *handler, EventRegistrationToken *token)
{ return window_add_event(&impl_from_accelerator_keys(iface)->ICoreWindow_iface, (IUnknown *)handler, token, CORE_WINDOW_ACCELERATOR, &IID_ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs); }
static HRESULT WINAPI accelerator_keys_remove(ICoreAcceleratorKeys *iface, EventRegistrationToken token)
{ return window_remove_event(&impl_from_accelerator_keys(iface)->ICoreWindow_iface, token, CORE_WINDOW_ACCELERATOR); }
static const ICoreAcceleratorKeysVtbl accelerator_keys_vtbl = {accelerator_keys_QueryInterface, accelerator_keys_AddRef,
    accelerator_keys_Release, accelerator_keys_GetIids, accelerator_keys_GetRuntimeClassName, accelerator_keys_GetTrustLevel,
    accelerator_keys_add, accelerator_keys_remove};
static HRESULT WINAPI window_GetIids( ICoreWindow *iface, ULONG *iidCount, IID **iids )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_get_AutomationHostProvider( ICoreWindow *iface, IInspectable **value )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_get_CustomProperties( ICoreWindow *iface, IPropertySet **value )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_get_Dispatcher( ICoreWindow *iface, ICoreDispatcher **value )
{
    struct core_window *window = impl_from_window( iface );
    if (!value) return E_POINTER;
    *value = &window->dispatcher;
    ICoreDispatcher_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI window_get_FlowDirection( ICoreWindow *iface, CoreWindowFlowDirection *value )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_put_FlowDirection( ICoreWindow *iface, CoreWindowFlowDirection value )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_get_IsInputEnabled( ICoreWindow *iface, boolean *value )
{
    HWND hwnd = impl_from_window( iface )->hwnd;

    if (!value) return E_POINTER;
    if (!hwnd) return RO_E_CLOSED;
    *value = !!IsWindowEnabled( hwnd );
    return S_OK;
}
static HRESULT WINAPI window_put_IsInputEnabled( ICoreWindow *iface, boolean value )
{
    HWND hwnd = impl_from_window( iface )->hwnd;

    if (!hwnd) return RO_E_CLOSED;
    EnableWindow( hwnd, !!value );
    return S_OK;
}
static HRESULT WINAPI window_get_PointerCursor( ICoreWindow *iface, ICoreCursor **value )
{
    if (!value) return E_POINTER;
    *value = impl_from_window( iface )->cursor;
    if (*value) ICoreCursor_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI window_put_PointerCursor( ICoreWindow *iface, ICoreCursor *value )
{
    struct core_window *window = impl_from_window( iface );
    ICoreCursor *previous = window->cursor;
    if (value) ICoreCursor_AddRef( value );
    window->cursor = value;
    if (previous) ICoreCursor_Release( previous );
    if (window->hwnd) SendMessageW( window->hwnd, WM_SETCURSOR, (WPARAM)window->hwnd, HTCLIENT );
    return S_OK;
}
static HRESULT WINAPI window_get_PointerPosition( ICoreWindow *iface, Point *value )
{
    POINT point;
    UINT dpi;
    if (!value) return E_POINTER;
    if (!GetCursorPos(&point) || !ScreenToClient(impl_from_window(iface)->hwnd, &point))
        return HRESULT_FROM_WIN32(GetLastError());
    if (!(dpi = GetDpiForWindow( impl_from_window(iface)->hwnd )))
        return HRESULT_FROM_WIN32(GetLastError());
    value->X = point.x * 96.0 / dpi;
    value->Y = point.y * 96.0 / dpi;
    return S_OK;
}
static HRESULT WINAPI window_GetAsyncKeyState( ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state )
{
    SHORT value;
    if (!state) return E_POINTER;
    value = GetAsyncKeyState(key);
    *state = (value & 0x8000) ? CoreVirtualKeyStates_Down : CoreVirtualKeyStates_None;
    return S_OK;
}
static HRESULT WINAPI window_GetKeyState( ICoreWindow *iface, VirtualKey key, CoreVirtualKeyStates *state )
{
    SHORT value;
    if (!state) return E_POINTER;
    value = GetKeyState(key);
    *state = ((value & 0x8000) ? CoreVirtualKeyStates_Down : 0) | ((value & 1) ? CoreVirtualKeyStates_Locked : 0);
    return S_OK;
}
static HRESULT WINAPI window_ReleasePointerCapture( ICoreWindow *iface )
{
    struct core_window *window = impl_from_window( iface );

    if (!window->hwnd) return RO_E_CLOSED;
    if (GetCurrentThreadId() != window->thread_id) return RPC_E_WRONG_THREAD;
    if (GetCapture() == window->hwnd && !ReleaseCapture()) return E_FAIL;
    window->pointer_captured = FALSE;
    return S_OK;
}
static HRESULT WINAPI window_SetPointerCapture( ICoreWindow *iface )
{
    struct core_window *window = impl_from_window( iface );

    if (!window->hwnd) return RO_E_CLOSED;
    if (GetCurrentThreadId() != window->thread_id) return RPC_E_WRONG_THREAD;
    if (!window->pointer_contact) return S_OK;
    SetCapture( window->hwnd );
    if (GetCapture() != window->hwnd) return E_FAIL;
    window->pointer_captured = TRUE;
    return S_OK;
}
static HRESULT WINAPI window_add_Activated( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_ACTIVATED, &IID_ITypedEventHandler_CoreWindow_WindowActivatedEventArgs );
}
static HRESULT WINAPI window_remove_Activated( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_ACTIVATED );
}
static HRESULT WINAPI window_add_AutomationProviderRequested( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_AutomationProviderRequestedEventArgs *handler, EventRegistrationToken *cookie )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_remove_AutomationProviderRequested( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_add_CharacterReceived( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_CHARACTER_RECEIVED, &IID_ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs );
}
static HRESULT WINAPI window_remove_CharacterReceived( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_CHARACTER_RECEIVED );
}
static HRESULT WINAPI window_add_Closed( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_CoreWindowEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_CLOSED, &IID_ITypedEventHandler_CoreWindow_CoreWindowEventArgs );
}
static HRESULT WINAPI window_remove_Closed( ICoreWindow *iface,
        EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_CLOSED );
}
static HRESULT WINAPI window_add_InputEnabled( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_InputEnabledEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_INPUT_ENABLED,
                             &IID_ITypedEventHandler_CoreWindow_InputEnabledEventArgs );
}
static HRESULT WINAPI window_remove_InputEnabled( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_INPUT_ENABLED );
}
static HRESULT WINAPI window_add_KeyDown( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_KeyEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_KEY_DOWN, &IID_ITypedEventHandler_CoreWindow_KeyEventArgs );
}
static HRESULT WINAPI window_remove_KeyDown( ICoreWindow *iface,
        EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_KEY_DOWN );
}
static HRESULT WINAPI window_add_KeyUp( ICoreWindow *iface, ITypedEventHandler_CoreWindow_KeyEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_KEY_UP, &IID_ITypedEventHandler_CoreWindow_KeyEventArgs );
}
static HRESULT WINAPI window_remove_KeyUp( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_KEY_UP );
}
static HRESULT WINAPI window_add_PointerCaptureLost( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_CAPTURE_LOST, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerCaptureLost( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_CAPTURE_LOST );
}
static HRESULT WINAPI window_add_PointerEntered( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_ENTERED, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerEntered( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_ENTERED );
}
static HRESULT WINAPI window_add_PointerExited( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_EXITED, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerExited( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_EXITED );
}
static HRESULT WINAPI window_add_PointerMoved( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_MOVED, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerMoved( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_MOVED );
}
static HRESULT WINAPI window_add_PointerPressed( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_PRESSED, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerPressed( ICoreWindow *iface,
        EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_PRESSED );
}
static HRESULT WINAPI window_add_PointerReleased( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_RELEASED, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerReleased( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_RELEASED );
}
static HRESULT WINAPI window_add_TouchHitTesting( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_TouchHitTestingEventArgs *handler, EventRegistrationToken *cookie )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_remove_TouchHitTesting( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_add_PointerWheelChanged( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_PointerEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_POINTER_WHEEL, &IID_ITypedEventHandler_CoreWindow_PointerEventArgs );
}
static HRESULT WINAPI window_remove_PointerWheelChanged( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_POINTER_WHEEL );
}
static HRESULT WINAPI window_add_SizeChanged( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_SIZE_CHANGED, &IID_ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs );
}
static HRESULT WINAPI window_remove_SizeChanged( ICoreWindow *iface,
        EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_SIZE_CHANGED );
}
static HRESULT WINAPI window_add_VisibilityChanged( ICoreWindow *iface,
        ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *handler, EventRegistrationToken *cookie )
{
    return window_add_event( iface, (IUnknown *)handler, cookie, CORE_WINDOW_VISIBILITY_CHANGED, &IID_ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs );
}
static HRESULT WINAPI window_remove_VisibilityChanged( ICoreWindow *iface, EventRegistrationToken cookie )
{
    return window_remove_event( iface, cookie, CORE_WINDOW_VISIBILITY_CHANGED );
}

static const ICoreWindowVtbl window_vtbl =
{
    window_QueryInterface,
    window_AddRef,
    window_Release,
    window_GetIids,
    window_GetRuntimeClassName,
    window_GetTrustLevel,
    window_get_AutomationHostProvider,
    window_get_Bounds,
    window_get_CustomProperties,
    window_get_Dispatcher,
    window_get_FlowDirection,
    window_put_FlowDirection,
    window_get_IsInputEnabled,
    window_put_IsInputEnabled,
    window_get_PointerCursor,
    window_put_PointerCursor,
    window_get_PointerPosition,
    window_get_Visible,
    window_Activate,
    window_Close,
    window_GetAsyncKeyState,
    window_GetKeyState,
    window_ReleasePointerCapture,
    window_SetPointerCapture,
    window_add_Activated,
    window_remove_Activated,
    window_add_AutomationProviderRequested,
    window_remove_AutomationProviderRequested,
    window_add_CharacterReceived,
    window_remove_CharacterReceived,
    window_add_Closed,
    window_remove_Closed,
    window_add_InputEnabled,
    window_remove_InputEnabled,
    window_add_KeyDown,
    window_remove_KeyDown,
    window_add_KeyUp,
    window_remove_KeyUp,
    window_add_PointerCaptureLost,
    window_remove_PointerCaptureLost,
    window_add_PointerEntered,
    window_remove_PointerEntered,
    window_add_PointerExited,
    window_remove_PointerExited,
    window_add_PointerMoved,
    window_remove_PointerMoved,
    window_add_PointerPressed,
    window_remove_PointerPressed,
    window_add_PointerReleased,
    window_remove_PointerReleased,
    window_add_TouchHitTesting,
    window_remove_TouchHitTesting,
    window_add_PointerWheelChanged,
    window_remove_PointerWheelChanged,
    window_add_SizeChanged,
    window_remove_SizeChanged,
    window_add_VisibilityChanged,
    window_remove_VisibilityChanged,
};

static INIT_ONCE window_class_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK register_window_class( INIT_ONCE *once, void *param, void **context )
{
    WNDCLASSW cls = {0};
    cls.lpfnWndProc = core_window_proc;
    cls.hInstance = GetModuleHandleW( NULL );
    cls.hCursor = LoadCursorW( NULL, (const WCHAR *)IDC_ARROW );
    cls.lpszClassName = L"WineUwpCoreWindow";
    return RegisterClassW( &cls ) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

HRESULT WINAPI __wine_create_core_window( ICoreWindow **out )
{
    struct core_window *window;
    WCHAR *title;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!InitOnceExecuteOnce( &tls_once, init_window_tls, NULL, NULL )) return E_OUTOFMEMORY;
    if (!InitOnceExecuteOnce( &window_class_once, register_window_class, NULL, NULL ))
        return HRESULT_FROM_WIN32( GetLastError() );
    if (current_window()) return E_UNEXPECTED;
    if (!(window = calloc( 1, sizeof(*window) ))) return E_OUTOFMEMORY;
    window->ICoreWindow_iface.lpVtbl = &window_vtbl;
    window->window2.lpVtbl = &window2_vtbl;
    window->window4.lpVtbl = &window4_vtbl;
    window->interop.lpVtbl = &interop_vtbl;
    window->dispatcher.lpVtbl = &dispatcher_vtbl;
    window->accelerator_keys.lpVtbl = &accelerator_keys_vtbl;
    window->thread_id = GetCurrentThreadId();
    window->ref = 1;
    if (FAILED( core_cursor_create( CoreCursorType_Arrow, 0, &window->cursor ))) { free( window ); return E_OUTOFMEMORY; }
    /* CoreDispatcher is agile even though its CoreWindow is apartment-bound. */
    if (FAILED(hr = CoCreateFreeThreadedMarshaler( (IUnknown *)&window->dispatcher, &window->dispatcher_marshaler )))
    {
        ICoreCursor_Release( window->cursor );
        free( window );
        return hr;
    }
    list_init( &window->events );
    list_init( &window->dispatch_queue );
    list_init( &window->idle_dispatch_queue );
    InitializeCriticalSection( &window->dispatch_lock );
    window->hwnd = CreateWindowExW( 0, L"WineUwpCoreWindow", L"", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL, GetModuleHandleW( NULL ), window );
    if (!window->hwnd)
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        IUnknown_Release( window->dispatcher_marshaler );
        DeleteCriticalSection( &window->dispatch_lock );
        ICoreCursor_Release( window->cursor );
        free( window );
        return hr;
    }
    if ((window->package_icon = core_window_package_icon()))
    {
        SendMessageW(window->hwnd, WM_SETICON, ICON_SMALL, (LPARAM)window->package_icon);
        SendMessageW(window->hwnd, WM_SETICON, ICON_BIG, (LPARAM)window->package_icon);
    }
    if ((title = core_window_package_title())) { SetWindowTextW(window->hwnd, title); free(title); }
    if (!TlsSetValue( window_tls, window ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        DestroyWindow( window->hwnd );
        if (window->package_icon) DestroyIcon( window->package_icon );
        IUnknown_Release( window->dispatcher_marshaler );
        DeleteCriticalSection( &window->dispatch_lock );
        ICoreCursor_Release( window->cursor );
        free( window );
        return hr;
    }
    /* The owning thread's TLS keeps the object alive until it detaches. */
    ICoreWindow_AddRef( &window->ICoreWindow_iface );
    *out = &window->ICoreWindow_iface;
    return S_OK;
}

HRESULT WINAPI __wine_shutdown_core_window( ICoreWindow *iface, void (WINAPI *callback)(void) )
{
    struct core_window *window = impl_from_window( iface );
    HWND hwnd = window->hwnd;

    if (!hwnd) return RO_E_CLOSED;
    if (InterlockedCompareExchangePointer( &window->shutdown_callback, callback, NULL )) return S_OK;

    /* Keep the caller in Exit while the window thread delivers shutdown events. */
    if (SendMessageW( hwnd, WM_WINE_UWP_SHUTDOWN, 0, 0 )) return S_OK;
    InterlockedExchangePointer( &window->shutdown_callback, NULL );
    return RO_E_CLOSED;
}

HRESULT WINAPI __wine_core_window_suppress_overlays( ICoreWindow *iface, boolean *value, BOOL set )
{
    struct core_window *window;
    if (!iface || !value) return E_POINTER;
    window = impl_from_window( iface );
    if (GetCurrentThreadId() != window->thread_id) return RPC_E_WRONG_THREAD;
    if (set) window->suppress_system_overlays = !!*value;
    else *value = window->suppress_system_overlays;
    return S_OK;
}

HRESULT WINAPI __wine_core_window_titlebar( ICoreWindow *iface, IInspectable *candidate, IInspectable **out )
{
    struct core_window *window;
    if (!iface || !out) return E_POINTER;
    window = impl_from_window(iface);
    if (GetCurrentThreadId() != window->thread_id) return RPC_E_WRONG_THREAD;
    if (!window->application_titlebar && candidate)
    { window->application_titlebar = candidate; IInspectable_AddRef(candidate); }
    *out = window->application_titlebar;
    if (*out) IInspectable_AddRef(*out);
    return S_OK;
}

void WINAPI __wine_detach_core_window( ICoreWindow *iface )
{
    struct core_window *window;
    if (!iface) return;
    window = impl_from_window( iface );
    if (GetCurrentThreadId() != window->thread_id || current_window() != window || window->detaching) return;
    window->detaching = TRUE;
    /* DestroyWindow can synchronously dispatch window events. Keep the
     * CoreWindow available to handlers on its owning thread until it returns. */
    if (window->hwnd)
    {
        DestroyWindow( window->hwnd );
        window->hwnd = NULL;
    }
    TlsSetValue( window_tls, NULL );
    ICoreWindow_Release( iface );
}

HRESULT core_window_fullscreen( struct core_window *window, enum core_window_fullscreen_operation operation )
{
    MONITORINFO info = { .cbSize = sizeof(info) };
    LONG style;

    if (!window->hwnd) return RO_E_CLOSED;
    if (operation == core_window_enter_fullscreen && !window->fullscreen)
    {
        window->fullscreen_placement.length = sizeof(window->fullscreen_placement);
        if (!GetWindowPlacement(window->hwnd, &window->fullscreen_placement) ||
            !GetMonitorInfoW(MonitorFromWindow(window->hwnd, MONITOR_DEFAULTTONEAREST), &info)) return S_FALSE;
        style = GetWindowLongW(window->hwnd, GWL_STYLE);
        SetWindowLongW(window->hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        if (!SetWindowPos(window->hwnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
                info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top,
                SWP_NOACTIVATE | SWP_FRAMECHANGED))
        {
            SetWindowLongW(window->hwnd, GWL_STYLE, style);
            return S_FALSE;
        }
        window->fullscreen_style = style;
        window->fullscreen = TRUE;
    }
    else if (operation == core_window_leave_fullscreen && window->fullscreen)
    {
        SetWindowLongW(window->hwnd, GWL_STYLE, window->fullscreen_style);
        if (!SetWindowPlacement(window->hwnd, &window->fullscreen_placement)) return HRESULT_FROM_WIN32(GetLastError());
        SetWindowPos(window->hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        window->fullscreen = FALSE;
    }
    return window->fullscreen ? S_OK : S_FALSE;
}

HRESULT WINAPI __wine_core_window_fullscreen( ICoreWindow *iface, int operation, boolean *result )
{
    struct core_window *window;
    DWORD_PTR response;
    DWORD error;
    HRESULT hr;

    if (!iface || !result) return E_POINTER;
    *result = FALSE;
    if (operation < core_window_query_fullscreen || operation > core_window_leave_fullscreen) return E_INVALIDARG;
    window = impl_from_window( iface );

    if (GetCurrentThreadId() == window->thread_id)
        hr = core_window_fullscreen( window, operation );
    else
    {
        HWND hwnd = window->hwnd;

        if (!hwnd) return RO_E_CLOSED;
        /* ApplicationView can be called from a worker. Keep window styles,
         * placement, and synchronous window notifications on the owner thread. */
        SetLastError( ERROR_SUCCESS );
        if (!SendMessageTimeoutW( hwnd, WM_WINE_UWP_FULLSCREEN, operation, 0, SMTO_ERRORONEXIT, INFINITE, &response ))
        {
            error = GetLastError();
            return error ? HRESULT_FROM_WIN32(error) : RO_E_CLOSED;
        }
        hr = (HRESULT)response;
    }
    if (FAILED(hr)) return hr;
    *result = hr == S_OK;
    return S_OK;
}

HRESULT WINAPI __wine_set_core_window_min_size( ICoreWindow *iface, const Size *size )
{
    struct core_window *window;
    if (!iface || !size) return E_POINTER;
    window = impl_from_window( iface );
    if (GetCurrentThreadId() != window->thread_id || current_window() != window) return RPC_E_WRONG_THREAD;
    if (!isfinite(size->Width) || !isfinite(size->Height) || size->Width < 0 || size->Height < 0 ||
        size->Width > 32767 || size->Height > 32767) return E_INVALIDARG;
    window->min_size = *size;
    return S_OK;
}

BOOL core_window_get_outer_rect( HWND hwnd, Size size, RECT *rect )
{
    UINT dpi = GetDpiForWindow( hwnd );

    if (!dpi) return FALSE;
    SetRect( rect, 0, 0, lround( size.Width * dpi / 96.0 ), lround( size.Height * dpi / 96.0 ) );
    return AdjustWindowRectExForDpi( rect, GetWindowLongW( hwnd, GWL_STYLE ), FALSE,
                                    GetWindowLongW( hwnd, GWL_EXSTYLE ), dpi );
}

HRESULT core_window_resize( struct core_window *window, Size size )
{
    HWND hwnd = window->hwnd;
    MONITORINFO monitor = { .cbSize = sizeof(monitor) };
    RECT rect, bounds;
    LONG x, y, width, height;

    if (!hwnd) return RO_E_CLOSED;
    if (!isfinite(size.Width) || !isfinite(size.Height) ||
        size.Width < window->min_size.Width || size.Height < window->min_size.Height ||
        size.Width <= 0 || size.Height <= 0 || size.Width > 32767 || size.Height > 32767 ||
        window->fullscreen || IsZoomed( hwnd )) return S_FALSE;
    if (!core_window_get_outer_rect( hwnd, size, &rect ) || !GetWindowRect( hwnd, &bounds ) ||
        !GetMonitorInfoW( MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST ), &monitor )) return S_FALSE;
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    if (width > monitor.rcWork.right - monitor.rcWork.left ||
        height > monitor.rcWork.bottom - monitor.rcWork.top) return S_FALSE;

    x = max( monitor.rcWork.left, min( bounds.left, monitor.rcWork.right - width ) );
    y = max( monitor.rcWork.top, min( bounds.top, monitor.rcWork.bottom - height ) );
    return SetWindowPos( hwnd, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE ) ? S_OK : S_FALSE;
}

HRESULT WINAPI __wine_resize_core_window( ICoreWindow *iface, const Size *size, boolean *success )
{
    struct core_window *window;
    DWORD_PTR response;
    UINT32 width, height;
    HRESULT hr;
    HWND hwnd;

    if (!iface || !size || !success) return E_POINTER;
    *success = FALSE;
    window = impl_from_window( iface );
    if (GetCurrentThreadId() == window->thread_id)
        hr = core_window_resize( window, *size );
    else
    {
        if (!(hwnd = window->hwnd)) return RO_E_CLOSED;
        /* Pass the dimensions by value and resize on the window's owner thread. */
        memcpy( &width, &size->Width, sizeof(width) );
        memcpy( &height, &size->Height, sizeof(height) );
        SetLastError( ERROR_SUCCESS );
        if (!SendMessageTimeoutW( hwnd, WM_WINE_UWP_RESIZE, width, height,
                                  SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 5000, &response ))
        {
            DWORD error = GetLastError();
            if (error == ERROR_TIMEOUT || (!error && IsWindow( hwnd ))) return S_OK;
            if (!IsWindow( hwnd )) return RO_E_CLOSED;
            return HRESULT_FROM_WIN32( error );
        }
        hr = (HRESULT)response;
    }

    if (FAILED(hr)) return hr;
    *success = hr == S_OK;
    return S_OK;
}

struct window_statics
{
    IActivationFactory IActivationFactory_iface;
    ICoreWindowStatic ICoreWindowStatic_iface;
    LONG ref;
};
static HRESULT WINAPI window_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct window_statics *statics = CONTAINING_RECORD( iface, struct window_statics, IActivationFactory_iface );
    TRACE("CoreWindow factory iid %s\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
        *out = &statics->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_ICoreWindowStatic ))
        *out = &statics->ICoreWindowStatic_iface;
    if (!*out) return E_NOINTERFACE;
    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}
static ULONG WINAPI window_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &CONTAINING_RECORD( iface, struct window_statics, IActivationFactory_iface )->ref );
}
static ULONG WINAPI window_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &CONTAINING_RECORD( iface, struct window_statics, IActivationFactory_iface )->ref );
}
static HRESULT WINAPI window_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    return E_NOTIMPL;
}
static HRESULT WINAPI window_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl window_factory_vtbl =
{
    window_factory_QueryInterface, window_factory_AddRef, window_factory_Release,
    window_factory_GetIids, window_factory_GetRuntimeClassName, window_factory_GetTrustLevel,
    window_factory_ActivateInstance
};
DEFINE_IINSPECTABLE( window_static, ICoreWindowStatic, struct window_statics, IActivationFactory_iface )
static HRESULT WINAPI window_static_GetForCurrentThread( ICoreWindowStatic *iface, ICoreWindow **out )
{
    struct core_window *window;
    if (!out) return E_POINTER;
    *out = NULL;
    if ((window = current_window()))
    {
        *out = &window->ICoreWindow_iface;
        ICoreWindow_AddRef( *out );
    }
    return S_OK;
}
static const ICoreWindowStaticVtbl window_static_vtbl =
{
    window_static_QueryInterface, window_static_AddRef, window_static_Release,
    window_static_GetIids, window_static_GetRuntimeClassName, window_static_GetTrustLevel,
    window_static_GetForCurrentThread
};
static struct window_statics window_statics = {{&window_factory_vtbl}, {&window_static_vtbl}, 1};
IActivationFactory *core_window_factory = &window_statics.IActivationFactory_iface;
