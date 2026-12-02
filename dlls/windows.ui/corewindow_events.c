/* CoreWindow translation of Win32 messages into WinRT events.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include "winuser.h"
#include "corewindow_private.h"
#include "wine/debug.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(ui);

static const WPARAM mouse_button_mask = MK_LBUTTON | MK_RBUTTON | MK_MBUTTON |
                                        MK_XBUTTON1 | MK_XBUTTON2;

static WPARAM pressed_mouse_button( UINT message, WPARAM wparam )
{
    switch (message)
    {
        case WM_LBUTTONDOWN: return MK_LBUTTON;
        case WM_RBUTTONDOWN: return MK_RBUTTON;
        case WM_MBUTTONDOWN: return MK_MBUTTON;
        case WM_XBUTTONDOWN: return HIWORD(wparam) == XBUTTON1 ? MK_XBUTTON1 : MK_XBUTTON2;
        default: return 0;
    }
}

struct pointer_point
{
    IPointerPoint IPointerPoint_iface;
    WPARAM buttons;
    UINT message;
    LONG ref;
    Point position;
    boolean contact;
    UINT64 timestamp;
};
static struct pointer_point *impl_from_point( IPointerPoint *iface )
{
    return CONTAINING_RECORD( iface, struct pointer_point, IPointerPoint_iface );
}
static HRESULT WINAPI point_QueryInterface( IPointerPoint *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPointerPoint ))
        *out = iface;
    else return E_NOINTERFACE;
    IPointerPoint_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI point_AddRef( IPointerPoint *iface ) { return InterlockedIncrement( &impl_from_point( iface )->ref ); }
static ULONG WINAPI point_Release( IPointerPoint *iface )
{
    struct pointer_point *point = impl_from_point( iface );
    ULONG ref = InterlockedDecrement( &point->ref );
    if (!ref) free( point );
    return ref;
}
static HRESULT WINAPI point_GetIids( IPointerPoint *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI point_GetRuntimeClassName( IPointerPoint *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI point_GetTrustLevel( IPointerPoint *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
struct pointer_device
{
    IPointerDevice IPointerDevice_iface;
    LONG ref;
};

struct pointer_properties
{
    IPointerPointProperties IPointerPointProperties_iface;
    LONG ref;
    WPARAM buttons;
    UINT message;
};

#define DEFINE_POINTER_OBJECT(prefix, type, object, iid) \
static object *impl_from_##type( type *iface ) { return CONTAINING_RECORD( iface, object, type##_iface ); } \
static HRESULT WINAPI prefix##_QueryInterface( type *iface, REFIID riid, void **out ) \
{ \
    if (!out) return E_POINTER; \
    *out = NULL; \
    if (!IsEqualGUID( riid, &IID_IUnknown ) && !IsEqualGUID( riid, &IID_IInspectable ) && \
        !IsEqualGUID( riid, &iid )) return E_NOINTERFACE; \
    *out = iface; \
    InterlockedIncrement( &impl_from_##type( iface )->ref ); \
    return S_OK; \
} \
static ULONG WINAPI prefix##_AddRef( type *iface ) { return InterlockedIncrement( &impl_from_##type( iface )->ref ); } \
static ULONG WINAPI prefix##_Release( type *iface ) \
{ \
    object *obj = impl_from_##type( iface ); \
    ULONG ref = InterlockedDecrement( &obj->ref ); \
    if (!ref) free( obj ); \
    return ref; \
} \
static HRESULT WINAPI prefix##_GetIids( type *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; } \
static HRESULT WINAPI prefix##_GetRuntimeClassName( type *iface, HSTRING *name ) { return E_NOTIMPL; } \
static HRESULT WINAPI prefix##_GetTrustLevel( type *iface, TrustLevel *level ) \
{ \
    if (!level) return E_POINTER; \
    *level = BaseTrust; \
    return S_OK; \
}

DEFINE_POINTER_OBJECT( device, IPointerDevice, struct pointer_device, IID_IPointerDevice )
DEFINE_POINTER_OBJECT( properties, IPointerPointProperties, struct pointer_properties, IID_IPointerPointProperties )

static HRESULT WINAPI device_get_type( IPointerDevice *iface, PointerDeviceType *value )
{
    if (!value) return E_POINTER;
    *value = PointerDeviceType_Mouse;
    return S_OK;
}
static HRESULT WINAPI device_get_integrated( IPointerDevice *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI device_get_contacts( IPointerDevice *iface, UINT32 *value ) { return E_NOTIMPL; }
static HRESULT WINAPI device_get_physical( IPointerDevice *iface, Rect *value ) { return E_NOTIMPL; }
static HRESULT WINAPI device_get_screen( IPointerDevice *iface, Rect *value ) { return E_NOTIMPL; }
static HRESULT WINAPI device_get_usages( IPointerDevice *iface, IVectorView_PointerDeviceUsage * *value ) { return E_NOTIMPL; }
static const IPointerDeviceVtbl device_vtbl =
{
    device_QueryInterface, device_AddRef, device_Release, device_GetIids, device_GetRuntimeClassName,
    device_GetTrustLevel, device_get_type, device_get_integrated, device_get_contacts,
    device_get_physical, device_get_screen, device_get_usages
};
static HRESULT WINAPI properties_get_pressure( IPointerPointProperties *iface, FLOAT *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_inverted( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_eraser( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_orientation( IPointerPointProperties *iface, FLOAT *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_xtilt( IPointerPointProperties *iface, FLOAT *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_ytilt( IPointerPointProperties *iface, FLOAT *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_twist( IPointerPointProperties *iface, FLOAT *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_contact( IPointerPointProperties *iface, Rect *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_contact_raw( IPointerPointProperties *iface, Rect *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_confidence( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_left( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!(impl_from_IPointerPointProperties( iface )->buttons & MK_LBUTTON);
    return S_OK;
}
static HRESULT WINAPI properties_get_right( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!(impl_from_IPointerPointProperties( iface )->buttons & MK_RBUTTON);
    return S_OK;
}
static HRESULT WINAPI properties_get_middle( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!(impl_from_IPointerPointProperties( iface )->buttons & MK_MBUTTON);
    return S_OK;
}
static HRESULT WINAPI properties_get_wheel( IPointerPointProperties *iface, INT32 *value )
{
    struct pointer_properties *properties = impl_from_IPointerPointProperties(iface);
    if (!value) return E_POINTER;
    *value = properties->message == WM_MOUSEWHEEL || properties->message == WM_MOUSEHWHEEL ? (short)HIWORD(properties->buttons) : 0;
    return S_OK;
}
static HRESULT WINAPI properties_get_horizontal( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IPointerPointProperties(iface)->message == WM_MOUSEHWHEEL;
    return S_OK;
}
static HRESULT WINAPI properties_get_primary( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_range( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_canceled( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_barrel( IPointerPointProperties *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_get_x1( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!(impl_from_IPointerPointProperties( iface )->buttons & MK_XBUTTON1);
    return S_OK;
}
static HRESULT WINAPI properties_get_x2( IPointerPointProperties *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!(impl_from_IPointerPointProperties( iface )->buttons & MK_XBUTTON2);
    return S_OK;
}
static HRESULT WINAPI properties_get_update( IPointerPointProperties *iface, PointerUpdateKind *value )
{
    const struct pointer_properties *properties = impl_from_IPointerPointProperties( iface );

    if (!value) return E_POINTER;
    switch (properties->message)
    {
        case WM_LBUTTONDOWN: *value = PointerUpdateKind_LeftButtonPressed; break;
        case WM_LBUTTONUP: *value = PointerUpdateKind_LeftButtonReleased; break;
        case WM_RBUTTONDOWN: *value = PointerUpdateKind_RightButtonPressed; break;
        case WM_RBUTTONUP: *value = PointerUpdateKind_RightButtonReleased; break;
        case WM_MBUTTONDOWN: *value = PointerUpdateKind_MiddleButtonPressed; break;
        case WM_MBUTTONUP: *value = PointerUpdateKind_MiddleButtonReleased; break;
        case WM_XBUTTONDOWN:
            *value = HIWORD(properties->buttons) == XBUTTON1 ? PointerUpdateKind_XButton1Pressed :
                                                              PointerUpdateKind_XButton2Pressed;
            break;
        case WM_XBUTTONUP:
            *value = HIWORD(properties->buttons) == XBUTTON1 ? PointerUpdateKind_XButton1Released :
                                                              PointerUpdateKind_XButton2Released;
            break;
        default: *value = PointerUpdateKind_Other; break;
    }
    return S_OK;
}
static HRESULT WINAPI properties_has_usage( IPointerPointProperties *iface, UINT32 page, UINT32 id, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI properties_usage( IPointerPointProperties *iface, UINT32 page, UINT32 id, INT32 *value ) { return E_NOTIMPL; }
static const IPointerPointPropertiesVtbl properties_vtbl =
{
    properties_QueryInterface, properties_AddRef, properties_Release, properties_GetIids,
    properties_GetRuntimeClassName, properties_GetTrustLevel,
    properties_get_pressure, properties_get_inverted, properties_get_eraser, properties_get_orientation, properties_get_xtilt, properties_get_ytilt, properties_get_twist, properties_get_contact, properties_get_contact_raw, properties_get_confidence, properties_get_left, properties_get_right, properties_get_middle, properties_get_wheel, properties_get_horizontal, properties_get_primary, properties_get_range, properties_get_canceled, properties_get_barrel, properties_get_x1, properties_get_x2, properties_get_update,
    properties_has_usage, properties_usage
};
static HRESULT WINAPI point_get_PointerDevice( IPointerPoint *iface, IPointerDevice **value )
{
    struct pointer_device *device;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(device = calloc( 1, sizeof(*device) ))) return E_OUTOFMEMORY;
    device->IPointerDevice_iface.lpVtbl = &device_vtbl;
    device->ref = 1;
    *value = &device->IPointerDevice_iface;
    return S_OK;
}
static HRESULT WINAPI point_get_Position( IPointerPoint *iface, Point *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_point( iface )->position;
    return S_OK;
}
static HRESULT WINAPI point_get_RawPosition( IPointerPoint *iface, Point *value ) { return point_get_Position( iface, value ); }
static HRESULT WINAPI point_get_pointer_id( IPointerPoint *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = 1;
    return S_OK;
}
static HRESULT WINAPI point_get_FrameId( IPointerPoint *iface, UINT32 *value ) { return E_NOTIMPL; }
static HRESULT WINAPI point_get_Timestamp( IPointerPoint *iface, UINT64 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_point( iface )->timestamp * 1000;
    return S_OK;
}
static HRESULT WINAPI point_get_IsInContact( IPointerPoint *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_point( iface )->contact;
    return S_OK;
}
static HRESULT WINAPI point_get_Properties( IPointerPoint *iface, IPointerPointProperties **value )
{
    struct pointer_properties *properties;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(properties = calloc( 1, sizeof(*properties) ))) return E_OUTOFMEMORY;
    properties->IPointerPointProperties_iface.lpVtbl = &properties_vtbl;
    properties->ref = 1;
    properties->buttons = impl_from_point( iface )->buttons;
    properties->message = impl_from_point( iface )->message;
    *value = &properties->IPointerPointProperties_iface;
    return S_OK;
}
static const IPointerPointVtbl point_vtbl =
{
    point_QueryInterface, point_AddRef, point_Release, point_GetIids, point_GetRuntimeClassName,
    point_GetTrustLevel, point_get_PointerDevice, point_get_Position, point_get_RawPosition,
    point_get_pointer_id, point_get_FrameId, point_get_Timestamp, point_get_IsInContact, point_get_Properties
};

struct event_args
{
    ICoreWindowEventArgs ICoreWindowEventArgs_iface;
    IKeyEventArgs IKeyEventArgs_iface;
    ICharacterReceivedEventArgs ICharacterReceivedEventArgs_iface;
    IAcceleratorKeyEventArgs IAcceleratorKeyEventArgs_iface;
    IAcceleratorKeyEventArgs2 IAcceleratorKeyEventArgs2_iface;
    IPointerEventArgs IPointerEventArgs_iface;
    IWindowSizeChangedEventArgs IWindowSizeChangedEventArgs_iface;
    IWindowActivatedEventArgs IWindowActivatedEventArgs_iface;
    IVisibilityChangedEventArgs IVisibilityChangedEventArgs_iface;
    IInputEnabledEventArgs IInputEnabledEventArgs_iface;
    LONG ref;
    enum core_window_event_kind kind;
    boolean handled;
    WPARAM wparam;
    LPARAM lparam;
    UINT64 timestamp;
    UINT message;
};
static struct event_args *impl_from_event( ICoreWindowEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct event_args, ICoreWindowEventArgs_iface );
}
static HRESULT WINAPI event_QueryInterface( ICoreWindowEventArgs *iface, REFIID iid, void **out )
{
    struct event_args *args = impl_from_event( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreWindowEventArgs )) *out = iface;
    else if (args->kind == CORE_WINDOW_ACCELERATOR && IsEqualGUID(iid, &IID_IAcceleratorKeyEventArgs)) *out = &args->IAcceleratorKeyEventArgs_iface;
    else if (args->kind == CORE_WINDOW_ACCELERATOR && IsEqualGUID(iid, &IID_IAcceleratorKeyEventArgs2)) *out = &args->IAcceleratorKeyEventArgs2_iface;
    else if (args->kind == CORE_WINDOW_CHARACTER_RECEIVED && IsEqualGUID( iid, &IID_ICharacterReceivedEventArgs )) *out = &args->ICharacterReceivedEventArgs_iface;
    else if ((args->kind == CORE_WINDOW_KEY_DOWN || args->kind == CORE_WINDOW_KEY_UP) && IsEqualGUID( iid, &IID_IKeyEventArgs )) *out = &args->IKeyEventArgs_iface;
    else if ((args->kind == CORE_WINDOW_POINTER_PRESSED || args->kind == CORE_WINDOW_POINTER_MOVED ||
            args->kind == CORE_WINDOW_POINTER_RELEASED || args->kind == CORE_WINDOW_POINTER_EXITED ||
            args->kind == CORE_WINDOW_POINTER_ENTERED || args->kind == CORE_WINDOW_POINTER_CAPTURE_LOST ||
            args->kind == CORE_WINDOW_POINTER_WHEEL) &&
            IsEqualGUID( iid, &IID_IPointerEventArgs )) *out = &args->IPointerEventArgs_iface;
    else if (args->kind == CORE_WINDOW_SIZE_CHANGED && IsEqualGUID( iid, &IID_IWindowSizeChangedEventArgs )) *out = &args->IWindowSizeChangedEventArgs_iface;
    else if (args->kind == CORE_WINDOW_ACTIVATED && IsEqualGUID( iid, &IID_IWindowActivatedEventArgs )) *out = &args->IWindowActivatedEventArgs_iface;
    else if (args->kind == CORE_WINDOW_VISIBILITY_CHANGED && IsEqualGUID( iid, &IID_IVisibilityChangedEventArgs )) *out = &args->IVisibilityChangedEventArgs_iface;
    else if (args->kind == CORE_WINDOW_INPUT_ENABLED && IsEqualGUID( iid, &IID_IInputEnabledEventArgs ))
        *out = &args->IInputEnabledEventArgs_iface;
    if (!*out) return E_NOINTERFACE;
    ICoreWindowEventArgs_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI event_AddRef( ICoreWindowEventArgs *iface ) { return InterlockedIncrement( &impl_from_event( iface )->ref ); }
static ULONG WINAPI event_Release( ICoreWindowEventArgs *iface )
{
    struct event_args *args = impl_from_event( iface );
    ULONG ref = InterlockedDecrement( &args->ref );
    if (!ref) free( args );
    return ref;
}
static HRESULT WINAPI event_GetIids( ICoreWindowEventArgs *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI event_GetRuntimeClassName( ICoreWindowEventArgs *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI event_GetTrustLevel( ICoreWindowEventArgs *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI event_get_Handled( ICoreWindowEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_event( iface )->handled;
    return S_OK;
}
static HRESULT WINAPI event_put_Handled( ICoreWindowEventArgs *iface, boolean value )
{
    impl_from_event( iface )->handled = value;
    return S_OK;
}
static const ICoreWindowEventArgsVtbl event_vtbl =
{
    event_QueryInterface, event_AddRef, event_Release, event_GetIids, event_GetRuntimeClassName,
    event_GetTrustLevel, event_get_Handled, event_put_Handled
};

DEFINE_IINSPECTABLE( key_args, IKeyEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI key_args_get_VirtualKey( IKeyEventArgs *iface, VirtualKey *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_IKeyEventArgs( iface )->wparam;
    return S_OK;
}
static HRESULT WINAPI key_args_get_KeyStatus( IKeyEventArgs *iface, CorePhysicalKeyStatus *value )
{
    LPARAM bits = impl_from_IKeyEventArgs( iface )->lparam;
    if (!value) return E_POINTER;
    value->RepeatCount = LOWORD( bits );
    value->ScanCode = (bits >> 16) & 0xff;
    value->IsExtendedKey = !!(bits & (1u << 24));
    value->IsMenuKeyDown = !!(bits & (1u << 29));
    value->WasKeyDown = !!(bits & (1u << 30));
    value->IsKeyReleased = !!(bits & (1u << 31));
    return S_OK;
}
static const IKeyEventArgsVtbl key_args_vtbl =
{
    key_args_QueryInterface, key_args_AddRef, key_args_Release, key_args_GetIids,
    key_args_GetRuntimeClassName, key_args_GetTrustLevel, key_args_get_VirtualKey, key_args_get_KeyStatus
};

DEFINE_IINSPECTABLE(accelerator_args2, IAcceleratorKeyEventArgs2, struct event_args, ICoreWindowEventArgs_iface)
static HRESULT WINAPI accelerator_args2_get_DeviceId(IAcceleratorKeyEventArgs2 *iface, HSTRING *value)
{
    if (!value) return E_POINTER;
    /* Keyboard messages do not identify a particular physical input device. */
    *value = NULL;
    return S_OK;
}
static const IAcceleratorKeyEventArgs2Vtbl accelerator_args2_vtbl =
{
    accelerator_args2_QueryInterface, accelerator_args2_AddRef, accelerator_args2_Release,
    accelerator_args2_GetIids, accelerator_args2_GetRuntimeClassName, accelerator_args2_GetTrustLevel,
    accelerator_args2_get_DeviceId
};

DEFINE_IINSPECTABLE(accelerator_args, IAcceleratorKeyEventArgs, struct event_args, ICoreWindowEventArgs_iface)
static HRESULT WINAPI accelerator_args_get_EventType(IAcceleratorKeyEventArgs *iface, CoreAcceleratorKeyEventType *value)
{
    UINT message = impl_from_IAcceleratorKeyEventArgs(iface)->message;
    if (!value) return E_POINTER;
    switch (message) {
    case WM_KEYDOWN: *value = CoreAcceleratorKeyEventType_KeyDown; break;
    case WM_KEYUP: *value = CoreAcceleratorKeyEventType_KeyUp; break;
    case WM_SYSKEYDOWN: *value = CoreAcceleratorKeyEventType_SystemKeyDown; break;
    case WM_SYSKEYUP: *value = CoreAcceleratorKeyEventType_SystemKeyUp; break;
    case WM_SYSCHAR: *value = CoreAcceleratorKeyEventType_SystemCharacter; break;
    default: *value = CoreAcceleratorKeyEventType_Character; break;
    }
    return S_OK;
}
static HRESULT WINAPI accelerator_args_get_VirtualKey(IAcceleratorKeyEventArgs *iface, VirtualKey *value)
{ if (!value) return E_POINTER; *value = impl_from_IAcceleratorKeyEventArgs(iface)->wparam; return S_OK; }
static HRESULT WINAPI accelerator_args_get_KeyStatus(IAcceleratorKeyEventArgs *iface, CorePhysicalKeyStatus *value)
{ return key_args_get_KeyStatus(&impl_from_IAcceleratorKeyEventArgs(iface)->IKeyEventArgs_iface, value); }
static const IAcceleratorKeyEventArgsVtbl accelerator_args_vtbl = {accelerator_args_QueryInterface, accelerator_args_AddRef,
    accelerator_args_Release, accelerator_args_GetIids, accelerator_args_GetRuntimeClassName, accelerator_args_GetTrustLevel,
    accelerator_args_get_EventType, accelerator_args_get_VirtualKey, accelerator_args_get_KeyStatus};

DEFINE_IINSPECTABLE( character_args, ICharacterReceivedEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI character_args_get_KeyCode(ICharacterReceivedEventArgs *iface, UINT32 *value)
{ if (!value) return E_POINTER; *value = impl_from_ICharacterReceivedEventArgs(iface)->wparam; return S_OK; }
static HRESULT WINAPI character_args_get_KeyStatus(ICharacterReceivedEventArgs *iface, CorePhysicalKeyStatus *value)
{
    struct event_args *args = impl_from_ICharacterReceivedEventArgs(iface);
    return key_args_get_KeyStatus(&args->IKeyEventArgs_iface, value);
}
static const ICharacterReceivedEventArgsVtbl character_args_vtbl = {character_args_QueryInterface, character_args_AddRef,
    character_args_Release, character_args_GetIids, character_args_GetRuntimeClassName, character_args_GetTrustLevel,
    character_args_get_KeyCode, character_args_get_KeyStatus};

DEFINE_IINSPECTABLE( pointer_args, IPointerEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI pointer_args_get_CurrentPoint( IPointerEventArgs *iface, IPointerPoint **out )
{
    struct event_args *args = impl_from_IPointerEventArgs( iface );
    struct pointer_point *point;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(point = calloc( 1, sizeof(*point) ))) return E_OUTOFMEMORY;
    point->IPointerPoint_iface.lpVtbl = &point_vtbl;
    point->buttons = args->wparam;
    point->message = args->message;
    point->ref = 1;
    point->position.X = (short)LOWORD( args->lparam );
    point->position.Y = (short)HIWORD( args->lparam );
    point->contact = !!(args->wparam & mouse_button_mask);
    point->timestamp = args->timestamp;
    *out = &point->IPointerPoint_iface;
    return S_OK;
}
static HRESULT WINAPI pointer_args_get_KeyModifiers( IPointerEventArgs *iface, VirtualKeyModifiers *value )
{
    WPARAM keys = impl_from_IPointerEventArgs( iface )->wparam;
    if (!value) return E_POINTER;
    *value = VirtualKeyModifiers_None;
    if (keys & MK_CONTROL) *value |= VirtualKeyModifiers_Control;
    if (keys & MK_SHIFT) *value |= VirtualKeyModifiers_Shift;
    if (GetKeyState( VK_MENU ) & 0x8000) *value |= VirtualKeyModifiers_Menu;
    return S_OK;
}
static HRESULT WINAPI pointer_args_GetIntermediatePoints( IPointerEventArgs *iface, IVector_PointerPoint **value ) { return E_NOTIMPL; }
static const IPointerEventArgsVtbl pointer_args_vtbl =
{
    pointer_args_QueryInterface, pointer_args_AddRef, pointer_args_Release, pointer_args_GetIids,
    pointer_args_GetRuntimeClassName, pointer_args_GetTrustLevel, pointer_args_get_CurrentPoint,
    pointer_args_get_KeyModifiers, pointer_args_GetIntermediatePoints
};

DEFINE_IINSPECTABLE( size_args, IWindowSizeChangedEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI size_args_get_Size( IWindowSizeChangedEventArgs *iface, Size *value )
{
    LPARAM size = impl_from_IWindowSizeChangedEventArgs( iface )->lparam;
    if (!value) return E_POINTER;
    value->Width = LOWORD( size );
    value->Height = HIWORD( size );
    return S_OK;
}
static const IWindowSizeChangedEventArgsVtbl size_args_vtbl =
{
    size_args_QueryInterface, size_args_AddRef, size_args_Release, size_args_GetIids,
    size_args_GetRuntimeClassName, size_args_GetTrustLevel, size_args_get_Size
};
DEFINE_IINSPECTABLE( activated_args, IWindowActivatedEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI activated_args_get_WindowActivationState( IWindowActivatedEventArgs *iface, CoreWindowActivationState *value )
{
    WPARAM state = LOWORD(impl_from_IWindowActivatedEventArgs(iface)->wparam);
    if (!value) return E_POINTER;
    *value = state == WA_INACTIVE ? CoreWindowActivationState_Deactivated :
            state == WA_CLICKACTIVE ? CoreWindowActivationState_PointerActivated : CoreWindowActivationState_CodeActivated;
    return S_OK;
}
static const IWindowActivatedEventArgsVtbl activated_args_vtbl = {activated_args_QueryInterface, activated_args_AddRef,
    activated_args_Release, activated_args_GetIids, activated_args_GetRuntimeClassName, activated_args_GetTrustLevel,
    activated_args_get_WindowActivationState};
DEFINE_IINSPECTABLE( visibility_args, IVisibilityChangedEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI visibility_args_get_Visible( IVisibilityChangedEventArgs *iface, boolean *value )
{ if (!value) return E_POINTER; *value = !!impl_from_IVisibilityChangedEventArgs(iface)->wparam; return S_OK; }
static const IVisibilityChangedEventArgsVtbl visibility_args_vtbl = {visibility_args_QueryInterface, visibility_args_AddRef,
    visibility_args_Release, visibility_args_GetIids, visibility_args_GetRuntimeClassName, visibility_args_GetTrustLevel,
    visibility_args_get_Visible};

DEFINE_IINSPECTABLE( input_enabled_args, IInputEnabledEventArgs, struct event_args, ICoreWindowEventArgs_iface )
static HRESULT WINAPI input_enabled_args_get_InputEnabled( IInputEnabledEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = !!impl_from_IInputEnabledEventArgs( iface )->wparam;
    return S_OK;
}
static const IInputEnabledEventArgsVtbl input_enabled_args_vtbl =
{
    input_enabled_args_QueryInterface, input_enabled_args_AddRef, input_enabled_args_Release,
    input_enabled_args_GetIids, input_enabled_args_GetRuntimeClassName, input_enabled_args_GetTrustLevel,
    input_enabled_args_get_InputEnabled
};

static BOOL dispatch_event( struct core_window *window, enum core_window_event_kind kind, UINT message, WPARAM wparam, LPARAM lparam )
{
    struct window_event *entry;
    struct window_event **snapshot;
    struct event_args *args;
    unsigned int count = 0, i = 0;
    BOOL handled;

    AcquireSRWLockShared(&window->event_lock);
    LIST_FOR_EACH_ENTRY( entry, &window->events, struct window_event, entry ) if (entry->kind == kind) ++count;
    if (!count || !(snapshot = calloc(count, sizeof(*snapshot))))
    {
        ReleaseSRWLockShared(&window->event_lock);
        return FALSE;
    }
    LIST_FOR_EACH_ENTRY(entry, &window->events, struct window_event, entry)
    {
        if (entry->kind != kind) continue;
        InterlockedIncrement(&entry->ref);
        snapshot[i++] = entry;
    }
    ReleaseSRWLockShared(&window->event_lock);
    if (!(args = calloc(1, sizeof(*args))))
    {
        for (i = 0; i < count; ++i) core_window_event_release(snapshot[i]);
        free(snapshot);
        return FALSE;
    }
    args->ICoreWindowEventArgs_iface.lpVtbl = &event_vtbl;
    args->IKeyEventArgs_iface.lpVtbl = &key_args_vtbl;
    args->IAcceleratorKeyEventArgs_iface.lpVtbl = &accelerator_args_vtbl;
    args->IAcceleratorKeyEventArgs2_iface.lpVtbl = &accelerator_args2_vtbl;
    args->ICharacterReceivedEventArgs_iface.lpVtbl = &character_args_vtbl;
    args->IPointerEventArgs_iface.lpVtbl = &pointer_args_vtbl;
    args->IWindowSizeChangedEventArgs_iface.lpVtbl = &size_args_vtbl;
    args->IWindowActivatedEventArgs_iface.lpVtbl = &activated_args_vtbl;
    args->IVisibilityChangedEventArgs_iface.lpVtbl = &visibility_args_vtbl;
    args->IInputEnabledEventArgs_iface.lpVtbl = &input_enabled_args_vtbl;
    args->ref = 1;
    args->kind = kind;
    args->message = message;
    args->wparam = wparam;
    args->lparam = lparam;
    args->timestamp = (DWORD)GetMessageTime();
    for (i = 0; i < count; ++i)
    {
        IUnknown *handler;
        HRESULT hr;

        entry = snapshot[i];
        if (entry->reference)
        {
            hr = IAgileReference_Resolve(entry->reference, entry->iid, (void **)&handler);
            if (FAILED(hr))
            {
                WARN("Cannot resolve CoreWindow event %u: %#lx.\n", kind, hr);
                core_window_event_release(entry);
                continue;
            }
        }
        else
        {
            handler = entry->handler;
            IUnknown_AddRef(handler);
        }
        if (kind == CORE_WINDOW_CLOSED) hr = ITypedEventHandler_CoreWindow_CoreWindowEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_CoreWindowEventArgs *)handler, &window->ICoreWindow_iface,
                &args->ICoreWindowEventArgs_iface );
        else if (kind == CORE_WINDOW_ACCELERATOR) hr = ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs_Invoke(
                (ITypedEventHandler_CoreDispatcher_AcceleratorKeyEventArgs *)handler, &window->dispatcher,
                &args->IAcceleratorKeyEventArgs_iface );
        else if (kind == CORE_WINDOW_RESIZE_STARTED || kind == CORE_WINDOW_RESIZE_COMPLETED)
            hr = ITypedEventHandler_CoreWindow_IInspectable_Invoke(
                (ITypedEventHandler_CoreWindow_IInspectable *)handler, &window->ICoreWindow_iface, NULL );
        else if (kind == CORE_WINDOW_CHARACTER_RECEIVED) hr = ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_CharacterReceivedEventArgs *)handler, &window->ICoreWindow_iface,
                &args->ICharacterReceivedEventArgs_iface );
        else if (kind == CORE_WINDOW_KEY_DOWN || kind == CORE_WINDOW_KEY_UP) hr = ITypedEventHandler_CoreWindow_KeyEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_KeyEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IKeyEventArgs_iface );
        else if (kind == CORE_WINDOW_POINTER_PRESSED || kind == CORE_WINDOW_POINTER_MOVED ||
                kind == CORE_WINDOW_POINTER_RELEASED || kind == CORE_WINDOW_POINTER_EXITED || kind == CORE_WINDOW_POINTER_ENTERED ||
                 kind == CORE_WINDOW_POINTER_CAPTURE_LOST || kind == CORE_WINDOW_POINTER_WHEEL) hr = ITypedEventHandler_CoreWindow_PointerEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_PointerEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IPointerEventArgs_iface );
        else if (kind == CORE_WINDOW_ACTIVATED) hr = ITypedEventHandler_CoreWindow_WindowActivatedEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_WindowActivatedEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IWindowActivatedEventArgs_iface );
        else if (kind == CORE_WINDOW_INPUT_ENABLED) hr = ITypedEventHandler_CoreWindow_InputEnabledEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_InputEnabledEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IInputEnabledEventArgs_iface );
        else if (kind == CORE_WINDOW_VISIBILITY_CHANGED) hr = ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_VisibilityChangedEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IVisibilityChangedEventArgs_iface );
        else hr = ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs_Invoke(
                (ITypedEventHandler_CoreWindow_WindowSizeChangedEventArgs *)handler, &window->ICoreWindow_iface,
                &args->IWindowSizeChangedEventArgs_iface );
        if (FAILED( hr )) WARN( "CoreWindow handler returned %#lx.\n", hr );
        IUnknown_Release(handler);
        core_window_event_release(entry);
    }
    handled = args->handled || window->message_handled;
    ICoreWindowEventArgs_Release( &args->ICoreWindowEventArgs_iface );
    free(snapshot);
    return handled;
}

static BOOL dispatch_shutdown( struct core_window *window )
{
    void (WINAPI *shutdown)(void) = InterlockedCompareExchangePointer( &window->shutdown_callback, NULL, NULL );

    if (!shutdown) return FALSE;
    window->closing = TRUE;
    shutdown();
    InterlockedExchangePointer( &window->shutdown_callback, NULL );
    return TRUE;
}

LRESULT CALLBACK core_window_proc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam )
{
    struct core_window *window = (void *)GetWindowLongPtrW( hwnd, GWLP_USERDATA );
    enum core_window_event_kind kind = CORE_WINDOW_CLOSED;
    BOOL dispatch = TRUE, handled, previous_handled;
    if (message == WM_NCCREATE)
    {
        CREATESTRUCTW *create = (CREATESTRUCTW *)lparam;
        window = create->lpCreateParams;
        window->hwnd = hwnd;
        SetWindowLongPtrW( hwnd, GWLP_USERDATA, (LONG_PTR)window );
    }
    if (!window) return DefWindowProcW( hwnd, message, wparam, lparam );
    switch (message)
    {
        case WM_APPCOMMAND:
            if (GET_APPCOMMAND_LPARAM(lparam) == APPCOMMAND_BROWSER_BACKWARD && window->system_navigation &&
                system_navigation_back( window->system_navigation )) return TRUE;
            dispatch = FALSE;
            break;
        case WM_INPUT:
            if (window->mouse_device) mouse_device_input( window->mouse_device, lparam );
            dispatch = FALSE;
            break;
        case WM_DPICHANGED:
        case WM_DISPLAYCHANGE:
            if (window->display_information) display_information_notify( window->display_information, message );
            dispatch = FALSE;
            break;
        case WM_SETCURSOR:
            if (LOWORD(lparam) == HTCLIENT)
            {
                static const UINT_PTR cursors[] = { IDC_ARROW, IDC_CROSS, IDC_ARROW, IDC_HAND,
                    IDC_HELP, IDC_IBEAM, IDC_SIZEALL, IDC_SIZENESW, IDC_SIZENS, IDC_SIZENWSE,
                    IDC_SIZEWE, IDC_NO, IDC_UPARROW, IDC_WAIT, IDC_ARROW, IDC_ARROW };
                CoreCursorType type;
                UINT32 id;
                HCURSOR cursor = NULL;
                if (window->cursor && SUCCEEDED( ICoreCursor_get_Type( window->cursor, &type ) ) &&
                    type >= CoreCursorType_Arrow && type <= CoreCursorType_Person)
                {
                    if (type == CoreCursorType_Custom && SUCCEEDED( ICoreCursor_get_Id( window->cursor, &id ) ))
                        cursor = LoadCursorW( GetModuleHandleW( NULL ), MAKEINTRESOURCEW( id ) );
                    else cursor = LoadCursorW( NULL, (const WCHAR *)cursors[type] );
                }
                SetCursor( cursor );
                return TRUE;
            }
            dispatch = FALSE;
            break;
        case WM_TIMER:
            if (wparam != WINE_UWP_IDLE_TIMER) break;
            core_dispatch_idle_process(window);
            return 0;
        case WM_WINE_UWP_DISPATCH:
            core_dispatch_process(window);
            return 0;
        case WM_WINE_UWP_FULLSCREEN:
            if (wparam > core_window_leave_fullscreen) return E_INVALIDARG;
            return core_window_fullscreen( window, wparam );
        case WM_WINE_UWP_RESIZE:
        {
            UINT32 width = wparam, height = lparam;
            Size size;

            memcpy( &size.Width, &width, sizeof(width) );
            memcpy( &size.Height, &height, sizeof(height) );
            return core_window_resize( window, size );
        }
        case WM_GETMINMAXINFO:
        {
            MINMAXINFO *info = (MINMAXINFO *)lparam;
            RECT rect;
            if ((window->min_size.Width || window->min_size.Height) &&
                core_window_get_outer_rect( hwnd, window->min_size, &rect ))
            {
                if (info->ptMinTrackSize.x < rect.right - rect.left) info->ptMinTrackSize.x = rect.right - rect.left;
                if (info->ptMinTrackSize.y < rect.bottom - rect.top) info->ptMinTrackSize.y = rect.bottom - rect.top;
                return 0;
            }
            dispatch = FALSE;
            break;
        }
        case WM_WINE_UWP_SHUTDOWN:
            /* Packaged CoreApplication.Exit is a process exit request. A
             * window close already being dispatched can finish its Closed
             * event before running the application lifecycle callback. */
            if (window->dispatching_close)
                return !!InterlockedCompareExchangePointer( &window->shutdown_callback, NULL, NULL );
            return dispatch_shutdown( window );
        case WM_CLOSE:
            if (window->closing || window->dispatching_close) return 0;
            kind = CORE_WINDOW_CLOSED;
            break;
        case WM_ACTIVATE: kind = CORE_WINDOW_ACTIVATED; break;
        case WM_SHOWWINDOW: kind = CORE_WINDOW_VISIBILITY_CHANGED; break;
        case WM_ENABLE: kind = CORE_WINDOW_INPUT_ENABLED; break;
        case WM_CHAR: case WM_SYSCHAR: kind = CORE_WINDOW_CHARACTER_RECEIVED; break;
        case WM_KEYUP: case WM_SYSKEYUP: kind = CORE_WINDOW_KEY_UP; break;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: kind = CORE_WINDOW_KEY_DOWN; break;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
            /* A mouse pointer enters contact when its first button is pressed. */
            kind = wparam & mouse_button_mask & ~pressed_mouse_button( message, wparam )
                   ? CORE_WINDOW_POINTER_MOVED : CORE_WINDOW_POINTER_PRESSED;
            if (kind == CORE_WINDOW_POINTER_PRESSED)
            {
                RECT bounds;
                POINT point = { (short)LOWORD(lparam), (short)HIWORD(lparam) };
                window->pointer_contact = GetClientRect( hwnd, &bounds ) && PtInRect( &bounds, point );
            }
            break;
        case WM_MOUSEMOVE:
        {
            TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, hwnd, 0};
            if (!(wparam & mouse_button_mask)) window->pointer_contact = FALSE;
            if (!window->pointer_inside)
            {
                window->pointer_inside = TRUE;
                dispatch_event(window, CORE_WINDOW_POINTER_ENTERED, message, wparam, lparam);
            }
            TrackMouseEvent( &track );
            kind = CORE_WINDOW_POINTER_MOVED;
            break;
        }
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP:
            kind = wparam & mouse_button_mask ? CORE_WINDOW_POINTER_MOVED :
                                                CORE_WINDOW_POINTER_RELEASED;
            break;
        case WM_CAPTURECHANGED:
            window->pointer_captured = FALSE;
            window->pointer_contact = FALSE;
            kind = CORE_WINDOW_POINTER_CAPTURE_LOST;
            break;
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        {
            POINT point = { (short)LOWORD(lparam), (short)HIWORD(lparam) };
            ScreenToClient(hwnd, &point);
            lparam = MAKELPARAM(point.x, point.y);
            kind = CORE_WINDOW_POINTER_WHEEL;
            break;
        }
        case WM_MOUSELEAVE:
        {
            POINT point;
            window->pointer_inside = FALSE;
            if (!window->pointer_captured) window->pointer_contact = FALSE;
            GetCursorPos( &point );
            ScreenToClient( hwnd, &point );
            lparam = MAKELPARAM( point.x, point.y );
            kind = CORE_WINDOW_POINTER_EXITED;
            break;
        }
        case WM_SIZING:
            if (window->resizing) { dispatch = FALSE; break; }
            window->resizing = TRUE;
            kind = CORE_WINDOW_RESIZE_STARTED;
            break;
        case WM_EXITSIZEMOVE:
            if (!window->resizing) { dispatch = FALSE; break; }
            window->resizing = FALSE;
            kind = CORE_WINDOW_RESIZE_COMPLETED;
            break;
        case WM_SIZE: kind = CORE_WINDOW_SIZE_CHANGED; break;
        case WM_DESTROY:
            if (window->closing) PostQuitMessage( 0 );
            dispatch = FALSE;
            break;
        case WM_NCDESTROY:
            core_dispatch_destroy(window);
            window->hwnd = NULL;
            SetWindowLongPtrW( hwnd, GWLP_USERDATA, 0 );
            dispatch = FALSE;
            break;
        default: dispatch = FALSE; break;
    }
    if (dispatch)
    {
        ICoreWindow_AddRef( &window->ICoreWindow_iface );
        previous_handled = window->message_handled;
        window->message_handled = FALSE;
        handled = FALSE;
        if (kind == CORE_WINDOW_KEY_DOWN || kind == CORE_WINDOW_KEY_UP || kind == CORE_WINDOW_CHARACTER_RECEIVED)
            handled = dispatch_event(window, CORE_WINDOW_ACCELERATOR, message, wparam, lparam);
        if (kind == CORE_WINDOW_CLOSED) window->dispatching_close = TRUE;
        if (kind == CORE_WINDOW_POINTER_RELEASED) window->pointer_contact = FALSE;
        if (!handled) handled = dispatch_event( window, kind, message, wparam, lparam );
        if (kind == CORE_WINDOW_POINTER_RELEASED && window->pointer_captured)
        {
            window->pointer_captured = FALSE;
            if (GetCapture() == hwnd) ReleaseCapture();
        }
        if (kind == CORE_WINDOW_CLOSED)
        {
            window->dispatching_close = FALSE;
            if (dispatch_shutdown(window)) handled = TRUE;
            else if (!handled) window->closing = TRUE;
        }
        window->message_handled = previous_handled;
        ICoreWindow_Release( &window->ICoreWindow_iface );
        if (handled) return message == WM_XBUTTONDOWN || message == WM_XBUTTONUP;
    }
    return DefWindowProcW( hwnd, message, wparam, lparam );
}
