/* WinRT Windows.ApplicationModel.Core implementation
 *
 * Copyright (C) 2026 XodusNexus contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#define WIDL_using_Windows_UI_Core
#include "private.h"
#include "coreapplication_private.h"
#include "objbase.h"
#include "oleauto.h"
#include "roapi.h"
#include "windows.ui.core.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);
WINE_DECLARE_DEBUG_CHANNEL(coreview);

/* Bounded local model of the private FinalUnhandledErrorDetected source.
 *
 * Timing/thread policy of the real private source is not proven. This provider
 * dispatches synchronously on the thread that calls RoReportUnhandledError, and
 * it never holds its registration lock across a user Invoke/Release. Only agile
 * handlers are supported: removal or the final snapshot release may happen in
 * a different apartment from registration.
 *
 * Propagate()/Handled semantics follow the public documentation: Handled starts
 * FALSE, Propagate() marks the error handled and returns the reported error
 * HRESULT so that a language projection can throw it, and a failed handler
 * Invoke clears the handled state again. The provider itself does not terminate
 * the process; the caller's existing failure path is preserved. */

struct coreapplication
{
    IActivationFactory IActivationFactory_iface;
    ICoreApplicationPrivate ICoreApplicationPrivate_iface;
    ICoreApplication ICoreApplication_iface;
    LONG ref;
};

struct handler_entry
{
    struct list entry;
    LONG ref; /* internal: the list owns one, dispatch snapshots pin */
    IEventHandler_UnhandledErrorDetectedEventArgs *handler;
    EventRegistrationToken token;
};

struct unhandled_error
{
    IUnhandledError IUnhandledError_iface;
    LONG ref;
    HRESULT error;
    BSTR description;
    BSTR restricted_description;
    BSTR capability_sid;
    LONG handled;
};

struct unhandled_error_args
{
    IUnhandledErrorDetectedEventArgs IUnhandledErrorDetectedEventArgs_iface;
    LONG ref;
    struct unhandled_error *error;
};

static const struct IActivationFactoryVtbl coreapplication_factory_vtbl;
static const ICoreApplicationPrivateVtbl coreapplication_private_vtbl;
static const ICoreApplicationVtbl coreapplication_public_vtbl;
static const IUnhandledErrorVtbl unhandled_error_vtbl;
static const IUnhandledErrorDetectedEventArgsVtbl unhandled_error_args_vtbl;

static struct coreapplication coreapplication_instance =
{
    {&coreapplication_factory_vtbl},
    {&coreapplication_private_vtbl},
    {&coreapplication_public_vtbl},
    1,
};

IActivationFactory *coreapplication_factory = &coreapplication_instance.IActivationFactory_iface;

static CRITICAL_SECTION handler_lock;
static INIT_ONCE handler_lock_once = INIT_ONCE_STATIC_INIT;
static struct list handler_list = LIST_INIT(handler_list);
static LONG64 handler_token_counter;

static inline struct coreapplication *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct coreapplication, IActivationFactory_iface );
}

static inline struct coreapplication *impl_from_ICoreApplicationPrivate( ICoreApplicationPrivate *iface )
{
    return CONTAINING_RECORD( iface, struct coreapplication, ICoreApplicationPrivate_iface );
}

static inline struct unhandled_error *impl_from_IUnhandledError( IUnhandledError *iface )
{
    return CONTAINING_RECORD( iface, struct unhandled_error, IUnhandledError_iface );
}

static inline struct unhandled_error_args *impl_from_IUnhandledErrorDetectedEventArgs(
        IUnhandledErrorDetectedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct unhandled_error_args, IUnhandledErrorDetectedEventArgs_iface );
}

static BOOL CALLBACK init_handler_lock( INIT_ONCE *once, void *param, void **context )
{
    InitializeCriticalSection( &handler_lock );
    return TRUE;
}

static void ensure_handler_lock(void)
{
    InitOnceExecuteOnce( &handler_lock_once, init_handler_lock, NULL, NULL );
}

static EventRegistrationToken next_handler_token(void)
{
    EventRegistrationToken token;

    do
    {
        token.value = InterlockedIncrement64( &handler_token_counter );
    }
    while (!token.value);

    return token;
}

static BOOLEAN handler_is_agile( IEventHandler_UnhandledErrorDetectedEventArgs *handler )
{
    IAgileObject *agile;
    HRESULT hr;

    hr = IUnknown_QueryInterface( (IUnknown *)handler, &IID_IAgileObject, (void **)&agile );
    if (FAILED(hr)) return FALSE;

    IAgileObject_Release( agile );
    return TRUE;
}

/* Registration entries are internally owned. The list holds one reference and a
 * dispatch snapshot pins the entry with another one while it is under the list
 * lock. No external AddRef/Release/Invoke is allowed under that lock: a delegate
 * AddRef may validly re-enter registration or removal. The handler is immutable
 * while its entry is pinned, and the external handler reference is only released
 * by handler_entry_release() outside the lock. */
static struct handler_entry *handler_entry_addref( struct handler_entry *entry )
{
    InterlockedIncrement( &entry->ref );
    return entry;
}

static void handler_entry_release( struct handler_entry *entry )
{
    if (!InterlockedDecrement( &entry->ref ))
    {
        IEventHandler_UnhandledErrorDetectedEventArgs_Release( entry->handler );
        free( entry );
    }
}

/* IUnhandledError: owned error data for one reported error. */
static HRESULT WINAPI unhandled_error_QueryInterface( IUnhandledError *iface, REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnhandledError ))
    {
        *out = iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI unhandled_error_AddRef( IUnhandledError *iface )
{
    struct unhandled_error *error = impl_from_IUnhandledError( iface );
    ULONG ref = InterlockedIncrement( &error->ref );

    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI unhandled_error_Release( IUnhandledError *iface )
{
    struct unhandled_error *error = impl_from_IUnhandledError( iface );
    ULONG ref = InterlockedDecrement( &error->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        SysFreeString( error->description );
        SysFreeString( error->restricted_description );
        SysFreeString( error->capability_sid );
        free( error );
    }

    return ref;
}

static HRESULT WINAPI unhandled_error_GetIids( IUnhandledError *iface, ULONG *count, IID **iids )
{
    IID *array;

    if (!count || !iids) return E_POINTER;

    if (!(array = CoTaskMemAlloc( sizeof(*array) ))) return E_OUTOFMEMORY;

    array[0] = IID_IUnhandledError;
    *count = 1;
    *iids = array;
    return S_OK;
}

static HRESULT WINAPI unhandled_error_GetRuntimeClassName( IUnhandledError *iface, HSTRING *name )
{
    if (!name) return E_POINTER;

    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_UnhandledError,
                                ARRAY_SIZE(RuntimeClass_Windows_ApplicationModel_Core_UnhandledError) - 1,
                                name );
}

static HRESULT WINAPI unhandled_error_GetTrustLevel( IUnhandledError *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;

    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI unhandled_error_get_Handled( IUnhandledError *iface, boolean *value )
{
    struct unhandled_error *error = impl_from_IUnhandledError( iface );

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;

    *value = InterlockedCompareExchange( &error->handled, 0, 0 );
    return S_OK;
}

static HRESULT WINAPI unhandled_error_Propagate( IUnhandledError *iface )
{
    struct unhandled_error *error = impl_from_IUnhandledError( iface );

    TRACE( "iface %p, error %#lx, description %s.\n", iface, error->error,
           debugstr_w( error->description ) );

    /* Propagate marks the error handled and returns the reported failure so that
     * a language projection can throw a language-specific exception. The caller
     * decides whether to catch it and continue or let it escape. */
    InterlockedExchange( &error->handled, TRUE );
    return error->error;
}

static const IUnhandledErrorVtbl unhandled_error_vtbl =
{
    unhandled_error_QueryInterface,
    unhandled_error_AddRef,
    unhandled_error_Release,
    unhandled_error_GetIids,
    unhandled_error_GetRuntimeClassName,
    unhandled_error_GetTrustLevel,
    unhandled_error_get_Handled,
    unhandled_error_Propagate,
};

static HRESULT unhandled_error_create( IRestrictedErrorInfo *info, struct unhandled_error **out )
{
    struct unhandled_error *error;
    BSTR description = NULL, restricted = NULL, sid = NULL;
    HRESULT error_code = E_FAIL;
    HRESULT hr;

    hr = IRestrictedErrorInfo_GetErrorDetails( info, &description, &error_code, &restricted, &sid );
    if (FAILED(hr))
    {
        WARN( "GetErrorDetails failed, hr %#lx.\n", hr );
        return hr;
    }

    if (!(error = calloc( 1, sizeof(*error) )))
    {
        SysFreeString( description );
        SysFreeString( restricted );
        SysFreeString( sid );
        return E_OUTOFMEMORY;
    }

    error->IUnhandledError_iface.lpVtbl = &unhandled_error_vtbl;
    error->ref = 1;
    error->error = error_code;
    error->description = description;
    error->restricted_description = restricted;
    error->capability_sid = sid;
    error->handled = FALSE;

    *out = error;
    return S_OK;
}

/* IUnhandledErrorDetectedEventArgs: one event payload shared by all handlers. */
static HRESULT WINAPI unhandled_error_args_QueryInterface( IUnhandledErrorDetectedEventArgs *iface,
        REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUnhandledErrorDetectedEventArgs ))
    {
        *out = iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI unhandled_error_args_AddRef( IUnhandledErrorDetectedEventArgs *iface )
{
    struct unhandled_error_args *args = impl_from_IUnhandledErrorDetectedEventArgs( iface );
    ULONG ref = InterlockedIncrement( &args->ref );

    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI unhandled_error_args_Release( IUnhandledErrorDetectedEventArgs *iface )
{
    struct unhandled_error_args *args = impl_from_IUnhandledErrorDetectedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &args->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        IUnhandledError_Release( &args->error->IUnhandledError_iface );
        free( args );
    }

    return ref;
}

static HRESULT WINAPI unhandled_error_args_GetIids( IUnhandledErrorDetectedEventArgs *iface,
        ULONG *count, IID **iids )
{
    IID *array;

    if (!count || !iids) return E_POINTER;

    if (!(array = CoTaskMemAlloc( sizeof(*array) ))) return E_OUTOFMEMORY;

    array[0] = IID_IUnhandledErrorDetectedEventArgs;
    *count = 1;
    *iids = array;
    return S_OK;
}

static HRESULT WINAPI unhandled_error_args_GetRuntimeClassName( IUnhandledErrorDetectedEventArgs *iface,
        HSTRING *name )
{
    if (!name) return E_POINTER;

    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_UnhandledErrorDetectedEventArgs,
                                ARRAY_SIZE(RuntimeClass_Windows_ApplicationModel_Core_UnhandledErrorDetectedEventArgs) - 1,
                                name );
}

static HRESULT WINAPI unhandled_error_args_GetTrustLevel( IUnhandledErrorDetectedEventArgs *iface,
        TrustLevel *level )
{
    if (!level) return E_POINTER;

    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI unhandled_error_args_get_UnhandledError( IUnhandledErrorDetectedEventArgs *iface,
        IUnhandledError **value )
{
    struct unhandled_error_args *args = impl_from_IUnhandledErrorDetectedEventArgs( iface );

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;

    *value = &args->error->IUnhandledError_iface;
    IUnhandledError_AddRef( *value );
    return S_OK;
}

static const IUnhandledErrorDetectedEventArgsVtbl unhandled_error_args_vtbl =
{
    unhandled_error_args_QueryInterface,
    unhandled_error_args_AddRef,
    unhandled_error_args_Release,
    unhandled_error_args_GetIids,
    unhandled_error_args_GetRuntimeClassName,
    unhandled_error_args_GetTrustLevel,
    unhandled_error_args_get_UnhandledError,
};

static HRESULT unhandled_error_args_create( IRestrictedErrorInfo *info, struct unhandled_error_args **out )
{
    struct unhandled_error_args *args;
    HRESULT hr;

    if (!(args = calloc( 1, sizeof(*args) ))) return E_OUTOFMEMORY;

    args->IUnhandledErrorDetectedEventArgs_iface.lpVtbl = &unhandled_error_args_vtbl;
    args->ref = 1;

    hr = unhandled_error_create( info, &args->error );
    if (FAILED(hr))
    {
        free( args );
        return hr;
    }

    *out = args;
    return S_OK;
}

static HRESULT dispatch_unhandled_error( IRestrictedErrorInfo *info )
{
    struct unhandled_error_args *args;
    struct handler_entry **snapshot = NULL;
    struct handler_entry *entry;
    SIZE_T count = 0, i;
    HRESULT hr;

    ensure_handler_lock();

    /* Count and pin the entries under the lock using only internal refcounts and
     * immutable field reads. No external AddRef/Release/Invoke happens here, so
     * a delegate AddRef cannot re-enter and mutate the traversed list. */
    EnterCriticalSection( &handler_lock );
    LIST_FOR_EACH_ENTRY( entry, &handler_list, struct handler_entry, entry ) count++;
    if (count)
    {
        if (!(snapshot = calloc( count, sizeof(*snapshot) )))
        {
            LeaveCriticalSection( &handler_lock );
            return E_OUTOFMEMORY;
        }

        i = 0;
        LIST_FOR_EACH_ENTRY( entry, &handler_list, struct handler_entry, entry )
            snapshot[i++] = handler_entry_addref( entry );
    }
    LeaveCriticalSection( &handler_lock );

    if (!count) return S_OK;

    hr = unhandled_error_args_create( info, &args );
    if (FAILED(hr))
    {
        for (i = 0; i < count; i++) handler_entry_release( snapshot[i] );
        free( snapshot );
        return hr;
    }

    for (i = 0; i < count; i++)
    {
        entry = snapshot[i];

        hr = IEventHandler_UnhandledErrorDetectedEventArgs_Invoke( entry->handler,
                (IInspectable *)&coreapplication_instance.IActivationFactory_iface,
                &args->IUnhandledErrorDetectedEventArgs_iface );
        if (FAILED(hr))
        {
            /* Public documentation: returning a failure from any delegate clears
             * the handled state of the error. */
            WARN( "handler %p returned %#lx, clearing handled state.\n", entry->handler, hr );
            InterlockedExchange( &args->error->handled, FALSE );
        }
    }

    IUnhandledErrorDetectedEventArgs_Release( &args->IUnhandledErrorDetectedEventArgs_iface );
    for (i = 0; i < count; i++) handler_entry_release( snapshot[i] );
    free( snapshot );

    return S_OK;
}

HRESULT WINAPI NexusCoreApplicationReportUnhandledError( IRestrictedErrorInfo *info )
{
    TRACE( "info %p.\n", info );

    if (!info) return E_INVALIDARG;

    return dispatch_unhandled_error( info );
}

static BOOL is_current_full_trust_desktop(void)
{
    BOOL (WINAPI *is_full_trust)(void);
    HMODULE kernelbase = GetModuleHandleW( L"kernelbase.dll" );

    return kernelbase && (is_full_trust = (void *)GetProcAddress( kernelbase,
           "__wine_current_package_has_full_trust_entry" )) && is_full_trust();
}

/* CoreApplication activation factory and private interface. */
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct coreapplication *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

#if defined(__x86_64__) && !defined(__arm64ec__)
    /* Only the x64 calling convention is known for the private event slots. */
    if (IsEqualGUID( iid, &IID_ICoreApplicationPrivate ))
    {
        *out = &impl->ICoreApplicationPrivate_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }
#endif

    if (IsEqualGUID( iid, &IID_ICoreApplication ) && is_current_full_trust_desktop())
    {
        *out = &impl->ICoreApplication_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct coreapplication *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );

    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct coreapplication *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    BOOL desktop = is_current_full_trust_desktop();
    IID *array;

    if (!count || !iids) return E_POINTER;

    if (!(array = CoTaskMemAlloc( (1 + desktop) * sizeof(*array) ))) return E_OUTOFMEMORY;

    array[0] = IID_IActivationFactory;
    if (desktop) array[1] = IID_ICoreApplication;
    *count = 1 + desktop;
    *iids = array;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_POINTER;

    return WindowsCreateString( RuntimeClass_Windows_ApplicationModel_Core_CoreApplication,
                                ARRAY_SIZE(RuntimeClass_Windows_ApplicationModel_Core_CoreApplication) - 1,
                                name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;

    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    TRACE( "iface %p, instance %p.\n", iface, instance );

    if (instance) *instance = NULL;

    /* CoreApplication is a static-only runtime class; it has no default
     * activation. Do not fabricate an instance. */
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl coreapplication_factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( public, ICoreApplication, struct coreapplication, IActivationFactory_iface )

static HRESULT WINAPI public_get_Id( ICoreApplication *iface, HSTRING *value )
{
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI public_add_Suspending( ICoreApplication *iface, IEventHandler_SuspendingEventArgs *handler,
        EventRegistrationToken *token )
{
    if (token) token->value = 0;
    return E_NOTIMPL;
}

static HRESULT WINAPI public_add_Resuming( ICoreApplication *iface, IEventHandler_IInspectable *handler,
        EventRegistrationToken *token )
{
    if (token) token->value = 0;
    return E_NOTIMPL;
}

static HRESULT WINAPI public_remove_event( ICoreApplication *iface, EventRegistrationToken token )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI public_get_Properties( ICoreApplication *iface, IPropertySet **value )
{
    if (value) *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI public_GetCurrentView( ICoreApplication *iface, ICoreApplicationView **value )
{
    static const WCHAR name[] = L"Windows.UI.Core.CoreWindow";
    ICoreWindowStatic *statics;
    ICoreWindow *window = NULL;
    HSTRING_HEADER header;
    HSTRING string;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!is_current_full_trust_desktop()) return E_NOTIMPL;
    if (FAILED(hr = WindowsCreateStringReference( name, ARRAY_SIZE(name) - 1, &header, &string ))) return hr;
    if (FAILED(hr = RoGetActivationFactory( string, &IID_ICoreWindowStatic, (void **)&statics ))) return hr;
    hr = ICoreWindowStatic_GetForCurrentThread( statics, &window );
    ICoreWindowStatic_Release( statics );
    if (window)
    {
        ICoreWindow_Release( window );
        /* Wine does not implement the CoreApplicationView for an active CoreWindow. */
        return FAILED(hr) ? hr : E_NOTIMPL;
    }
    if (FAILED(hr)) return hr;
    TRACE_(coreview)( "full-trust desktop thread %lx has no CoreWindow or CoreApplicationView\n", GetCurrentThreadId() );
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static HRESULT WINAPI public_Run( ICoreApplication *iface, IFrameworkViewSource *source )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI public_RunWithActivationFactories( ICoreApplication *iface, IGetActivationFactory *factory )
{
    return E_NOTIMPL;
}

static const ICoreApplicationVtbl coreapplication_public_vtbl =
{
    public_QueryInterface,
    public_AddRef,
    public_Release,
    public_GetIids,
    public_GetRuntimeClassName,
    public_GetTrustLevel,
    public_get_Id,
    public_add_Suspending,
    public_remove_event,
    public_add_Resuming,
    public_remove_event,
    public_get_Properties,
    public_GetCurrentView,
    public_Run,
    public_RunWithActivationFactories,
};

static HRESULT WINAPI private_QueryInterface( ICoreApplicationPrivate *iface, REFIID iid, void **out )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI private_AddRef( ICoreApplicationPrivate *iface )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI private_Release( ICoreApplicationPrivate *iface )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_Release( &impl->IActivationFactory_iface );
}

static HRESULT WINAPI private_GetIids( ICoreApplicationPrivate *iface, ULONG *count, IID **iids )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_GetIids( &impl->IActivationFactory_iface, count, iids );
}

static HRESULT WINAPI private_GetRuntimeClassName( ICoreApplicationPrivate *iface, HSTRING *name )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_GetRuntimeClassName( &impl->IActivationFactory_iface, name );
}

static HRESULT WINAPI private_GetTrustLevel( ICoreApplicationPrivate *iface, TrustLevel *level )
{
    struct coreapplication *impl = impl_from_ICoreApplicationPrivate( iface );

    return factory_GetTrustLevel( &impl->IActivationFactory_iface, level );
}

static HRESULT WINAPI private_unmeasured_slot( ICoreApplicationPrivate *iface )
{
    FIXME( "iface %p: unmeasured private slot called, returning E_NOTIMPL.\n", iface );
    return E_NOTIMPL;
}

static HRESULT WINAPI private_register_handler( ICoreApplicationPrivate *iface,
        IEventHandler_UnhandledErrorDetectedEventArgs *handler, EventRegistrationToken *token_out )
{
    struct handler_entry *entry;
    EventRegistrationToken token;

    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token_out );

    if (!token_out) return E_POINTER;

    token_out->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!handler_is_agile( handler )) return E_NOTIMPL;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;

    /* External AddRef and agility QI happen before publication, with no lock
     * held, so a delegate that re-enters registration/removal here is safe. */
    entry->handler = handler;
    IEventHandler_UnhandledErrorDetectedEventArgs_AddRef( handler );
    entry->token = next_handler_token();
    entry->ref = 1; /* list ownership */

    token = entry->token;

    ensure_handler_lock();
    EnterCriticalSection( &handler_lock );
    list_add_tail( &handler_list, &entry->entry );
    LeaveCriticalSection( &handler_lock );

    /* The entry is published now; a concurrent removal may free it. Only the
     * local copies above may be used after the unlock. */
    *token_out = token;
    TRACE( "registered handler %p as token %#I64x.\n", handler, token.value );
    return S_OK;
}

static HRESULT WINAPI private_unregister_handler( ICoreApplicationPrivate *iface,
        EventRegistrationToken token )
{
    struct handler_entry *entry, *found = NULL;

    TRACE( "iface %p, token %#I64x.\n", iface, token.value );

    /* The actual FrameworkUdk unregister wrapper treats E_ILLEGAL_METHOD_CALL as
     * "empty token" and every other failure as fatal. Unknown, stale, double and
     * zero tokens therefore use that honest failure instead of a fake success. */
    if (!token.value) return E_ILLEGAL_METHOD_CALL;

    ensure_handler_lock();
    EnterCriticalSection( &handler_lock );
    LIST_FOR_EACH_ENTRY( entry, &handler_list, struct handler_entry, entry )
    {
        if (entry->token.value == token.value)
        {
            found = entry;
            list_remove( &entry->entry );
            break;
        }
    }
    LeaveCriticalSection( &handler_lock );

    if (!found)
    {
        WARN( "token %#I64x is not registered.\n", token.value );
        return E_ILLEGAL_METHOD_CALL;
    }

    TRACE( "unregistered handler %p token %#I64x.\n", found->handler, found->token.value );
    /* Drop the list ownership outside the lock. A dispatch snapshot may still
     * pin the entry; the external handler Release only happens at the last pin. */
    handler_entry_release( found );
    return S_OK;
}

#ifdef __x86_64__
/* The caller-proven x64 slots are vtable byte offsets 0x58 and 0x60. */
C_ASSERT(offsetof( ICoreApplicationPrivateVtbl, RegisterFinalUnhandledErrorDetected ) == 0x58);
C_ASSERT(offsetof( ICoreApplicationPrivateVtbl, UnregisterFinalUnhandledErrorDetected ) == 0x60);
#endif

static const ICoreApplicationPrivateVtbl coreapplication_private_vtbl =
{
    private_QueryInterface,
    private_AddRef,
    private_Release,
    private_GetIids,
    private_GetRuntimeClassName,
    private_GetTrustLevel,
    private_unmeasured_slot, /* slot 6 */
    private_unmeasured_slot, /* slot 7 */
    private_unmeasured_slot, /* slot 8 */
    private_unmeasured_slot, /* slot 9 */
    private_unmeasured_slot, /* slot 10 */
    private_register_handler, /* slot 11: caller-proven register */
    private_unregister_handler, /* slot 12: caller-proven unregister */
};
