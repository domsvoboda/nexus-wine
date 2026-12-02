/* Windows.ApplicationModel.Core application lifecycle
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 */

#define WIDL_using_Windows_System
#include "private.h"
#include "appmodel.h"
#include "roapi.h"
#include "wine/debug.h"
#include "wine/list.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(model);

struct activated_handler
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *handler;
};
struct titlebar_handler
{
    struct list entry;
    INT64 token;
    unsigned int kind;
    ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler;
};
struct application_titlebar
{
    ICoreApplicationViewTitleBar iface;
    LONG ref;
    INT64 next_token;
    struct list handlers;
    boolean extend;
};

struct application_view
{
    ICoreApplicationView ICoreApplicationView_iface;
    ICoreApplicationView2 view2;
    ICoreApplicationView3 view3;
    ICoreApplicationView5 view5;
    struct application_titlebar *titlebar;
    IPropertySet *properties;
    LONG ref;
    ICoreWindow *window;
    IFrameworkView *framework_view;
    BOOL exiting;
    struct list activated;
    INT64 next_token;
};

static struct application_view *impl_from_view( ICoreApplicationView *iface )
{
    return CONTAINING_RECORD( iface, struct application_view, ICoreApplicationView_iface );
}

static HRESULT WINAPI view_QueryInterface( ICoreApplicationView *iface, REFIID iid, void **out )
{
    struct application_view *view = impl_from_view(iface);
    TRACE("view %p iid %s\n", iface, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ICoreApplicationView ))
    {
        *out = iface;
        ICoreApplicationView_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICoreApplicationView2))
    { *out = &view->view2; ICoreApplicationView_AddRef(iface); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICoreApplicationView3))
    { *out = &view->view3; ICoreApplicationView_AddRef(iface); return S_OK; }
    if (IsEqualGUID(iid, &IID_ICoreApplicationView5))
    { *out = &view->view5; ICoreApplicationView_AddRef(iface); return S_OK; }
    return E_NOINTERFACE;
}

static ULONG WINAPI view_AddRef( ICoreApplicationView *iface )
{
    return InterlockedIncrement( &impl_from_view( iface )->ref );
}

static ULONG WINAPI view_Release( ICoreApplicationView *iface )
{
    struct application_view *view = impl_from_view( iface );
    ULONG ref = InterlockedDecrement( &view->ref );
    if (!ref)
    {
        struct activated_handler *handler, *next;
        LIST_FOR_EACH_ENTRY_SAFE( handler, next, &view->activated, struct activated_handler, entry )
        {
            list_remove( &handler->entry );
            ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Release( handler->handler );
            free( handler );
        }
        if (view->titlebar) ICoreApplicationViewTitleBar_Release(&view->titlebar->iface);
        if (view->properties) IPropertySet_Release(view->properties);
        if (view->window) ICoreWindow_Release( view->window );
        free( view );
    }
    return ref;
}

static HRESULT WINAPI view_GetIids( ICoreApplicationView *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetRuntimeClassName( ICoreApplicationView *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetTrustLevel( ICoreApplicationView *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI view_get_CoreWindow( ICoreApplicationView *iface, ICoreWindow **window )
{
    struct application_view *view = impl_from_view( iface );
    if (!window) return E_POINTER;
    if ((*window = view->window)) ICoreWindow_AddRef( *window );
    return S_OK;
}

static HRESULT WINAPI view_add_Activated( ICoreApplicationView *iface,
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *handler, EventRegistrationToken *token )
{
    struct application_view *view = impl_from_view( iface );
    struct activated_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc( sizeof(*entry) ))) return E_OUTOFMEMORY;
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_AddRef( handler );
    entry->handler = handler;
    entry->token = ++view->next_token;
    list_add_tail( &view->activated, &entry->entry );
    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI view_remove_Activated( ICoreApplicationView *iface, EventRegistrationToken token )
{
    struct application_view *view = impl_from_view( iface );
    struct activated_handler *entry;
    LIST_FOR_EACH_ENTRY( entry, &view->activated, struct activated_handler, entry )
    {
        if (entry->token != token.value) continue;
        list_remove( &entry->entry );
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Release( entry->handler );
        free( entry );
        break;
    }
    return S_OK;
}

static HRESULT WINAPI view_get_IsMain( ICoreApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = TRUE;
    return S_OK;
}
static HRESULT WINAPI view_get_IsHosted( ICoreApplicationView *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static const ICoreApplicationViewVtbl view_vtbl =
{
    view_QueryInterface, view_AddRef, view_Release, view_GetIids, view_GetRuntimeClassName, view_GetTrustLevel,
    view_get_CoreWindow, view_add_Activated, view_remove_Activated, view_get_IsMain, view_get_IsHosted
};
DEFINE_IINSPECTABLE_(view2, ICoreApplicationView2, struct application_view, from_view2, view2, &impl->ICoreApplicationView_iface)
static HRESULT WINAPI view2_dispatcher(ICoreApplicationView2 *iface, ICoreDispatcher **out)
{
    struct application_view *view = from_view2(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!view->window) return E_UNEXPECTED;
    return ICoreWindow_get_Dispatcher(view->window, out);
}
static const ICoreApplicationView2Vtbl view2_vtbl = {view2_QueryInterface, view2_AddRef, view2_Release,
    view2_GetIids, view2_GetRuntimeClassName, view2_GetTrustLevel, view2_dispatcher};

DEFINE_IINSPECTABLE_(view3, ICoreApplicationView3, struct application_view, from_view3, view3, &impl->ICoreApplicationView_iface)
static HRESULT WINAPI view3_component(ICoreApplicationView3 *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI view3_titlebar(ICoreApplicationView3 *iface, ICoreApplicationViewTitleBar **out)
{ if (!out) return E_POINTER; *out = &from_view3(iface)->titlebar->iface; ICoreApplicationViewTitleBar_AddRef(*out); return S_OK; }
static HRESULT WINAPI view3_add_closing(ICoreApplicationView3 *iface, ITypedEventHandler_CoreApplicationView_HostedViewClosingEventArgs *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI view3_remove_closing(ICoreApplicationView3 *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const ICoreApplicationView3Vtbl view3_vtbl = {view3_QueryInterface, view3_AddRef, view3_Release, view3_GetIids, view3_GetRuntimeClassName, view3_GetTrustLevel, view3_component, view3_titlebar, view3_add_closing, view3_remove_closing};
DEFINE_IINSPECTABLE_(view5, ICoreApplicationView5, struct application_view, from_view5, view5, &impl->ICoreApplicationView_iface)
static HRESULT WINAPI view5_properties(ICoreApplicationView5 *iface, IPropertySet **out)
{
    struct application_view *view = from_view5(iface);
    IPropertySet *properties, *previous;
    IInspectable *object = NULL;
    HSTRING name = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(properties = view->properties))
    {
        static const WCHAR class_name[] = L"Windows.Foundation.Collections.PropertySet";
        hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &object);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &IID_IPropertySet, (void **)&properties);
        WindowsDeleteString(name); if (object) IInspectable_Release(object);
        if (FAILED(hr)) return hr;
        previous = InterlockedCompareExchangePointer((void **)&view->properties, properties, NULL);
        if (previous) { IPropertySet_Release(properties); properties = previous; }
    }
    IPropertySet_AddRef(properties); *out = properties; return S_OK;
}
static const ICoreApplicationView5Vtbl view5_vtbl = {view5_QueryInterface, view5_AddRef, view5_Release, view5_GetIids, view5_GetRuntimeClassName, view5_GetTrustLevel, view5_properties};
static struct application_titlebar *from_titlebar(ICoreApplicationViewTitleBar *iface) { return CONTAINING_RECORD(iface, struct application_titlebar, iface); }
static HRESULT WINAPI titlebar_QueryInterface(ICoreApplicationViewTitleBar *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_ICoreApplicationViewTitleBar) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; ICoreApplicationViewTitleBar_AddRef(iface); return S_OK; }
static ULONG WINAPI titlebar_AddRef(ICoreApplicationViewTitleBar *iface) { return InterlockedIncrement(&from_titlebar(iface)->ref); }
static ULONG WINAPI titlebar_Release(ICoreApplicationViewTitleBar *iface)
{ struct application_titlebar *bar = from_titlebar(iface); ULONG ref = InterlockedDecrement(&bar->ref); if (!ref) { struct titlebar_handler *entry, *next; LIST_FOR_EACH_ENTRY_SAFE(entry, next, &bar->handlers, struct titlebar_handler, entry) { list_remove(&entry->entry); ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable_Release(entry->handler); free(entry); } free(bar); } return ref; }
static HRESULT WINAPI titlebar_GetIids(ICoreApplicationViewTitleBar *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI titlebar_GetRuntimeClassName(ICoreApplicationViewTitleBar *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.ApplicationModel.Core.CoreApplicationViewTitleBar"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI titlebar_GetTrustLevel(ICoreApplicationViewTitleBar *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI titlebar_set_extend(ICoreApplicationViewTitleBar *iface, boolean value) { from_titlebar(iface)->extend = !!value; return S_OK; }
static HRESULT WINAPI titlebar_get_extend(ICoreApplicationViewTitleBar *iface, boolean *out) { if (!out) return E_POINTER; *out = from_titlebar(iface)->extend; return S_OK; }
static HRESULT WINAPI titlebar_left(ICoreApplicationViewTitleBar *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI titlebar_right(ICoreApplicationViewTitleBar *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = GetSystemMetrics(SM_CXSIZE) * 3; return S_OK; }
static HRESULT WINAPI titlebar_height(ICoreApplicationViewTitleBar *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = GetSystemMetrics(SM_CYCAPTION); return S_OK; }
static HRESULT titlebar_add(ICoreApplicationViewTitleBar *iface, ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler, EventRegistrationToken *token, unsigned int kind)
{ struct application_titlebar *bar = from_titlebar(iface); struct titlebar_handler *entry; if (!handler || !token) return E_POINTER; if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY; entry->handler = handler; ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable_AddRef(handler); entry->kind = kind; entry->token = ++bar->next_token; token->value = entry->token; list_add_tail(&bar->handlers, &entry->entry); return S_OK; }
static HRESULT titlebar_remove(ICoreApplicationViewTitleBar *iface, EventRegistrationToken token, unsigned int kind)
{ struct titlebar_handler *entry; LIST_FOR_EACH_ENTRY(entry, &from_titlebar(iface)->handlers, struct titlebar_handler, entry) if (entry->token == token.value && entry->kind == kind) { list_remove(&entry->entry); ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable_Release(entry->handler); free(entry); break; } return S_OK; }
static HRESULT WINAPI titlebar_add_layout(ICoreApplicationViewTitleBar *iface, ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler, EventRegistrationToken *token) { return titlebar_add(iface, handler, token, 0); }
static HRESULT WINAPI titlebar_remove_layout(ICoreApplicationViewTitleBar *iface, EventRegistrationToken token) { return titlebar_remove(iface, token, 0); }
static HRESULT WINAPI titlebar_visible(ICoreApplicationViewTitleBar *iface, boolean *out) { if (!out) return E_POINTER; *out = TRUE; return S_OK; }
static HRESULT WINAPI titlebar_add_visible(ICoreApplicationViewTitleBar *iface, ITypedEventHandler_CoreApplicationViewTitleBar_IInspectable *handler, EventRegistrationToken *token) { return titlebar_add(iface, handler, token, 1); }
static HRESULT WINAPI titlebar_remove_visible(ICoreApplicationViewTitleBar *iface, EventRegistrationToken token) { return titlebar_remove(iface, token, 1); }
static const ICoreApplicationViewTitleBarVtbl titlebar_vtbl = {titlebar_QueryInterface, titlebar_AddRef, titlebar_Release, titlebar_GetIids, titlebar_GetRuntimeClassName, titlebar_GetTrustLevel,
    titlebar_set_extend, titlebar_get_extend, titlebar_left, titlebar_right, titlebar_height, titlebar_add_layout, titlebar_remove_layout, titlebar_visible, titlebar_add_visible, titlebar_remove_visible};

struct launch_args
{
    IActivatedEventArgs IActivatedEventArgs_iface;
    ILaunchActivatedEventArgs ILaunchActivatedEventArgs_iface;
    IActivatedEventArgsWithUser IActivatedEventArgsWithUser_iface;
    IPrelaunchActivatedEventArgs IPrelaunchActivatedEventArgs_iface;
    ISplashScreen ISplashScreen_iface;
    struct list splash_handlers;
    CRITICAL_SECTION splash_lock;
    LONGLONG splash_next_token;
    LONG ref;
};
struct splash_handler
{
    struct list entry;
    ITypedEventHandler_SplashScreen_IInspectable *handler;
    LONGLONG token;
};
static struct launch_args *impl_from_args( IActivatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct launch_args, IActivatedEventArgs_iface );
}
static HRESULT WINAPI args_QueryInterface( IActivatedEventArgs *iface, REFIID iid, void **out )
{
    TRACE("launch args %p iid %s\n", iface, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IPrelaunchActivatedEventArgs ))
    {
        *out = &impl_from_args( iface )->IPrelaunchActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IActivatedEventArgsWithUser ))
    {
        *out = &impl_from_args( iface )->IActivatedEventArgsWithUser_iface;
        IActivatedEventArgs_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILaunchActivatedEventArgs ))
    {
        *out = &impl_from_args( iface )->ILaunchActivatedEventArgs_iface;
        IActivatedEventArgs_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivatedEventArgs ))
    {
        *out = iface;
        IActivatedEventArgs_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI args_AddRef( IActivatedEventArgs *iface )
{
    return InterlockedIncrement( &impl_from_args( iface )->ref );
}
static ULONG WINAPI args_Release( IActivatedEventArgs *iface )
{
    struct launch_args *args = impl_from_args( iface );
    ULONG ref = InterlockedDecrement( &args->ref );
    if (!ref)
    {
        struct splash_handler *handler, *next;
        LIST_FOR_EACH_ENTRY_SAFE(handler, next, &args->splash_handlers, struct splash_handler, entry)
        {
            ITypedEventHandler_SplashScreen_IInspectable_Release(handler->handler);
            free(handler);
        }
        DeleteCriticalSection(&args->splash_lock);
        free( args );
    }
    return ref;
}
static HRESULT WINAPI args_GetIids( IActivatedEventArgs *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetRuntimeClassName( IActivatedEventArgs *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Activation.LaunchActivatedEventArgs";
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI args_GetTrustLevel( IActivatedEventArgs *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI args_get_Kind( IActivatedEventArgs *iface, ActivationKind *kind )
{
    if (!kind) return E_POINTER;
    *kind = ActivationKind_Launch;
    return S_OK;
}
static HRESULT WINAPI args_get_PreviousExecutionState( IActivatedEventArgs *iface, ApplicationExecutionState *state )
{
    if (!state) return E_POINTER;
    *state = ApplicationExecutionState_NotRunning;
    return S_OK;
}
static HRESULT WINAPI args_get_SplashScreen( IActivatedEventArgs *iface, ISplashScreen **screen )
{
    if (!screen) return E_POINTER;
    *screen = &impl_from_args(iface)->ISplashScreen_iface;
    ISplashScreen_AddRef(*screen);
    return S_OK;
}
static const IActivatedEventArgsVtbl args_vtbl =
{
    args_QueryInterface, args_AddRef, args_Release, args_GetIids, args_GetRuntimeClassName,
    args_GetTrustLevel, args_get_Kind, args_get_PreviousExecutionState, args_get_SplashScreen
};

DEFINE_IINSPECTABLE( launch_args, ILaunchActivatedEventArgs, struct launch_args, IActivatedEventArgs_iface )
static HRESULT WINAPI launch_args_get_Arguments( ILaunchActivatedEventArgs *iface, HSTRING *value )
{
    const WCHAR *cmd = GetCommandLineW();
    if (!value) return E_POINTER;
    if (*cmd == '\"')
    {
        ++cmd;
        while (*cmd && *cmd != '\"') ++cmd;
        if (*cmd) ++cmd;
    }
    else while (*cmd && *cmd != ' ' && *cmd != '\t') ++cmd;
    while (*cmd == ' ' || *cmd == '\t') ++cmd;
    return WindowsCreateString( cmd, wcslen( cmd ), value );
}
static HRESULT WINAPI launch_args_get_TileId( ILaunchActivatedEventArgs *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    return S_OK;
}
static const ILaunchActivatedEventArgsVtbl launch_args_vtbl =
{
    launch_args_QueryInterface, launch_args_AddRef, launch_args_Release, launch_args_GetIids,
    launch_args_GetRuntimeClassName, launch_args_GetTrustLevel, launch_args_get_Arguments, launch_args_get_TileId
};

DEFINE_IINSPECTABLE( launch_user, IActivatedEventArgsWithUser, struct launch_args, IActivatedEventArgs_iface )
extern IUser *application_current_user(void);
static HRESULT WINAPI launch_user_get_User( IActivatedEventArgsWithUser *iface, __x_ABI_CWindows_CSystem_CIUser **user )
{
    if (!user) return E_POINTER;
    *user = application_current_user();
    IUser_AddRef(*user);
    return S_OK;
}
static const IActivatedEventArgsWithUserVtbl launch_user_vtbl =
{
    launch_user_QueryInterface, launch_user_AddRef, launch_user_Release, launch_user_GetIids,
    launch_user_GetRuntimeClassName, launch_user_GetTrustLevel, launch_user_get_User
};

DEFINE_IINSPECTABLE( launch_prelaunch, IPrelaunchActivatedEventArgs, struct launch_args, IActivatedEventArgs_iface )
static HRESULT WINAPI launch_prelaunch_get_PrelaunchActivated( IPrelaunchActivatedEventArgs *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static const IPrelaunchActivatedEventArgsVtbl launch_prelaunch_vtbl =
{
    launch_prelaunch_QueryInterface, launch_prelaunch_AddRef, launch_prelaunch_Release, launch_prelaunch_GetIids,
    launch_prelaunch_GetRuntimeClassName, launch_prelaunch_GetTrustLevel, launch_prelaunch_get_PrelaunchActivated
};

static struct launch_args *impl_from_ISplashScreen(ISplashScreen *iface)
{ return CONTAINING_RECORD(iface, struct launch_args, ISplashScreen_iface); }
static HRESULT WINAPI splash_QueryInterface(ISplashScreen *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_ISplashScreen)) return E_NOINTERFACE;
    *out = iface; ISplashScreen_AddRef(iface); return S_OK;
}
static ULONG WINAPI splash_AddRef(ISplashScreen *iface)
{ return IActivatedEventArgs_AddRef(&impl_from_ISplashScreen(iface)->IActivatedEventArgs_iface); }
static ULONG WINAPI splash_Release(ISplashScreen *iface)
{ return IActivatedEventArgs_Release(&impl_from_ISplashScreen(iface)->IActivatedEventArgs_iface); }
static HRESULT WINAPI splash_GetIids(ISplashScreen *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI splash_GetRuntimeClassName(ISplashScreen *iface, HSTRING *name)
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Activation.SplashScreen";
    if (!name) return E_POINTER;
    return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name);
}
static HRESULT WINAPI splash_GetTrustLevel(ISplashScreen *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI splash_get_ImageLocation( ISplashScreen *iface, Rect *value )
{
    if (!value) return E_POINTER;
    memset(value, 0, sizeof(*value));
    return S_OK;
}
static HRESULT WINAPI splash_add_Dismissed( ISplashScreen *iface, ITypedEventHandler_SplashScreen_IInspectable *handler,
                                          EventRegistrationToken *token )
{
    struct launch_args *args = impl_from_ISplashScreen(iface);
    struct splash_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    ITypedEventHandler_SplashScreen_IInspectable_AddRef(handler);
    entry->handler = handler;
    EnterCriticalSection(&args->splash_lock);
    entry->token = ++args->splash_next_token;
    list_add_tail(&args->splash_handlers, &entry->entry);
    token->value = entry->token;
    LeaveCriticalSection(&args->splash_lock);
    return S_OK;
}
static HRESULT WINAPI splash_remove_Dismissed( ISplashScreen *iface, EventRegistrationToken token )
{
    struct launch_args *args = impl_from_ISplashScreen(iface);
    struct splash_handler *entry, *found = NULL;
    EnterCriticalSection(&args->splash_lock);
    LIST_FOR_EACH_ENTRY(entry, &args->splash_handlers, struct splash_handler, entry)
        if (entry->token == token.value) { found = entry; list_remove(&entry->entry); break; }
    LeaveCriticalSection(&args->splash_lock);
    if (found) { ITypedEventHandler_SplashScreen_IInspectable_Release(found->handler); free(found); }
    return S_OK;
}
static const ISplashScreenVtbl splash_vtbl =
{
    splash_QueryInterface, splash_AddRef, splash_Release, splash_GetIids, splash_GetRuntimeClassName,
    splash_GetTrustLevel, splash_get_ImageLocation, splash_add_Dismissed, splash_remove_Dismissed
};

static HRESULT application_view_activate( struct application_view *view )
{
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs **handlers;
    struct activated_handler *entry;
    struct launch_args *args;
    unsigned int count = 0, i = 0;
    HRESULT hr = S_OK;

    LIST_FOR_EACH_ENTRY( entry, &view->activated, struct activated_handler, entry ) ++count;
    if (!count) return S_OK;
    if (!(handlers = calloc( count, sizeof(*handlers) ))) return E_OUTOFMEMORY;
    if (!(args = calloc( 1, sizeof(*args) ))) { free( handlers ); return E_OUTOFMEMORY; }
    args->IActivatedEventArgs_iface.lpVtbl = &args_vtbl;
    args->ILaunchActivatedEventArgs_iface.lpVtbl = &launch_args_vtbl;
    args->IActivatedEventArgsWithUser_iface.lpVtbl = &launch_user_vtbl;
    args->IPrelaunchActivatedEventArgs_iface.lpVtbl = &launch_prelaunch_vtbl;
    args->ISplashScreen_iface.lpVtbl = &splash_vtbl;
    list_init(&args->splash_handlers);
    InitializeCriticalSection(&args->splash_lock);
    args->ref = 1;
    LIST_FOR_EACH_ENTRY( entry, &view->activated, struct activated_handler, entry )
    {
        handlers[i] = entry->handler;
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_AddRef( handlers[i] );
        ++i;
    }
    for (i = 0; i < count; ++i)
    {
        HRESULT result = ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Invoke( handlers[i],
                &view->ICoreApplicationView_iface, &args->IActivatedEventArgs_iface );
        if (FAILED( result ) && SUCCEEDED( hr )) hr = result;
        ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_Release( handlers[i] );
    }
    IActivatedEventArgs_Release( &args->IActivatedEventArgs_iface );
    free( handlers );
    return hr;
}

struct application_statics
{
    IActivationFactory IActivationFactory_iface;
    ICoreApplication ICoreApplication_iface;
    ICoreImmersiveApplication immersive;
    ICoreApplicationExit exit;
    ICoreApplicationUnhandledError unhandled;
    LONG ref;
};

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct application_statics *impl = CONTAINING_RECORD( iface, struct application_statics, IActivationFactory_iface );
    TRACE( "%p, %s, %p.\n", iface, debugstr_guid( iid ), out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_ICoreApplication ))
        *out = &impl->ICoreApplication_iface;
    else if (IsEqualGUID( iid, &IID_ICoreImmersiveApplication ))
        *out = &impl->immersive;
    else if (IsEqualGUID( iid, &IID_ICoreApplicationExit ))
        *out = &impl->exit;
    else if (IsEqualGUID( iid, &IID_ICoreApplicationUnhandledError ))
        *out = &impl->unhandled;
    if (!*out) return E_NOINTERFACE;
    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct application_statics *impl = CONTAINING_RECORD( iface, struct application_statics, IActivationFactory_iface );
    return InterlockedIncrement( &impl->ref );
}
static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct application_statics *impl = CONTAINING_RECORD( iface, struct application_statics, IActivationFactory_iface );
    return InterlockedDecrement( &impl->ref );
}
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};

DEFINE_IINSPECTABLE( application, ICoreApplication, struct application_statics, IActivationFactory_iface )

static HRESULT WINAPI application_get_Id( ICoreApplication *iface, HSTRING *value )
{
    WCHAR *aumid, *id;
    UINT32 length = 0;
    LONG error;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    error = GetCurrentApplicationUserModelId( &length, NULL );
    if (error != ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32( error );
    if (!(aumid = malloc( length * sizeof(*aumid) ))) return E_OUTOFMEMORY;
    error = GetCurrentApplicationUserModelId( &length, aumid );
    if (error) hr = HRESULT_FROM_WIN32( error );
    else if (!(id = wcschr( aumid, '!' )) || !id[1]) hr = E_UNEXPECTED;
    else hr = WindowsCreateString( id + 1, wcslen( id + 1 ), value );
    free( aumid );
    return hr;
}
enum lifecycle_kind { LIFECYCLE_SUSPENDING, LIFECYCLE_RESUMING, LIFECYCLE_EXITING, LIFECYCLE_UNHANDLED_ERROR };
struct lifecycle_handler
{
    struct list entry;
    IUnknown *handler;
    INT64 token;
    enum lifecycle_kind kind;
};
static SRWLOCK lifecycle_lock = SRWLOCK_INIT;
static struct list lifecycle_handlers = LIST_INIT( lifecycle_handlers );
static INT64 lifecycle_next_token;

static HRESULT lifecycle_add( IUnknown *handler, EventRegistrationToken *token, enum lifecycle_kind kind )
{
    struct lifecycle_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc( sizeof(*entry) ))) return E_OUTOFMEMORY;
    IUnknown_AddRef( handler );
    entry->handler = handler;
    entry->kind = kind;
    AcquireSRWLockExclusive( &lifecycle_lock );
    token->value = entry->token = ++lifecycle_next_token;
    list_add_tail( &lifecycle_handlers, &entry->entry );
    ReleaseSRWLockExclusive( &lifecycle_lock );
    return S_OK;
}
static HRESULT lifecycle_remove( EventRegistrationToken token, enum lifecycle_kind kind )
{
    struct lifecycle_handler *entry, *found = NULL;
    AcquireSRWLockExclusive( &lifecycle_lock );
    LIST_FOR_EACH_ENTRY( entry, &lifecycle_handlers, struct lifecycle_handler, entry )
        if (entry->token == token.value && entry->kind == kind)
        {
            list_remove( &entry->entry );
            found = entry;
            break;
        }
    ReleaseSRWLockExclusive( &lifecycle_lock );
    if (found) { IUnknown_Release( found->handler ); free( found ); }
    return S_OK;
}
DEFINE_IINSPECTABLE_( application_unhandled, ICoreApplicationUnhandledError, struct application_statics,
        impl_from_unhandled, unhandled, &impl->IActivationFactory_iface )

static HRESULT WINAPI application_unhandled_add( ICoreApplicationUnhandledError *iface,
        IEventHandler_UnhandledErrorDetectedEventArgs *handler, EventRegistrationToken *token )
{
    return lifecycle_add( (IUnknown *)handler, token, LIFECYCLE_UNHANDLED_ERROR );
}

static HRESULT WINAPI application_unhandled_remove( ICoreApplicationUnhandledError *iface, EventRegistrationToken token )
{
    return lifecycle_remove( token, LIFECYCLE_UNHANDLED_ERROR );
}

static const ICoreApplicationUnhandledErrorVtbl application_unhandled_vtbl =
{
    application_unhandled_QueryInterface, application_unhandled_AddRef, application_unhandled_Release,
    application_unhandled_GetIids, application_unhandled_GetRuntimeClassName, application_unhandled_GetTrustLevel,
    application_unhandled_add, application_unhandled_remove
};

static HRESULT WINAPI application_add_Suspending( ICoreApplication *iface, IEventHandler_SuspendingEventArgs *handler, EventRegistrationToken *token ) { return lifecycle_add( (IUnknown *)handler, token, LIFECYCLE_SUSPENDING ); }
static HRESULT WINAPI application_remove_Suspending( ICoreApplication *iface, EventRegistrationToken token ) { return lifecycle_remove( token, LIFECYCLE_SUSPENDING ); }
static HRESULT WINAPI application_add_Resuming( ICoreApplication *iface, IEventHandler_IInspectable *handler, EventRegistrationToken *token ) { return lifecycle_add( (IUnknown *)handler, token, LIFECYCLE_RESUMING ); }
static HRESULT WINAPI application_remove_Resuming( ICoreApplication *iface, EventRegistrationToken token ) { return lifecycle_remove( token, LIFECYCLE_RESUMING ); }
static HRESULT WINAPI application_get_Properties( ICoreApplication *iface, IPropertySet **value ) { return E_NOTIMPL; }
static INIT_ONCE view_tls_once = INIT_ONCE_STATIC_INIT;
static DWORD view_tls = TLS_OUT_OF_INDEXES;
static BOOL CALLBACK init_view_tls( INIT_ONCE *once, void *param, void **context )
{
    view_tls = TlsAlloc();
    return view_tls != TLS_OUT_OF_INDEXES;
}
static HRESULT WINAPI application_GetCurrentView( ICoreApplication *iface, ICoreApplicationView **value )
{
    if (!value) return E_POINTER;
    *value = NULL;
    if (!InitOnceExecuteOnce( &view_tls_once, init_view_tls, NULL, NULL )) return E_OUTOFMEMORY;
    if (!(*value = TlsGetValue( view_tls ))) return E_ILLEGAL_METHOD_CALL;
    ICoreApplicationView_AddRef( *value );
    return S_OK;
}
static SRWLOCK main_view_lock = SRWLOCK_INIT;
static ICoreApplicationView *main_view;
DEFINE_IINSPECTABLE_(immersive, ICoreImmersiveApplication, struct application_statics, from_immersive, immersive, &impl->IActivationFactory_iface)
static HRESULT WINAPI immersive_views(ICoreImmersiveApplication *iface, __FIVectorView_1_Windows__CApplicationModel__CCore__CCoreApplicationView **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI immersive_create(ICoreImmersiveApplication *iface, HSTRING type, HSTRING entry, ICoreApplicationView **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI immersive_main(ICoreImmersiveApplication *iface, ICoreApplicationView **out)
{
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&main_view_lock); *out = main_view; if (*out) ICoreApplicationView_AddRef(*out); ReleaseSRWLockShared(&main_view_lock);
    return *out ? S_OK : E_ILLEGAL_METHOD_CALL;
}
static const ICoreImmersiveApplicationVtbl immersive_vtbl = {immersive_QueryInterface, immersive_AddRef, immersive_Release,
    immersive_GetIids, immersive_GetRuntimeClassName, immersive_GetTrustLevel, immersive_views, immersive_create, immersive_main};

DEFINE_IINSPECTABLE_( application_exit, ICoreApplicationExit, struct application_statics, impl_from_exit, exit, &impl->IActivationFactory_iface )

static HRESULT application_notify_exiting( struct application_view *view );
static void (WINAPI *detach_core_window)( ICoreWindow *window );

static HRESULT application_view_uninitialize( struct application_view *view )
{
    IFrameworkView *framework = view->framework_view;

    if (!framework) return S_OK;
    view->framework_view = NULL;
    return IFrameworkView_Uninitialize( framework );
}
static HRESULT (WINAPI *shutdown_core_window)( ICoreWindow *window, void (WINAPI *callback)(void) );

static void WINAPI application_shutdown(void)
{
    ICoreApplicationView *iface = TlsGetValue( view_tls );

    if (iface)
    {
        struct application_view *view = impl_from_view( iface );

        if (view->exiting) return;
        application_notify_exiting( view );
        application_view_uninitialize( view );
        if (view->window) detach_core_window( view->window );
    }
    ExitProcess( 0 );
}

static BOOL application_has_identity(void)
{
    UINT32 length = 0;

    return GetCurrentApplicationUserModelId( &length, NULL ) == ERROR_INSUFFICIENT_BUFFER;
}

static BOOL application_is_packaged_launch(void)
{
    WCHAR declared[MAX_PATH], current[MAX_PATH], mode[16];
    UINT32 length = ARRAY_SIZE(current);
    DWORD size;

    size = GetEnvironmentVariableW( L"WINE_APPX_LAUNCH_MODE", mode, ARRAY_SIZE(mode) );
    if (!size || size >= ARRAY_SIZE(mode) || (wcscmp( mode, L"normal" ) && wcscmp( mode, L"development" )))
        return FALSE;
    size = GetEnvironmentVariableW( L"WINE_APPX_LAUNCH_PACKAGE", declared, ARRAY_SIZE(declared) );
    return size && size < ARRAY_SIZE(declared) && !GetCurrentPackageFullName( &length, current ) &&
           !wcscmp( declared, current ) && application_has_identity();
}

static HRESULT WINAPI application_exit_Exit( ICoreApplicationExit *iface )
{
    ICoreApplicationView *view;
    ICoreWindow *window;
    HRESULT hr;

    if (FAILED(hr = immersive_main( &impl_from_exit(iface)->immersive, &view ))) return hr;
    hr = ICoreApplicationView_get_CoreWindow( view, &window );
    ICoreApplicationView_Release( view );
    if (FAILED(hr)) return hr;
    if (!window) return E_ILLEGAL_METHOD_CALL;
    /* A packaged application's Exit request ends the process. An embedded
     * framework view leaves through its host's regular close sequence. */
    if (shutdown_core_window && application_has_identity())
        hr = shutdown_core_window( window, application_shutdown );
    else
        hr = ICoreWindow_Close( window );
    ICoreWindow_Release( window );
    return hr;
}

static HRESULT WINAPI application_exit_add_Exiting( ICoreApplicationExit *iface,
        IEventHandler_IInspectable *handler, EventRegistrationToken *token )
{
    return lifecycle_add( (IUnknown *)handler, token, LIFECYCLE_EXITING );
}

static HRESULT WINAPI application_exit_remove_Exiting( ICoreApplicationExit *iface, EventRegistrationToken token )
{
    return lifecycle_remove( token, LIFECYCLE_EXITING );
}

static const ICoreApplicationExitVtbl application_exit_vtbl =
{
    application_exit_QueryInterface, application_exit_AddRef, application_exit_Release,
    application_exit_GetIids, application_exit_GetRuntimeClassName, application_exit_GetTrustLevel,
    application_exit_Exit, application_exit_add_Exiting, application_exit_remove_Exiting
};

static HRESULT application_notify_exiting( struct application_view *view )
{
    struct lifecycle_handler *entry;
    IEventHandler_IInspectable **handlers;
    unsigned int count = 0, i = 0;
    HRESULT hr = S_OK, result;

    if (view->exiting) return S_OK;
    view->exiting = TRUE;
    AcquireSRWLockShared( &lifecycle_lock );
    LIST_FOR_EACH_ENTRY( entry, &lifecycle_handlers, struct lifecycle_handler, entry )
        if (entry->kind == LIFECYCLE_EXITING) count++;
    if (!(handlers = calloc( count, sizeof(*handlers) )) && count)
    {
        ReleaseSRWLockShared( &lifecycle_lock );
        return E_OUTOFMEMORY;
    }
    LIST_FOR_EACH_ENTRY( entry, &lifecycle_handlers, struct lifecycle_handler, entry )
        if (entry->kind == LIFECYCLE_EXITING)
        {
            handlers[i] = (IEventHandler_IInspectable *)entry->handler;
            IEventHandler_IInspectable_AddRef( handlers[i++] );
        }
    ReleaseSRWLockShared( &lifecycle_lock );
    for (i = 0; i < count; i++)
    {
        result = IEventHandler_IInspectable_Invoke( handlers[i], NULL, NULL );
        if (FAILED(result) && SUCCEEDED(hr)) hr = result;
        IEventHandler_IInspectable_Release( handlers[i] );
    }
    free( handlers );
    return hr;
}

static INIT_ONCE window_module_once = INIT_ONCE_STATIC_INIT;
static HRESULT (WINAPI *create_core_window)( ICoreWindow **out );

static BOOL CALLBACK load_window_module( INIT_ONCE *once, void *param, void **context )
{
    HMODULE module;
    if (!(module = LoadLibraryExW( L"windows.ui.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 ))) return FALSE;
    create_core_window = (void *)GetProcAddress( module, "__wine_create_core_window" );
    detach_core_window = (void *)GetProcAddress( module, "__wine_detach_core_window" );
    if (!create_core_window || !detach_core_window)
    {
        DWORD error = GetLastError();
        FreeLibrary( module );
        SetLastError( error );
        return FALSE;
    }
    shutdown_core_window = (void *)GetProcAddress( module, "__wine_shutdown_core_window" );
    /* Keep the module loaded while its WinRT objects and factory may exist. */
    return TRUE;
}

static HRESULT application_run_view( ICoreApplication *iface, IFrameworkViewSource *source, BOOL *owns_main_view )
{
    struct application_view *app_view;
    IFrameworkView *view;
    HRESULT hr;

    if (TRACE_ON( model ))
    {
        WCHAR aumid[512];
        UINT32 length = ARRAY_SIZE( aumid );
        LONG error = GetCurrentApplicationUserModelId( &length, aumid );
        if (!error) TRACE( "application identity %s.\n", debugstr_w( aumid ) );
        else TRACE( "application identity unavailable, error %ld.\n", error );
    }
    if (!source) return E_INVALIDARG;
    if (!InitOnceExecuteOnce( &view_tls_once, init_view_tls, NULL, NULL )) return E_OUTOFMEMORY;
    if (TlsGetValue( view_tls )) return E_ILLEGAL_METHOD_CALL;
    if (!(app_view = calloc( 1, sizeof(*app_view) ))) return E_OUTOFMEMORY;
    app_view->ICoreApplicationView_iface.lpVtbl = &view_vtbl;
    app_view->view2.lpVtbl = &view2_vtbl;
    app_view->view3.lpVtbl = &view3_vtbl;
    app_view->view5.lpVtbl = &view5_vtbl;
    if (!(app_view->titlebar = calloc(1, sizeof(*app_view->titlebar)))) { free(app_view); return E_OUTOFMEMORY; }
    app_view->titlebar->iface.lpVtbl = &titlebar_vtbl;
    app_view->titlebar->ref = 1;
    list_init(&app_view->titlebar->handlers);
    app_view->ref = 1;
    list_init( &app_view->activated );
    if (!TlsSetValue( view_tls, &app_view->ICoreApplicationView_iface ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        ICoreApplicationView_Release( &app_view->ICoreApplicationView_iface );
        return hr;
    }
    AcquireSRWLockExclusive(&main_view_lock);
    if (!main_view)
    {
        main_view = &app_view->ICoreApplicationView_iface;
        if (owns_main_view) *owns_main_view = TRUE;
    }
    ReleaseSRWLockExclusive(&main_view_lock);
    hr = IFrameworkViewSource_CreateView( source, &view );
    if (SUCCEEDED( hr ) && !view) hr = E_UNEXPECTED;
    if (SUCCEEDED( hr ))
    {
        hr = IFrameworkView_Initialize( view, &app_view->ICoreApplicationView_iface );
        if (SUCCEEDED( hr ))
        {
            app_view->framework_view = view;
            if (InitOnceExecuteOnce( &window_module_once, load_window_module, NULL, NULL ))
                hr = create_core_window( &app_view->window );
            else hr = HRESULT_FROM_WIN32( GetLastError() );
            if (SUCCEEDED( hr ))
                hr = IFrameworkView_SetWindow( view, app_view->window );
            if (SUCCEEDED( hr )) hr = IFrameworkView_Load( view, NULL );
            if (SUCCEEDED( hr )) hr = application_view_activate( app_view );
            if (SUCCEEDED( hr ))
            {
                hr = IFrameworkView_Run( view );
                if (SUCCEEDED( hr )) hr = application_notify_exiting( app_view );
            }
            {
                HRESULT uninit_hr = application_view_uninitialize( app_view );
                if (SUCCEEDED( hr )) hr = uninit_hr;
            }
            if (app_view->window) detach_core_window( app_view->window );
        }
        IFrameworkView_Release( view );
    }
    AcquireSRWLockExclusive(&main_view_lock);
    if (main_view == &app_view->ICoreApplicationView_iface) main_view = NULL;
    ReleaseSRWLockExclusive(&main_view_lock);
    TlsSetValue( view_tls, NULL );
    ICoreApplicationView_Release( &app_view->ICoreApplicationView_iface );
    return hr;
}
struct application_run_context
{
    ICoreApplication *application;
    IAgileReference *source;
    HRESULT result;
};

static DWORD WINAPI application_view_thread(void *parameter)
{
    struct application_run_context *context = parameter;
    BOOL owns_main_view = FALSE;
    IFrameworkViewSource *source;
    HRESULT hr;

    if (FAILED(hr = RoInitialize(RO_INIT_SINGLETHREADED)))
    {
        context->result = hr;
        return 0;
    }
    hr = IAgileReference_Resolve(context->source, &IID_IFrameworkViewSource, (void **)&source);
    if (SUCCEEDED(hr))
    {
        hr = application_run_view( context->application, source, &owns_main_view );
        IFrameworkViewSource_Release(source);
        /* The launcher owns the lifetime of a packaged app's main view. Its
         * process detach callbacks can retain apartment-bound view objects. */
        if (SUCCEEDED(hr) && owns_main_view && application_is_packaged_launch()) ExitProcess( 0 );
    }
    context->result = hr;
    RoUninitialize();
    return 0;
}

static HRESULT WINAPI application_Run( ICoreApplication *iface, IFrameworkViewSource *source )
{
    struct application_run_context context = { .application = iface };
    APTTYPE apartment;
    APTTYPEQUALIFIER qualifier;
    HANDLE thread;
    HRESULT hr;
    DWORD index;

    if (!source) return E_INVALIDARG;
    if (FAILED(hr = CoGetApartmentType(&apartment, &qualifier))) return hr;
    if (apartment == APTTYPE_STA || apartment == APTTYPE_MAINSTA) return application_run_view( iface, source, NULL );
    hr = RoGetAgileReference(AGILEREFERENCE_DEFAULT, &IID_IFrameworkViewSource, (IUnknown *)source, &context.source);
    if (FAILED(hr)) return hr;
    if (!(thread = CreateThread(NULL, 0, application_view_thread, &context, 0, NULL)))
        hr = HRESULT_FROM_WIN32(GetLastError());
    else
    {
        hr = CoWaitForMultipleHandles(0, INFINITE, 1, &thread, &index);
        /* The context lives on this stack until the view thread has finished. */
        if (FAILED(hr)) WaitForSingleObject(thread, INFINITE);
        else hr = context.result;
        CloseHandle(thread);
    }
    IAgileReference_Release(context.source);
    return hr;
}

static HRESULT WINAPI application_RunWithActivationFactories( ICoreApplication *iface, IGetActivationFactory *factory ) { return E_NOTIMPL; }
static const ICoreApplicationVtbl application_vtbl =
{
    application_QueryInterface, application_AddRef, application_Release, application_GetIids,
    application_GetRuntimeClassName, application_GetTrustLevel, application_get_Id,
    application_add_Suspending, application_remove_Suspending, application_add_Resuming,
    application_remove_Resuming, application_get_Properties, application_GetCurrentView,
    application_Run, application_RunWithActivationFactories
};
static struct application_statics application_statics = {{&factory_vtbl}, {&application_vtbl}, {&immersive_vtbl}, {&application_exit_vtbl}, {&application_unhandled_vtbl}, 1};
IActivationFactory *core_application_factory = &application_statics.IActivationFactory_iface;
