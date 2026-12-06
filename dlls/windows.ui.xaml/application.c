/* Windows.UI.Xaml.Application activation and composable instance.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#include "private.h"
#include "appmodel.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* The controlling outer is owned by the lifecycle, not by the inner object:
 * retaining it here would create a reference cycle with a composed application. */
struct xaml_application
{
    IInspectable inner;
    IApplication application;
    IApplication3 application3;
    INT32 high_contrast_adjustment;
    IInspectable *resources;
    CRITICAL_SECTION events_lock;
    struct application_event_handler *events;
    LONGLONG next_event_token;
    IInspectable *outer;
    BOOL core_hosted;
    LONG ref;
};

struct application_event_handler
{
    struct application_event_handler *next;
    IUnknown *handler;
    LONGLONG token;
    unsigned int kind;
};

static struct xaml_application *impl_from_inner( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_application, inner );
}

static struct xaml_application *impl_from_application( IApplication *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_application, application );
}

static HRESULT WINAPI inner_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    struct xaml_application *application = impl_from_inner( iface );
    TRACE( "inner %p, iid %s, out %p\n", iface, debugstr_guid(iid), out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ))
        *out = &application->inner;
    else if (IsEqualGUID( iid, &IID_IApplication ))
        *out = &application->application;
    else if (!application->core_hosted && IsEqualGUID( iid, &IID_IApplication3 ))
        *out = &application->application3;
    else
        return E_NOINTERFACE;
    if (*out == &application->inner) IInspectable_AddRef( &application->inner );
    else if (*out == &application->application) IApplication_AddRef( &application->application );
    else IApplication3_AddRef( &application->application3 );
    return S_OK;
}

static ULONG WINAPI inner_AddRef( IInspectable *iface )
{
    return InterlockedIncrement( &impl_from_inner( iface )->ref );
}

static ULONG WINAPI inner_Release( IInspectable *iface )
{
    struct xaml_application *application = impl_from_inner( iface );
    ULONG ref = InterlockedDecrement( &application->ref );
    if (!ref)
    {
        struct application_event_handler *event, *next;
        for (event = application->events; event; event = next)
        {
            next = event->next;
            IUnknown_Release(event->handler);
            free(event);
        }
        if (application->resources) IInspectable_Release(application->resources);
        DeleteCriticalSection(&application->events_lock);
        free( application );
    }
    return ref;
}

static HRESULT WINAPI inner_GetIids( IInspectable *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI inner_GetRuntimeClassName( IInspectable *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Application";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}

static HRESULT WINAPI inner_GetTrustLevel( IInspectable *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static const IInspectableVtbl inner_vtbl =
{
    inner_QueryInterface, inner_AddRef, inner_Release, inner_GetIids,
    inner_GetRuntimeClassName, inner_GetTrustLevel
};

static HRESULT WINAPI application_QueryInterface( IApplication *iface, REFIID iid, void **out )
{
    struct xaml_application *application = impl_from_application( iface );
    TRACE( "application %p, iid %s, out %p\n", iface, debugstr_guid(iid), out );
    return IInspectable_QueryInterface( application->outer ? application->outer : &application->inner, iid, out );
}

static ULONG WINAPI application_AddRef( IApplication *iface )
{
    struct xaml_application *application = impl_from_application( iface );
    return IInspectable_AddRef( application->outer ? application->outer : &application->inner );
}

static ULONG WINAPI application_Release( IApplication *iface )
{
    struct xaml_application *application = impl_from_application( iface );
    return IInspectable_Release( application->outer ? application->outer : &application->inner );
}

static HRESULT WINAPI application_GetIids( IApplication *iface, ULONG *count, IID **iids )
{
    return inner_GetIids( &impl_from_application( iface )->inner, count, iids );
}
static HRESULT WINAPI application_GetRuntimeClassName( IApplication *iface, HSTRING *name )
{
    return inner_GetRuntimeClassName( &impl_from_application( iface )->inner, name );
}
static HRESULT WINAPI application_GetTrustLevel( IApplication *iface, TrustLevel *level )
{
    return inner_GetTrustLevel( &impl_from_application( iface )->inner, level );
}
static HRESULT WINAPI application_get_Resources( IApplication *iface, IInspectable **value )
{
    struct xaml_application *application = impl_from_application(iface);
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    if (application->core_hosted) return E_NOTIMPL;
    if (!application->resources && FAILED(hr = xaml_create_resource_dictionary(TRUE, &application->resources))) return hr;
    *value = application->resources;
    IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT WINAPI application_put_Resources( IApplication *iface, IInspectable *value ) { TRACE("application_put_Resources\n"); return E_NOTIMPL; }
static HRESULT WINAPI application_get_DebugSettings( IApplication *iface, IInspectable **value ) { TRACE("application_get_DebugSettings\n"); return E_NOTIMPL; }
static HRESULT WINAPI application_get_RequestedTheme( IApplication *iface, INT32 *value ) { TRACE("application_get_RequestedTheme\n"); return E_NOTIMPL; }
static HRESULT WINAPI application_put_RequestedTheme( IApplication *iface, INT32 value ) { TRACE("application_put_RequestedTheme\n"); return E_NOTIMPL; }
static HRESULT add_application_event(IApplication *iface, IUnknown *handler, EventRegistrationToken *token, unsigned int kind)
{
    struct xaml_application *application = impl_from_application(iface);
    struct application_event_handler *event;
    if (!handler || !token) return E_POINTER;
    if (application->core_hosted) return E_NOTIMPL;
    if (!(event = malloc(sizeof(*event)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(handler);
    event->handler = handler;
    event->kind = kind;
    EnterCriticalSection(&application->events_lock);
    event->token = ++application->next_event_token;
    event->next = application->events;
    application->events = event;
    token->value = event->token;
    LeaveCriticalSection(&application->events_lock);
    return S_OK;
}
static HRESULT remove_application_event(IApplication *iface, EventRegistrationToken token, unsigned int kind)
{
    struct xaml_application *application = impl_from_application(iface);
    struct application_event_handler **link, *event = NULL;
    if (application->core_hosted) return E_NOTIMPL;
    EnterCriticalSection(&application->events_lock);
    for (link = &application->events; *link; link = &(*link)->next)
        if ((*link)->token == token.value && (*link)->kind == kind)
        { event = *link; *link = event->next; break; }
    LeaveCriticalSection(&application->events_lock);
    if (event) { IUnknown_Release(event->handler); free(event); }
    return S_OK;
}
static HRESULT WINAPI application_add_UnhandledException( IApplication *iface, IUnknown *handler, EventRegistrationToken *token ) { return add_application_event(iface, handler, token, 0); }
static HRESULT WINAPI application_remove_UnhandledException( IApplication *iface, EventRegistrationToken token ) { return remove_application_event(iface, token, 0); }
static HRESULT WINAPI application_add_Suspending( IApplication *iface, IUnknown *handler, EventRegistrationToken *token ) { return add_application_event(iface, handler, token, 1); }
static HRESULT WINAPI application_remove_Suspending( IApplication *iface, EventRegistrationToken token ) { return remove_application_event(iface, token, 1); }
static HRESULT WINAPI application_add_Resuming( IApplication *iface, IUnknown *handler, EventRegistrationToken *token ) { return add_application_event(iface, handler, token, 2); }
static HRESULT WINAPI application_remove_Resuming( IApplication *iface, EventRegistrationToken token ) { return remove_application_event(iface, token, 2); }
static HRESULT WINAPI application_Exit( IApplication *iface )
{
    ICoreApplicationExit *core;
    HRESULT hr;

    if (!impl_from_application( iface )->core_hosted) return xaml_lifecycle_request_exit();
    if (FAILED( hr = xaml_get_core_application_factory( &IID_ICoreApplicationExit, (void **)&core ))) return hr;
    hr = ICoreApplicationExit_Exit( core );
    ICoreApplicationExit_Release( core );
    return hr;
}

static const IApplicationVtbl application_vtbl =
{
    application_QueryInterface, application_AddRef, application_Release, application_GetIids,
    application_GetRuntimeClassName, application_GetTrustLevel, application_get_Resources,
    application_put_Resources, application_get_DebugSettings, application_get_RequestedTheme,
    application_put_RequestedTheme, application_add_UnhandledException, application_remove_UnhandledException,
    application_add_Suspending, application_remove_Suspending, application_add_Resuming,
    application_remove_Resuming, application_Exit
};

DEFINE_IINSPECTABLE_( application3, IApplication3, struct xaml_application, impl_from_application3,
                     application3, impl->outer ? impl->outer : &impl->inner )
static HRESULT WINAPI application3_get_HighContrastAdjustment( IApplication3 *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_application3(iface)->high_contrast_adjustment;
    return S_OK;
}
static HRESULT WINAPI application3_put_HighContrastAdjustment( IApplication3 *iface, INT32 value )
{
    impl_from_application3(iface)->high_contrast_adjustment = value;
    return S_OK;
}
static const IApplication3Vtbl application3_vtbl =
{
    application3_QueryInterface, application3_AddRef, application3_Release, application3_GetIids,
    application3_GetRuntimeClassName, application3_GetTrustLevel,
    application3_get_HighContrastAdjustment, application3_put_HighContrastAdjustment
};

static struct xaml_application *allocate_application( IInspectable *outer )
{
    struct xaml_application *application;

    if (!(application = calloc( 1, sizeof(*application) ))) return NULL;
    application->inner.lpVtbl = &inner_vtbl;
    application->application.lpVtbl = &application_vtbl;
    application->application3.lpVtbl = &application3_vtbl;
    application->high_contrast_adjustment = -1;
    InitializeCriticalSection( &application->events_lock );
    application->outer = outer;
    application->ref = 1;
    return application;
}

/* Called on the UI thread by IApplicationFactory::CreateInstance. */
HRESULT xaml_create_application( IInspectable *outer, IInspectable **inner, IInspectable **instance )
{
    struct xaml_application *application;
    HRESULT hr;

    if (!inner || !instance) return E_POINTER;
    *inner = NULL;
    *instance = NULL;
    if (!(application = allocate_application( outer ))) return E_OUTOFMEMORY;
    if (FAILED( hr = xaml_lifecycle_set_application( outer, &application->application ) ))
    {
        IInspectable_Release( &application->inner );
        return hr;
    }
    *inner = &application->inner;
    *instance = (IInspectable *)&application->application;
    IApplication_AddRef( &application->application );
    return S_OK;
}

struct application_factory
{
    IActivationFactory activation;
    IApplicationStatics statics;
    IApplicationFactory factory;
    LONG ref;
};

static struct application_factory *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct application_factory, activation );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct application_factory *factory = impl_from_activation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &factory->activation;
    else if (IsEqualGUID( iid, &IID_IApplicationStatics ))
        *out = &factory->statics;
    else if (IsEqualGUID( iid, &IID_IApplicationFactory ))
        *out = &factory->factory;
    else
        return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_activation( iface )->ref );
}
static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_activation( iface )->ref );
}
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return inner_GetRuntimeClassName( NULL, name );
}
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    return inner_GetTrustLevel( NULL, level );
}
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IInspectable *inner;
    HRESULT hr;
    if (!instance) return E_POINTER;
    if (SUCCEEDED( hr = xaml_create_application( NULL, &inner, instance ))) IInspectable_Release( inner );
    return hr;
}
static const IActivationFactoryVtbl activation_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};

DEFINE_IINSPECTABLE_( statics, IApplicationStatics, struct application_factory, impl_from_statics,
        statics, &impl->activation )
static BOOL CALLBACK init_core_hosted_application( INIT_ONCE *once, void *param, void **context )
{
    struct xaml_application *application;

    if (!(application = allocate_application( NULL ))) return FALSE;
    application->core_hosted = TRUE;
    *context = application;
    return TRUE;
}

static HRESULT WINAPI statics_get_Current( IApplicationStatics *iface, IInspectable **value )
{
    static INIT_ONCE core_hosted_once = INIT_ONCE_STATIC_INIT;
    struct xaml_application *application;
    ICoreImmersiveApplication *core;
    ICoreApplicationView *view;
    UINT32 length = 0;
    BOOL has_run;
    HRESULT hr;

    hr = xaml_lifecycle_get_current_application( value, &has_run );
    if (hr != RPC_E_WRONG_THREAD || has_run) return hr;

    /* A packaged CoreApplication can use Application.Current to exit without
     * a XAML run. Its application object only supports lifecycle shutdown. */
    if (GetCurrentApplicationUserModelId( &length, NULL ) != ERROR_INSUFFICIENT_BUFFER) return hr;
    if (FAILED( hr = xaml_get_core_application_factory( &IID_ICoreImmersiveApplication, (void **)&core ))) return hr;
    hr = ICoreImmersiveApplication_get_MainView( core, &view );
    ICoreImmersiveApplication_Release( core );
    if (hr == E_ILLEGAL_METHOD_CALL) return RPC_E_WRONG_THREAD;
    if (FAILED( hr )) return hr;
    ICoreApplicationView_Release( view );

    if (!InitOnceExecuteOnce( &core_hosted_once, init_core_hosted_application, NULL, (void **)&application ))
        return E_OUTOFMEMORY;
    *value = (IInspectable *)&application->application;
    IInspectable_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI statics_Start( IApplicationStatics *iface, IApplicationInitializationCallback *callback )
{
    return xaml_lifecycle_start( callback );
}
static HRESULT WINAPI statics_LoadComponent( IApplicationStatics *iface, IInspectable *component, IInspectable *uri )
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    IUriRuntimeClass *locator = NULL;
    HSTRING path = NULL;
    const WCHAR *raw;
    WCHAR *resource = NULL;
    BYTE *xbf = NULL;
    UINT32 length, size, kind;
    HMODULE module = NULL;
    HRESULT hr;

    if (!component || !uri) return E_POINTER;
    if (FAILED(hr = IInspectable_QueryInterface(uri, &IID_IUriRuntimeClass, (void **)&locator))) return hr;
    if (FAILED(hr = IUriRuntimeClass_get_RawUri(locator, &path))) goto done;
    raw = WindowsGetStringRawBuffer(path, &length);
    if (length < 11 || _wcsnicmp(raw, L"ms-appx://", 10) || raw[10] != '/') { hr = E_NOTIMPL; goto done; }
    raw += 10;
    length -= 10;
    if (length < 6 || raw[0] != '/' || _wcsicmp(raw + length - 5, L".xaml")) { hr = E_INVALIDARG; goto done; }
    if (!(resource = malloc(((SIZE_T)length + 6) * sizeof(*resource)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(resource, L"Files"); wcscat(resource, raw);
    wcscpy(resource + 5 + length - 5, L".xbf");
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource"))) { hr = E_NOTIMPL; goto done; }
    if (FAILED(hr = read_resource(resource, &xbf, &size, &kind))) goto done;
    if (kind != 2) { hr = E_FAIL; goto done; }
    TRACE("loading XBF %s\n", debugstr_w(resource));
    hr = xaml_load_xbf(component, xbf, size, path);
done:
    if (module) FreeLibrary(module);
    CoTaskMemFree(xbf);
    free(resource);
    WindowsDeleteString(path);
    if (locator) IUriRuntimeClass_Release(locator);
    return hr;
}
static HRESULT WINAPI statics_LoadComponentWithResourceLocation( IApplicationStatics *iface, IInspectable *component,
        IInspectable *uri, INT32 location )
{
    if (location) return E_NOTIMPL;
    return statics_LoadComponent(iface, component, uri);
}
static const IApplicationStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName,
    statics_GetTrustLevel, statics_get_Current, statics_Start, statics_LoadComponent,
    statics_LoadComponentWithResourceLocation
};

DEFINE_IINSPECTABLE_( composable, IApplicationFactory, struct application_factory, impl_from_composable,
        factory, &impl->activation )
static HRESULT WINAPI composable_CreateInstance( IApplicationFactory *iface, IInspectable *outer,
        IInspectable **inner, IInspectable **instance )
{
    return xaml_create_application( outer, inner, instance );
}
static const IApplicationFactoryVtbl composable_vtbl =
{
    composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids,
    composable_GetRuntimeClassName, composable_GetTrustLevel, composable_CreateInstance
};

static struct application_factory application_factory =
{
    { &activation_vtbl }, { &statics_vtbl }, { &composable_vtbl }, 1
};
IActivationFactory *xaml_application_factory = &application_factory.activation;
