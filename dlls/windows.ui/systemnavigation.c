/* Windows.UI.Core.SystemNavigationManager
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include "wine/list.h"
#include <stdlib.h>

typedef IEventHandler_BackRequestedEventArgs back_handler;
struct back_event { struct list entry; back_handler *handler; INT64 token; };
struct navigation { ISystemNavigationManager iface; LONG ref; struct list events; SRWLOCK lock; INT64 next_token; };
struct back_args { IBackRequestedEventArgs iface; LONG ref; boolean handled; };
static struct navigation *impl_from_navigation( ISystemNavigationManager *iface ) { return CONTAINING_RECORD(iface, struct navigation, iface); }
static struct back_args *impl_from_args( IBackRequestedEventArgs *iface ) { return CONTAINING_RECORD(iface, struct back_args, iface); }
static HRESULT WINAPI args_QueryInterface( IBackRequestedEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IBackRequestedEventArgs)) return E_NOINTERFACE;
    *out = iface; IBackRequestedEventArgs_AddRef(iface); return S_OK;
}
static ULONG WINAPI args_AddRef( IBackRequestedEventArgs *iface ) { return InterlockedIncrement(&impl_from_args(iface)->ref); }
static ULONG WINAPI args_Release( IBackRequestedEventArgs *iface )
{ struct back_args *args = impl_from_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI args_GetIids( IBackRequestedEventArgs *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetRuntimeClassName( IBackRequestedEventArgs *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetTrustLevel( IBackRequestedEventArgs *iface, TrustLevel *level ) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI args_get_Handled( IBackRequestedEventArgs *iface, boolean *value ) { if (!value) return E_POINTER; *value = impl_from_args(iface)->handled; return S_OK; }
static HRESULT WINAPI args_put_Handled( IBackRequestedEventArgs *iface, boolean value ) { impl_from_args(iface)->handled = !!value; return S_OK; }
static const IBackRequestedEventArgsVtbl args_vtbl = {args_QueryInterface, args_AddRef, args_Release,
    args_GetIids, args_GetRuntimeClassName, args_GetTrustLevel, args_get_Handled, args_put_Handled};

static HRESULT WINAPI navigation_QueryInterface( ISystemNavigationManager *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_ISystemNavigationManager)) return E_NOINTERFACE;
    *out = iface; ISystemNavigationManager_AddRef(iface); return S_OK;
}
static ULONG WINAPI navigation_AddRef( ISystemNavigationManager *iface ) { return InterlockedIncrement(&impl_from_navigation(iface)->ref); }
static ULONG WINAPI navigation_Release( ISystemNavigationManager *iface )
{
    struct navigation *manager = impl_from_navigation(iface);
    ULONG ref = InterlockedDecrement(&manager->ref);
    if (!ref)
    {
        struct back_event *event, *next;
        LIST_FOR_EACH_ENTRY_SAFE(event, next, &manager->events, struct back_event, entry)
        { list_remove(&event->entry); IEventHandler_BackRequestedEventArgs_Release(event->handler); free(event); }
        free(manager);
    }
    return ref;
}
static HRESULT WINAPI navigation_GetIids( ISystemNavigationManager *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI navigation_GetRuntimeClassName( ISystemNavigationManager *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI navigation_GetTrustLevel( ISystemNavigationManager *iface, TrustLevel *level ) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI navigation_add_BackRequested( ISystemNavigationManager *iface, back_handler *handler, EventRegistrationToken *token )
{
    struct navigation *manager = impl_from_navigation(iface);
    struct back_event *event;
    if (!handler || !token) return E_POINTER;
    if (!(event = malloc(sizeof(*event)))) return E_OUTOFMEMORY;
    IEventHandler_BackRequestedEventArgs_AddRef(handler); event->handler = handler;
    AcquireSRWLockExclusive(&manager->lock);
    token->value = event->token = ++manager->next_token;
    list_add_tail(&manager->events, &event->entry);
    ReleaseSRWLockExclusive(&manager->lock);
    return S_OK;
}
static HRESULT WINAPI navigation_remove_BackRequested( ISystemNavigationManager *iface, EventRegistrationToken token )
{
    struct navigation *manager = impl_from_navigation(iface);
    struct back_event *event, *found = NULL;
    AcquireSRWLockExclusive(&manager->lock);
    LIST_FOR_EACH_ENTRY(event, &manager->events, struct back_event, entry)
        if (event->token == token.value)
        { list_remove(&event->entry); found = event; break; }
    ReleaseSRWLockExclusive(&manager->lock);
    if (found) { IEventHandler_BackRequestedEventArgs_Release(found->handler); free(found); }
    return S_OK;
}
static const ISystemNavigationManagerVtbl navigation_vtbl = {navigation_QueryInterface, navigation_AddRef, navigation_Release,
    navigation_GetIids, navigation_GetRuntimeClassName, navigation_GetTrustLevel, navigation_add_BackRequested, navigation_remove_BackRequested};
HRESULT system_navigation_create( ISystemNavigationManager **out )
{
    struct navigation *manager;
    if (!(manager = calloc(1, sizeof(*manager)))) return E_OUTOFMEMORY;
    manager->iface.lpVtbl = &navigation_vtbl; manager->ref = 1;
    list_init(&manager->events); InitializeSRWLock(&manager->lock); *out = &manager->iface; return S_OK;
}
BOOL system_navigation_back( ISystemNavigationManager *iface )
{
    struct navigation *manager = impl_from_navigation(iface);
    struct back_event *event;
    back_handler **handlers;
    struct back_args *args;
    unsigned int count = 0, i = 0;
    BOOL handled;
    AcquireSRWLockShared(&manager->lock);
    LIST_FOR_EACH_ENTRY(event, &manager->events, struct back_event, entry) ++count;
    if (!count || !(handlers = malloc(count * sizeof(*handlers)))) { ReleaseSRWLockShared(&manager->lock); return FALSE; }
    if (!(args = calloc(1, sizeof(*args)))) { ReleaseSRWLockShared(&manager->lock); free(handlers); return FALSE; }
    args->iface.lpVtbl = &args_vtbl; args->ref = 1;
    LIST_FOR_EACH_ENTRY(event, &manager->events, struct back_event, entry)
    { handlers[i++] = event->handler; IEventHandler_BackRequestedEventArgs_AddRef(event->handler); }
    ReleaseSRWLockShared(&manager->lock);
    ISystemNavigationManager_AddRef(iface);
    for (i = 0; i < count; ++i)
    {
        IEventHandler_BackRequestedEventArgs_Invoke(handlers[i], (IInspectable *)iface, &args->iface);
        IEventHandler_BackRequestedEventArgs_Release(handlers[i]);
    }
    handled = args->handled; ISystemNavigationManager_Release(iface); IBackRequestedEventArgs_Release(&args->iface);
    free(handlers); return handled;
}
struct navigation_factory { IActivationFactory activation; ISystemNavigationManagerStatics statics; LONG ref; };
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct navigation_factory *factory = CONTAINING_RECORD(iface, struct navigation_factory, activation);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ISystemNavigationManagerStatics)) *out = &factory->statics;
    if (!*out) return E_NOINTERFACE; IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement(&CONTAINING_RECORD(iface, struct navigation_factory, activation)->ref); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement(&CONTAINING_RECORD(iface, struct navigation_factory, activation)->ref); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
DEFINE_IINSPECTABLE_( statics, ISystemNavigationManagerStatics, struct navigation_factory, impl_from_statics, statics, &impl->activation )
static HRESULT WINAPI statics_GetForCurrentView( ISystemNavigationManagerStatics *iface, ISystemNavigationManager **out ) { return core_window_get_system_navigation(out); }
static const ISystemNavigationManagerStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetForCurrentView};
static struct navigation_factory factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *system_navigation_factory = &factory.activation;
