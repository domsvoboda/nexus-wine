/* Windows.Devices.Input.MouseDevice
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
#include <stdlib.h>

typedef ITypedEventHandler_MouseDevice_MouseEventArgs mouse_handler;
struct mouse_event { struct list entry; mouse_handler *handler; INT64 token; };
struct mouse_device { IMouseDevice iface; LONG ref; HWND hwnd; struct list events; SRWLOCK lock; INT64 next_token; BOOL registered; };
struct mouse_args { IMouseEventArgs iface; LONG ref; MouseDelta delta; };
static struct mouse_device *impl_from_mouse( IMouseDevice *iface ) { return CONTAINING_RECORD( iface, struct mouse_device, iface ); }
static struct mouse_args *impl_from_args( IMouseEventArgs *iface ) { return CONTAINING_RECORD( iface, struct mouse_args, iface ); }

static HRESULT WINAPI args_QueryInterface( IMouseEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IMouseEventArgs)) return E_NOINTERFACE;
    *out = iface; IMouseEventArgs_AddRef(iface); return S_OK;
}
static ULONG WINAPI args_AddRef( IMouseEventArgs *iface ) { return InterlockedIncrement(&impl_from_args(iface)->ref); }
static ULONG WINAPI args_Release( IMouseEventArgs *iface )
{ struct mouse_args *args = impl_from_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI args_GetIids( IMouseEventArgs *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetRuntimeClassName( IMouseEventArgs *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetTrustLevel( IMouseEventArgs *iface, TrustLevel *level ) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI args_get_MouseDelta( IMouseEventArgs *iface, MouseDelta *delta ) { if (!delta) return E_POINTER; *delta = impl_from_args(iface)->delta; return S_OK; }
static const IMouseEventArgsVtbl args_vtbl = {args_QueryInterface, args_AddRef, args_Release,
    args_GetIids, args_GetRuntimeClassName, args_GetTrustLevel, args_get_MouseDelta};

static HRESULT WINAPI mouse_QueryInterface( IMouseDevice *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IMouseDevice)) return E_NOINTERFACE;
    *out = iface; IMouseDevice_AddRef(iface); return S_OK;
}
static ULONG WINAPI mouse_AddRef( IMouseDevice *iface ) { return InterlockedIncrement(&impl_from_mouse(iface)->ref); }
static ULONG WINAPI mouse_Release( IMouseDevice *iface )
{
    struct mouse_device *mouse = impl_from_mouse(iface);
    ULONG ref = InterlockedDecrement(&mouse->ref);
    if (!ref)
    {
        struct mouse_event *event, *next;
        RAWINPUTDEVICE *devices;
        UINT count = 0, i;
        if (mouse->registered && GetRegisteredRawInputDevices(NULL, &count, sizeof(*devices)) == 0 &&
            count && (devices = malloc(count * sizeof(*devices))))
        {
            if (GetRegisteredRawInputDevices(devices, &count, sizeof(*devices)) != (UINT)-1)
                for (i = 0; i < count; ++i)
                    if (devices[i].usUsagePage == 1 && devices[i].usUsage == 2 && devices[i].hwndTarget == mouse->hwnd)
                    {
                        RAWINPUTDEVICE remove = {1, 2, RIDEV_REMOVE, NULL};
                        RegisterRawInputDevices(&remove, 1, sizeof(remove));
                        break;
                    }
            free(devices);
        }
        LIST_FOR_EACH_ENTRY_SAFE(event, next, &mouse->events, struct mouse_event, entry)
        { list_remove(&event->entry); ITypedEventHandler_MouseDevice_MouseEventArgs_Release(event->handler); free(event); }
        free(mouse);
    }
    return ref;
}
static HRESULT WINAPI mouse_GetIids( IMouseDevice *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI mouse_GetRuntimeClassName( IMouseDevice *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI mouse_GetTrustLevel( IMouseDevice *iface, TrustLevel *level ) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI mouse_add_MouseMoved( IMouseDevice *iface, mouse_handler *handler, EventRegistrationToken *token )
{
    struct mouse_device *mouse = impl_from_mouse(iface);
    struct mouse_event *event;
    RAWINPUTDEVICE raw = {1, 2, 0, mouse->hwnd};
    if (!handler || !token) return E_POINTER;
    if (!(event = malloc(sizeof(*event)))) return E_OUTOFMEMORY;
    ITypedEventHandler_MouseDevice_MouseEventArgs_AddRef(handler);
    AcquireSRWLockExclusive(&mouse->lock);
    if (!mouse->registered && !RegisterRawInputDevices(&raw, 1, sizeof(raw)))
    { HRESULT hr = HRESULT_FROM_WIN32(GetLastError()); ReleaseSRWLockExclusive(&mouse->lock); ITypedEventHandler_MouseDevice_MouseEventArgs_Release(handler); free(event); return hr; }
    mouse->registered = TRUE;
    event->handler = handler;
    token->value = event->token = ++mouse->next_token;
    list_add_tail(&mouse->events, &event->entry);
    ReleaseSRWLockExclusive(&mouse->lock);
    return S_OK;
}
static HRESULT WINAPI mouse_remove_MouseMoved( IMouseDevice *iface, EventRegistrationToken token )
{
    struct mouse_device *mouse = impl_from_mouse(iface);
    struct mouse_event *event, *found = NULL;
    AcquireSRWLockExclusive(&mouse->lock);
    LIST_FOR_EACH_ENTRY(event, &mouse->events, struct mouse_event, entry)
        if (event->token == token.value)
        { list_remove(&event->entry); found = event; break; }
    ReleaseSRWLockExclusive(&mouse->lock);
    if (found) { ITypedEventHandler_MouseDevice_MouseEventArgs_Release(found->handler); free(found); }
    return S_OK;
}
static const IMouseDeviceVtbl mouse_vtbl = {mouse_QueryInterface, mouse_AddRef, mouse_Release, mouse_GetIids,
    mouse_GetRuntimeClassName, mouse_GetTrustLevel, mouse_add_MouseMoved, mouse_remove_MouseMoved};
HRESULT mouse_device_create( HWND hwnd, IMouseDevice **out )
{
    struct mouse_device *mouse;
    if (!(mouse = calloc(1, sizeof(*mouse)))) return E_OUTOFMEMORY;
    mouse->iface.lpVtbl = &mouse_vtbl; mouse->ref = 1; mouse->hwnd = hwnd;
    list_init(&mouse->events); InitializeSRWLock(&mouse->lock); *out = &mouse->iface; return S_OK;
}
void mouse_device_input( IMouseDevice *iface, LPARAM lparam )
{
    struct mouse_device *mouse = impl_from_mouse(iface);
    struct mouse_event *event;
    mouse_handler **handlers;
    struct mouse_args *args;
    RAWINPUT raw;
    UINT size = sizeof(raw), count = 0, i = 0;
    if (GetRawInputData((HRAWINPUT)lparam, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1 ||
        raw.header.dwType != RIM_TYPEMOUSE || (raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) return;
    if (!raw.data.mouse.lLastX && !raw.data.mouse.lLastY) return;
    AcquireSRWLockShared(&mouse->lock);
    LIST_FOR_EACH_ENTRY(event, &mouse->events, struct mouse_event, entry) ++count;
    if (!count || !(handlers = malloc(count * sizeof(*handlers)))) { ReleaseSRWLockShared(&mouse->lock); return; }
    if (!(args = calloc(1, sizeof(*args)))) { ReleaseSRWLockShared(&mouse->lock); free(handlers); return; }
    args->iface.lpVtbl = &args_vtbl; args->ref = 1;
    args->delta.X = raw.data.mouse.lLastX; args->delta.Y = raw.data.mouse.lLastY;
    LIST_FOR_EACH_ENTRY(event, &mouse->events, struct mouse_event, entry)
    { handlers[i++] = event->handler; ITypedEventHandler_MouseDevice_MouseEventArgs_AddRef(event->handler); }
    ReleaseSRWLockShared(&mouse->lock);
    IMouseDevice_AddRef(iface);
    for (i = 0; i < count; ++i)
    {
        ITypedEventHandler_MouseDevice_MouseEventArgs_Invoke(handlers[i], iface, &args->iface);
        ITypedEventHandler_MouseDevice_MouseEventArgs_Release(handlers[i]);
    }
    IMouseDevice_Release(iface); IMouseEventArgs_Release(&args->iface); free(handlers);
}

struct mouse_factory { IActivationFactory activation; IMouseDeviceStatics statics; LONG ref; };
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct mouse_factory *factory = CONTAINING_RECORD(iface, struct mouse_factory, activation);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IMouseDeviceStatics)) *out = &factory->statics;
    if (!*out) return E_NOINTERFACE; IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement(&CONTAINING_RECORD(iface, struct mouse_factory, activation)->ref); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement(&CONTAINING_RECORD(iface, struct mouse_factory, activation)->ref); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
DEFINE_IINSPECTABLE_( statics, IMouseDeviceStatics, struct mouse_factory, impl_from_statics, statics, &impl->activation )
static HRESULT WINAPI statics_GetForCurrentView( IMouseDeviceStatics *iface, IMouseDevice **out ) { return core_window_get_mouse_device(out); }
static const IMouseDeviceStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetForCurrentView};
static struct mouse_factory factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *mouse_device_factory = &factory.activation;
