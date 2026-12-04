/* WinRT Windows.Devices.Enumeration implementation
 *
 * Copyright 2021 Gijs Vermeulen
 * Copyright 2022 Julian Klemann for CodeWeavers
 * Copyright 2025 Vibhav Pant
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

#define COBJMACROS
#include <assert.h>

#include "initguid.h"
#include "private.h"
#include "devquery.h"
#include "aqs.h"
#include "devpkey.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(enumeration);

DEFINE_ASYNC_COMPLETED_HANDLER( async_iinspectable_handler, IAsyncOperationCompletedHandler_IInspectable, IAsyncOperation_IInspectable )

struct devquery_params
{
    IUnknown IUnknown_iface;
    DEV_OBJECT_TYPE type;
    struct aqs_expr *expr;
    DEVPROPCOMPKEY *prop_keys;
    ULONG prop_keys_len;
    LONG ref;
};

static inline struct devquery_params *impl_from_IUnknown( IUnknown *iface )
{
    return CONTAINING_RECORD( iface, struct devquery_params, IUnknown_iface );
}

static HRESULT WINAPI devquery_params_QueryInterface( IUnknown *iface, REFIID iid, void **out )
{
    TRACE( "iface %p, iid %s, out %p\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    *out = NULL;
    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return S_OK;
}

static ULONG WINAPI devquery_params_AddRef( IUnknown *iface )
{
    struct devquery_params *impl = impl_from_IUnknown( iface );

    TRACE( "iface %p\n", iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI devquery_params_Release( IUnknown *iface )
{
    struct devquery_params *impl = impl_from_IUnknown( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p\n", iface );

    if (!ref)
    {
        free_aqs_expr( impl->expr );
        free( impl->prop_keys );
        free( impl );
    }
    return ref;
}

static const IUnknownVtbl devquery_params_vtbl =
{
    /* IUnknown */
    devquery_params_QueryInterface,
    devquery_params_AddRef,
    devquery_params_Release,
};

static HRESULT devquery_params_create( DEV_OBJECT_TYPE type, struct aqs_expr *expr, DEVPROPCOMPKEY *prop_keys, ULONG prop_keys_len, IUnknown **out )
{
    struct devquery_params *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof( *impl ) ))) return E_OUTOFMEMORY;

    impl->IUnknown_iface.lpVtbl = &devquery_params_vtbl;
    impl->ref = 1;
    impl->type = type;
    impl->expr = expr;
    impl->prop_keys = prop_keys;
    impl->prop_keys_len = prop_keys_len;
    *out = &impl->IUnknown_iface;
    return S_OK;
}

struct device_watcher
{
    IDeviceWatcher IDeviceWatcher_iface;
    struct weak_reference_source weak_reference_source;

    struct list added_handlers;
    struct list updated_handlers;
    struct list removed_handlers;
    struct list enumerated_handlers;
    struct list stopped_handlers;
    IUnknown *query_params;
    BOOL aqs_all_whitespace;

    CRITICAL_SECTION cs;
    DeviceWatcherStatus status;
    HDEVQUERY query;
};

static inline struct device_watcher *impl_from_IDeviceWatcher( IDeviceWatcher *iface )
{
    return CONTAINING_RECORD( iface, struct device_watcher, IDeviceWatcher_iface );
}

static HRESULT WINAPI device_watcher_QueryInterface( IDeviceWatcher *iface, REFIID iid, void **out )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );

    TRACE( "iface %p, iid %s, out %p stub!\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDeviceWatcher ))
    {
        IInspectable_AddRef( (*out = &impl->IDeviceWatcher_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->weak_reference_source.IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef(*out);
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI device_watcher_AddRef( IDeviceWatcher *iface )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    ULONG ref = weak_reference_strong_add_ref( &impl->weak_reference_source );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI device_watcher_Release( IDeviceWatcher *iface )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    ULONG ref = weak_reference_strong_release( &impl->weak_reference_source );
    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        typed_event_handlers_clear( &impl->added_handlers );
        typed_event_handlers_clear( &impl->updated_handlers );
        typed_event_handlers_clear( &impl->removed_handlers );
        typed_event_handlers_clear( &impl->enumerated_handlers );
        typed_event_handlers_clear( &impl->stopped_handlers );
        IUnknown_Release( impl->query_params );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        if (impl->query) DevCloseObjectQuery( impl->query );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI device_watcher_GetIids( IDeviceWatcher *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI device_watcher_GetRuntimeClassName( IDeviceWatcher *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI device_watcher_GetTrustLevel( IDeviceWatcher *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI device_watcher_add_Added( IDeviceWatcher *iface, ITypedEventHandler_DeviceWatcher_DeviceInformation *handler,
                                                EventRegistrationToken *token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, handler %p, token %p\n", iface, handler, token );
    return typed_event_handlers_append( &impl->added_handlers, (ITypedEventHandler_IInspectable_IInspectable *)handler, token );
}

static HRESULT WINAPI device_watcher_remove_Added( IDeviceWatcher *iface, EventRegistrationToken token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, token %#I64x.\n", iface, token.value );
    return typed_event_handlers_remove( &impl->added_handlers, &token );
}

static HRESULT WINAPI device_watcher_add_Updated( IDeviceWatcher *iface, ITypedEventHandler_DeviceWatcher_DeviceInformationUpdate *handler,
                                                  EventRegistrationToken *token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    return typed_event_handlers_append( &impl->updated_handlers, (ITypedEventHandler_IInspectable_IInspectable *)handler, token );
}

static HRESULT WINAPI device_watcher_remove_Updated( IDeviceWatcher *iface, EventRegistrationToken token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    return typed_event_handlers_remove( &impl->updated_handlers, &token );
}

static HRESULT WINAPI device_watcher_add_Removed( IDeviceWatcher *iface, ITypedEventHandler_DeviceWatcher_DeviceInformationUpdate *handler,
                                                  EventRegistrationToken *token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    return typed_event_handlers_append( &impl->removed_handlers, (ITypedEventHandler_IInspectable_IInspectable *)handler, token );
}

static HRESULT WINAPI device_watcher_remove_Removed( IDeviceWatcher *iface, EventRegistrationToken token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    return typed_event_handlers_remove( &impl->removed_handlers, &token );
}

static HRESULT WINAPI device_watcher_add_EnumerationCompleted( IDeviceWatcher *iface, ITypedEventHandler_DeviceWatcher_IInspectable *handler,
                                                               EventRegistrationToken *token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, handler %p, token %p\n", iface, handler, token );
    return typed_event_handlers_append( &impl->enumerated_handlers, (ITypedEventHandler_IInspectable_IInspectable *)handler, token );
}

static HRESULT WINAPI device_watcher_remove_EnumerationCompleted( IDeviceWatcher *iface, EventRegistrationToken token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, token %#I64x.\n", iface, token.value );
    return typed_event_handlers_remove( &impl->enumerated_handlers, &token );
}

static HRESULT WINAPI device_watcher_add_Stopped( IDeviceWatcher *iface, ITypedEventHandler_DeviceWatcher_IInspectable *handler, EventRegistrationToken *token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, handler %p, token %p.\n", iface, handler, token );
    return typed_event_handlers_append( &impl->stopped_handlers, (ITypedEventHandler_IInspectable_IInspectable *)handler, token );
}

static HRESULT WINAPI device_watcher_remove_Stopped( IDeviceWatcher *iface, EventRegistrationToken token )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    TRACE( "iface %p, token %#I64x.\n", iface, token.value );
    return typed_event_handlers_remove( &impl->stopped_handlers, &token );
}

static HRESULT WINAPI device_watcher_get_Status( IDeviceWatcher *iface, DeviceWatcherStatus *status )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );

    TRACE( "iface %p, status %p\n", iface, status );

    EnterCriticalSection( &impl->cs );
    *status = impl->status;
    LeaveCriticalSection( &impl->cs );

    return S_OK;
}

static const char *debugstr_DEV_QUERY_RESULT_ACTION_DATA( const DEV_QUERY_RESULT_ACTION_DATA *data )
{
    const DEV_OBJECT *obj = &data->Data.DeviceObject;
    if (!data) return wine_dbg_sprintf( "(null)" );
    if (data->Action == DevQueryResultStateChange)
        return wine_dbg_sprintf( "{%d {%d}}", data->Action, data->Data.State );
    return wine_dbg_sprintf( "{%d {{%d %s %lu %p}}}", data->Action, obj->ObjectType, debugstr_w( obj->pszObjectId ), obj->cPropertyCount, obj->pProperties );
}

static void WINAPI device_object_query_callback( HDEVQUERY query, void *data,
                                                 const DEV_QUERY_RESULT_ACTION_DATA *action_data )
{
    struct device_watcher *watcher;
    IWeakReference *weak = data;
    IDeviceWatcher *iface;
    HRESULT hr;

    TRACE( "query %p, data %p, action_data %s.\n", query, data, debugstr_DEV_QUERY_RESULT_ACTION_DATA( action_data ) );

    if (FAILED(hr = IWeakReference_Resolve( weak, &IID_IDeviceWatcher, (IInspectable **)&iface )) || !iface)
    {
        if (action_data->Action == DevQueryResultStateChange &&
            (action_data->Data.State == DevQueryStateClosed || action_data->Data.State == DevQueryStateAborted))
            IWeakReference_Release( weak ); /* No more callbacks are expected, so we can release the weak ref. */
        return;
    }
    watcher = impl_from_IDeviceWatcher( iface );

    switch (action_data->Action)
    {
    case DevQueryResultStateChange:
        switch (action_data->Data.State)
        {
        case DevQueryStateClosed:
            EnterCriticalSection( &watcher->cs );
            watcher->status = DeviceWatcherStatus_Stopped;
            LeaveCriticalSection( &watcher->cs );
            typed_event_handlers_notify( &watcher->stopped_handlers, (IInspectable *)iface, NULL );
            IWeakReference_Release( weak );
            break;
        case DevQueryStateAborted:
            EnterCriticalSection( &watcher->cs );
            watcher->status = DeviceWatcherStatus_Aborted;
            DevCloseObjectQuery( watcher->query );
            watcher->query = NULL;
            LeaveCriticalSection( &watcher->cs );
            IWeakReference_Release( weak );
            break;
        case DevQueryStateEnumCompleted:
            EnterCriticalSection( &watcher->cs );
            watcher->status = DeviceWatcherStatus_EnumerationCompleted;
            LeaveCriticalSection( &watcher->cs );

            typed_event_handlers_notify( &watcher->enumerated_handlers, (IInspectable *)iface, NULL );
            break;
        default:
            FIXME( "Unhandled DEV_QUERY_STATE value: %d\n", action_data->Data.State );
            break;
        }
        break;
    case DevQueryResultAdd:
    {
        IDeviceInformation *info;
        if (FAILED(hr = device_information_create( &action_data->Data.DeviceObject, &info )))
            break;
        typed_event_handlers_notify( &watcher->added_handlers, (IInspectable *)iface, (IInspectable *)info );
        IDeviceInformation_Release( info );
        break;
    }
    case DevQueryResultUpdate:
    case DevQueryResultRemove:
    {
        IDeviceInformationUpdate *update;
        if (FAILED(hr = device_information_update_create( &action_data->Data.DeviceObject, &update ))) break;
        typed_event_handlers_notify( action_data->Action == DevQueryResultUpdate ? &watcher->updated_handlers : &watcher->removed_handlers,
                                     (IInspectable *)iface, (IInspectable *)update );
        IDeviceInformationUpdate_Release( update );
        break;
    }
    default:
        FIXME( "Unhandled DEV_QUERY_RESULT_ACTION value: %d\n", action_data->Action );
        break;
    }

    IDeviceWatcher_Release( iface );
}

static HRESULT WINAPI device_watcher_Start( IDeviceWatcher *iface )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    HRESULT hr = S_OK;

    TRACE( "iface %p\n", iface );

    if (impl->aqs_all_whitespace) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    switch (impl->status)
    {
    case DeviceWatcherStatus_EnumerationCompleted: hr = E_ILLEGAL_METHOD_CALL; break;
    case DeviceWatcherStatus_Started: hr = E_ILLEGAL_METHOD_CALL; break;
    case DeviceWatcherStatus_Stopping: hr = E_ILLEGAL_METHOD_CALL; break;
    default: assert( FALSE ); break;
    case DeviceWatcherStatus_Aborted:
    case DeviceWatcherStatus_Created:
    case DeviceWatcherStatus_Stopped:
    {
        const struct devquery_params *query_params = impl_from_IUnknown( impl->query_params );
        const DEVPROP_FILTER_EXPRESSION *filters = NULL;
        ULONG filters_len = 0;
        IWeakReference *weak;
        HRESULT hr;

        if (query_params->expr)
        {
            filters = query_params->expr->filters;
            filters_len = query_params->expr->len;
        }

        IWeakReferenceSource_GetWeakReference( &impl->weak_reference_source.IWeakReferenceSource_iface, &weak );
        hr = DevCreateObjectQuery( query_params->type, DevQueryFlagAsyncClose, query_params->prop_keys_len, query_params->prop_keys, filters_len, filters,
                                   device_object_query_callback, weak, &impl->query );
        if (FAILED(hr))
        {
            ERR( "Failed to create device query: %#lx\n", hr );
            IWeakReference_Release( weak );
            break;
        }
        impl->status = DeviceWatcherStatus_Started;
        break;
    }
    }
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static HRESULT WINAPI device_watcher_Stop( IDeviceWatcher *iface )
{
    struct device_watcher *impl = impl_from_IDeviceWatcher( iface );
    HRESULT hr = S_OK;

    TRACE( "iface %p\n", iface );

    EnterCriticalSection( &impl->cs );
    switch (impl->status)
    {
    case DeviceWatcherStatus_Aborted: break;
    case DeviceWatcherStatus_Created: hr = E_ILLEGAL_METHOD_CALL; break;
    case DeviceWatcherStatus_Stopped: hr = E_ILLEGAL_METHOD_CALL; break;
    case DeviceWatcherStatus_Stopping: hr = E_ILLEGAL_METHOD_CALL; break;
    default: assert( FALSE ); break;
    case DeviceWatcherStatus_EnumerationCompleted:
    case DeviceWatcherStatus_Started:
        impl->status = DeviceWatcherStatus_Stopping;
        DevCloseObjectQuery( impl->query );
        impl->query = NULL;
        break;
    }
    LeaveCriticalSection( &impl->cs );

    return hr;
}

static const struct IDeviceWatcherVtbl device_watcher_vtbl =
{
    device_watcher_QueryInterface,
    device_watcher_AddRef,
    device_watcher_Release,
    /* IInspectable methods */
    device_watcher_GetIids,
    device_watcher_GetRuntimeClassName,
    device_watcher_GetTrustLevel,
    /* IDeviceWatcher methods */
    device_watcher_add_Added,
    device_watcher_remove_Added,
    device_watcher_add_Updated,
    device_watcher_remove_Updated,
    device_watcher_add_Removed,
    device_watcher_remove_Removed,
    device_watcher_add_EnumerationCompleted,
    device_watcher_remove_EnumerationCompleted,
    device_watcher_add_Stopped,
    device_watcher_remove_Stopped,
    device_watcher_get_Status,
    device_watcher_Start,
    device_watcher_Stop,
};

static BOOL devpropcompkey_buf_find_devpropkey( const DEVPROPCOMPKEY *keys, ULONG keys_len, DEVPROPKEY key )
{
    ULONG i;

    for (i = 0; i < keys_len; i++)
        if (IsEqualDevPropKey(keys[i].Key, key)) return TRUE;
    return FALSE;
}

static HRESULT devpropcompkeys_init( DEVPROPCOMPKEY **keys, ULONG *keys_len, const DEVPROPCOMPKEY *values, ULONG len )
{
    if (!(*keys = calloc( len, sizeof( **keys ) ))) return E_OUTOFMEMORY;
    memcpy( *keys, values, len * sizeof( **keys ) );
    *keys_len = len;
    return S_OK;
}

static HRESULT devpropcompkeys_append_names( DEVPROPCOMPKEY **ret_keys, ULONG *ret_keys_len, IIterable_HSTRING *names_iterable )
{
    ULONG keys_len = *ret_keys_len, capacity = keys_len;
    DEVPROPCOMPKEY *keys = *ret_keys;
    IIterator_HSTRING *names;
    boolean valid;
    HRESULT hr;

    if (FAILED(hr = IIterable_HSTRING_First( names_iterable, &names ))) return hr;
    for (hr = IIterator_HSTRING_get_HasCurrent( names, &valid ); SUCCEEDED( hr ) && valid; hr = IIterator_HSTRING_MoveNext( names, &valid ))
    {
        DEVPROPCOMPKEY key = {0};
        const WCHAR *buf;
        HSTRING name;

        if (FAILED(hr = IIterator_HSTRING_get_Current( names, &name ))) break;
        buf = WindowsGetStringRawBuffer( name, NULL );
        if (buf[0] == '{')
            hr = PSPropertyKeyFromString( buf, (PROPERTYKEY *)&key.Key );
        else
            hr = PSGetPropertyKeyFromName( buf, (PROPERTYKEY *)&key.Key );
        WindowsDeleteString( name );
        if (FAILED(hr)) break;
        /* DevGetObjects(Ex) will not de-duplicate properties, so we need to do it ourselves. */
        if (devpropcompkey_buf_find_devpropkey( keys, keys_len, key.Key )) continue;
        if (keys_len == capacity)
        {
            DEVPROPCOMPKEY *grown;

            if (capacity > min( ULONG_MAX, SIZE_MAX / sizeof(*keys) ) / 2)
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            capacity = capacity ? capacity * 2 : 8;
            if (!(grown = realloc( keys, capacity * sizeof(*keys) )))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            keys = grown;
        }
        keys[keys_len++] = key;
    }

    IIterator_HSTRING_Release( names );
    *ret_keys_len = keys_len;
    *ret_keys = keys;
    return hr;
}

static DEV_OBJECT_TYPE device_kind_to_object_type( DeviceInformationKind kind )
{
    static const DEV_OBJECT_TYPE kind_type[] = {
        DevObjectTypeUnknown,
        DevObjectTypeDeviceInterfaceDisplay,
        DevObjectTypeDeviceContainerDisplay,
        DevObjectTypeDevice,
        DevObjectTypeDeviceInterfaceClass,
        DevObjectTypeAEP,
        DevObjectTypeAEPContainer,
        DevObjectTypeAEPService,
        DevObjectTypeDevicePanel,
    };

    return (unsigned int)kind < ARRAY_SIZE(kind_type) ? kind_type[kind] : DevObjectTypeUnknown;
}

static HRESULT device_watcher_create( HSTRING filter, IIterable_HSTRING *additional_props, DeviceInformationKind kind, IDeviceWatcher **out )
{
    const DEVPROPCOMPKEY device_iface_default_props[] = {
        { DEVPKEY_DeviceInterface_Enabled, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_Device_InstanceId, DEVPROP_STORE_SYSTEM, NULL },
    };
    DEV_OBJECT_TYPE type = device_kind_to_object_type( kind );
    DEVPROPCOMPKEY *prop_keys = NULL;
    struct aqs_expr *expr = NULL;
    struct device_watcher *impl;
    ULONG prop_keys_len = 0;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IDeviceWatcher_iface.lpVtbl = &device_watcher_vtbl;
    if (FAILED(hr = weak_reference_source_init( &impl->weak_reference_source, (IUnknown *)&impl->IDeviceWatcher_iface )))
    {
        free( impl );
        return hr;
    }
    /* If the filter string is all whitespaces, we return E_INVALIDARG in IDeviceWatcher_Start, not here. */
    if (FAILED(hr = aqs_parse_query( WindowsGetStringRawBuffer( filter, NULL ), &expr, &impl->aqs_all_whitespace )) && !impl->aqs_all_whitespace) goto failed;

    if (kind == DeviceInformationKind_DeviceInterface &&
        FAILED(hr = devpropcompkeys_init( &prop_keys, &prop_keys_len, device_iface_default_props,
                                        ARRAY_SIZE(device_iface_default_props) ))) goto failed;

    if (additional_props && FAILED(hr = devpropcompkeys_append_names( &prop_keys, &prop_keys_len, additional_props ))) goto failed;
    if (FAILED(hr = devquery_params_create( type, expr, prop_keys, prop_keys_len, &impl->query_params ))) goto failed;

    list_init( &impl->added_handlers );
    list_init( &impl->updated_handlers );
    list_init( &impl->removed_handlers );
    list_init( &impl->enumerated_handlers );
    list_init( &impl->stopped_handlers );

    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": device_watcher.cs");
    impl->status = DeviceWatcherStatus_Created;

    *out = &impl->IDeviceWatcher_iface;
    TRACE( "created DeviceWatcher %p\n", *out );
    return S_OK;

failed:
    free( prop_keys );
    free_aqs_expr( expr );
    weak_reference_strong_release( &impl->weak_reference_source );
    free( impl );
    return hr;
}

struct device_information_statics
{
    IActivationFactory IActivationFactory_iface;
    IDeviceInformationStatics IDeviceInformationStatics_iface;
    IDeviceInformationStatics2 IDeviceInformationStatics2_iface;
    LONG ref;
};

static inline struct device_information_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct device_information_statics, IActivationFactory_iface );
}

static HRESULT WINAPI activation_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct device_information_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p stub!\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        IInspectable_AddRef( (*out = &impl->IActivationFactory_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDeviceInformationStatics ))
    {
        IInspectable_AddRef( (*out = &impl->IDeviceInformationStatics_iface) );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IDeviceInformationStatics2 ))
    {
        IInspectable_AddRef( (*out = &impl->IDeviceInformationStatics2_iface) );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef( IActivationFactory *iface )
{
    struct device_information_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI activation_factory_Release( IActivationFactory *iface )
{
    struct device_information_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI activation_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    FIXME( "iface %p, instance %p stub!\n", iface, instance );
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    activation_factory_QueryInterface,
    activation_factory_AddRef,
    activation_factory_Release,
    /* IInspectable methods */
    activation_factory_GetIids,
    activation_factory_GetRuntimeClassName,
    activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( device_statics, IDeviceInformationStatics, struct device_information_statics, IActivationFactory_iface );

static HRESULT WINAPI device_statics_CreateFromIdAsync( IDeviceInformationStatics *iface, HSTRING id,
                                                        IAsyncOperation_DeviceInformation **op )
{
    FIXME( "iface %p, id %s, op %p stub!\n", iface, debugstr_hstring(id), op );
    return E_NOTIMPL;
}

static HRESULT WINAPI device_statics_CreateFromIdAsyncAdditionalProperties( IDeviceInformationStatics *iface, HSTRING id,
                                                                            IIterable_HSTRING *additional_properties,
                                                                            IAsyncOperation_DeviceInformation **op )
{
    FIXME( "iface %p, id %s, additional_properties %p, op %p stub!\n", iface, debugstr_hstring(id), additional_properties, op );
    return E_NOTIMPL;
}

static HRESULT find_all_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    static const struct vector_iids iids =
    {
        .vector = &IID_IVector_IInspectable,
        .view = &IID_IVectorView_DeviceInformation,
        .iterable = &IID_IIterable_DeviceInformation,
        .iterator = &IID_IIterator_DeviceInformation,
    };
    const DEVPROP_FILTER_EXPRESSION *filters = NULL;
    IVectorView_DeviceInformation *view;
    struct devquery_params *params;
    IVector_IInspectable *vector;
    ULONG filters_len = 0, len, i;
    const DEV_OBJECT *objects;
    HRESULT hr;

    TRACE( "invoker %p, param %p, result %p, called_async %d\n", invoker, param, result, called_async );

    if (!called_async) return STATUS_PENDING;

    params = impl_from_IUnknown( param );
    if (params->expr)
    {
        filters = params->expr->filters;
        filters_len = params->expr->len;
    }
    if (FAILED(hr = vector_create( &iids, (void *)&vector ))) return hr;
    hr = DevGetObjects( params->type, DevQueryFlagNone, params->prop_keys_len, params->prop_keys, filters_len, filters, &len, &objects );
    if (FAILED(hr))
    {
        IVector_IInspectable_Release( vector );
        return hr;
    }
    for (i = 0; i < len && SUCCEEDED(hr); i++)
    {
        IDeviceInformation *info;
        if (SUCCEEDED(hr = device_information_create( &objects[i], &info )))
        {
            hr = IVector_IInspectable_Append( vector, (IInspectable *)info );
            IDeviceInformation_Release( info );
        }
    }
    DevFreeObjects( len, objects );
    if (SUCCEEDED(hr)) hr = IVector_IInspectable_GetView( vector, (void *)&view );
    IVector_IInspectable_Release( vector );
    if (FAILED(hr)) return hr;

    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)view;
    return hr;
}

static HRESULT WINAPI device_statics_FindAllAsync( IDeviceInformationStatics *iface,
                                                   IAsyncOperation_DeviceInformationCollection **op )
{
    TRACE( "iface %p, op %p\n", iface, op );
    return IDeviceInformationStatics_FindAllAsyncAqsFilterAndAdditionalProperties( iface, NULL, NULL, op );
}

static HRESULT WINAPI device_statics_FindAllAsyncDeviceClass( IDeviceInformationStatics *iface, DeviceClass class,
                                                              IAsyncOperation_DeviceInformationCollection **op )
{
    FIXME( "iface %p, class %d, op %p stub!\n", iface, class, op );
    return E_NOTIMPL;
}

static HRESULT WINAPI device_statics_FindAllAsyncAqsFilter( IDeviceInformationStatics *iface, HSTRING filter,
                                                            IAsyncOperation_DeviceInformationCollection **op )
{
    TRACE( "iface %p, aqs %p, op %p\n", iface, debugstr_hstring(filter), op );
    return IDeviceInformationStatics_FindAllAsyncAqsFilterAndAdditionalProperties( iface, filter, NULL, op );
}

static HRESULT device_find_all( IUnknown *invoker, HSTRING filter, IIterable_HSTRING *additional_properties,
                                 DEV_OBJECT_TYPE type, IAsyncOperation_DeviceInformationCollection **op )
{
    const DEVPROPCOMPKEY device_iface_default_props[] = {
        { DEVPKEY_DeviceInterface_Enabled, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_Device_InstanceId, DEVPROP_STORE_SYSTEM, NULL },
    };
    DEVPROPCOMPKEY *prop_keys = NULL;
    struct aqs_expr *expr = NULL;
    ULONG prop_keys_len = 0;
    IUnknown *params;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;

    if (type == DevObjectTypeDeviceInterfaceDisplay &&
        FAILED(hr = devpropcompkeys_init( &prop_keys, &prop_keys_len, device_iface_default_props,
                                        ARRAY_SIZE(device_iface_default_props) ))) goto failed;
    if (additional_properties && FAILED(hr = devpropcompkeys_append_names( &prop_keys, &prop_keys_len, additional_properties ))) goto failed;
    if (FAILED(hr = aqs_parse_query(WindowsGetStringRawBuffer( filter, NULL ), &expr, NULL ))) goto failed;
    if (FAILED(hr = devquery_params_create( type, expr, prop_keys, prop_keys_len, &params ))) goto failed;

    hr = async_operation_inspectable_create( &IID_IAsyncOperation_DeviceInformationCollection, invoker, params, find_all_async,
                                             (IAsyncOperation_IInspectable **)op );
    IUnknown_Release( params );
    return hr;

failed:
    free( prop_keys );
    free_aqs_expr( expr );
    return hr;
}

static HRESULT WINAPI device_statics_FindAllAsyncAqsFilterAndAdditionalProperties( IDeviceInformationStatics *iface, HSTRING filter,
                                                                                   IIterable_HSTRING *additional_properties,
                                                                                   IAsyncOperation_DeviceInformationCollection **op )
{
    TRACE( "iface %p, aqs %s, additional_properties %p, op %p\n", iface, debugstr_hstring(filter), additional_properties, op );
    return device_find_all( (IUnknown *)iface, filter, additional_properties, DevObjectTypeDeviceInterfaceDisplay, op );
}

static HRESULT WINAPI device_statics_CreateWatcher( IDeviceInformationStatics *iface, IDeviceWatcher **watcher )
{
    TRACE( "iface %p, watcher %p\n", iface, watcher );
    return IDeviceInformationStatics_CreateWatcherAqsFilterAndAdditionalProperties( iface, NULL, NULL, watcher );
}

static HRESULT device_class_filter(DeviceClass class, HSTRING *filter)
{
    static const WCHAR render[] = L"System.Devices.InterfaceClassGuid := {e6327cad-dcec-4949-ae8a-991e976a79d2}";
    static const WCHAR capture[] = L"System.Devices.InterfaceClassGuid := {2eef81be-33fa-4800-9670-1cd474972c3f}";
    if (!filter) return E_POINTER;
    *filter = NULL;
    switch (class)
    {
        case DeviceClass_All: return S_OK;
        case DeviceClass_AudioRender: return WindowsCreateString(render, ARRAY_SIZE(render) - 1, filter);
        case DeviceClass_AudioCapture: return WindowsCreateString(capture, ARRAY_SIZE(capture) - 1, filter);
        case DeviceClass_PortableStorageDevice:
        case DeviceClass_VideoCapture:
        case DeviceClass_ImageScanner:
        case DeviceClass_Location: return E_NOTIMPL;
        default: return E_INVALIDARG;
    }
}

static HRESULT WINAPI device_statics_CreateWatcherDeviceClass( IDeviceInformationStatics *iface, DeviceClass class, IDeviceWatcher **watcher )
{
    HSTRING filter;
    HRESULT hr;
    TRACE( "iface %p, class %d, watcher %p.\n", iface, class, watcher );
    if (!watcher) return E_POINTER;
    *watcher = NULL;
    if (FAILED(hr = device_class_filter(class, &filter))) return hr;
    hr = IDeviceInformationStatics_CreateWatcherAqsFilterAndAdditionalProperties(iface, filter, NULL, watcher);
    WindowsDeleteString(filter);
    return hr;
}

static HRESULT WINAPI device_statics_CreateWatcherAqsFilter( IDeviceInformationStatics *iface, HSTRING filter, IDeviceWatcher **watcher )
{
    TRACE( "iface %p, filter %s, watcher %p\n", iface, debugstr_hstring(filter), watcher );
    return IDeviceInformationStatics_CreateWatcherAqsFilterAndAdditionalProperties( iface, filter, NULL, watcher );
}

static HRESULT WINAPI device_statics_CreateWatcherAqsFilterAndAdditionalProperties( IDeviceInformationStatics *iface, HSTRING filter,
                                                                                    IIterable_HSTRING *additional_properties, IDeviceWatcher **watcher )
{
    TRACE( "iface %p, aqs %s, additional_properties %p, watcher %p\n", iface, debugstr_hstring(filter), additional_properties, watcher );
    return device_watcher_create( filter, additional_properties, DeviceInformationKind_DeviceInterface, watcher );
}

static const struct IDeviceInformationStaticsVtbl device_statics_vtbl =
{
    device_statics_QueryInterface,
    device_statics_AddRef,
    device_statics_Release,
    /* IInspectable methods */
    device_statics_GetIids,
    device_statics_GetRuntimeClassName,
    device_statics_GetTrustLevel,
    /* IDeviceInformationStatics methods */
    device_statics_CreateFromIdAsync,
    device_statics_CreateFromIdAsyncAdditionalProperties,
    device_statics_FindAllAsync,
    device_statics_FindAllAsyncDeviceClass,
    device_statics_FindAllAsyncAqsFilter,
    device_statics_FindAllAsyncAqsFilterAndAdditionalProperties,
    device_statics_CreateWatcher,
    device_statics_CreateWatcherDeviceClass,
    device_statics_CreateWatcherAqsFilter,
    device_statics_CreateWatcherAqsFilterAndAdditionalProperties,
};

DEFINE_IINSPECTABLE( device_statics2, IDeviceInformationStatics2, struct device_information_statics, IActivationFactory_iface );

static HRESULT WINAPI device_statics2_GetAqsFilterFromDeviceClass( IDeviceInformationStatics2 *iface, DeviceClass device_class,
                                                                   HSTRING *filter )
{
    TRACE( "iface %p, device_class %u, filter %p.\n", iface, device_class, filter );
    return device_class_filter(device_class, filter);
}

static HRESULT WINAPI device_statics2_CreateFromIdAsync( IDeviceInformationStatics2 *iface, HSTRING device_id,
                                                         IIterable_HSTRING *additional_properties, DeviceInformationKind kind,
                                                         IAsyncOperation_DeviceInformation **async_operation )
{
    const DEVPROPCOMPKEY device_iface_default_props[] = {
        { DEVPKEY_DeviceInterface_Enabled, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_Device_InstanceId, DEVPROP_STORE_SYSTEM, NULL },
    };
    DEVPROPCOMPKEY *prop_keys = NULL;
    struct aqs_expr *expr = NULL;
    ULONG prop_keys_len = 0;
    IUnknown *params;
    HSTRING filter;
    HRESULT hr;
    DWORD asyncRes;

    IAsyncOperation_IInspectable *op = NULL;
    IVectorView_DeviceInformation *vec = NULL;
    IDeviceInformation *dev = NULL;

    WindowsCreateString( L"", wcslen( L""), &filter );

    TRACE( "iface %p, device_id %s, additional_properties %p, kind %d, async_operation %p\n", iface, debugstr_hstring(device_id), additional_properties, kind, async_operation );

    if (FAILED(hr = devpropcompkeys_init( &prop_keys, &prop_keys_len, device_iface_default_props, ARRAY_SIZE( device_iface_default_props ) ))) goto failed;
    if (additional_properties && FAILED(hr = devpropcompkeys_append_names( &prop_keys, &prop_keys_len, additional_properties ))) goto failed;
    if (FAILED(hr = aqs_parse_query(WindowsGetStringRawBuffer( filter, NULL ), &expr, NULL ))) goto failed;
    if (FAILED(hr = devquery_params_create( 8, expr, prop_keys, prop_keys_len, &params ))) goto failed;

    hr = async_operation_inspectable_create( &IID_IAsyncOperation_DeviceInformationCollection, (IUnknown *)iface, params, find_all_async, &op );
    IUnknown_Release( params );

    asyncRes = await_IAsyncOperation_IInspectable( op, INFINITE );
    if ( asyncRes )
        return E_UNEXPECTED;

    hr = IAsyncOperation_IInspectable_GetResults( op, (IInspectable **)&vec );
    if (FAILED(hr)) return hr;

    hr = IVectorView_DeviceInformation_GetAt( vec, 0, &dev );
    if (FAILED(hr)) return hr;

    hr = async_operation_inspectable_create( &IID_IAsyncOperation_DeviceInformation, (IUnknown *)iface, (IUnknown *)dev, async, (IAsyncOperation_IInspectable **)async_operation );

    return hr;

failed:
    free( prop_keys );
    free_aqs_expr( expr );
    return hr;
}

static HRESULT WINAPI device_statics2_FindAllAsync( IDeviceInformationStatics2 *iface, HSTRING filter,
                                                    IIterable_HSTRING *additional_properties, DeviceInformationKind kind,
                                                    IAsyncOperation_DeviceInformationCollection **async_operation )
{
    DEV_OBJECT_TYPE type = device_kind_to_object_type( kind );

    TRACE( "iface %p, filter %s, additional_properties %p, kind %u, async_operation %p.\n",
           iface, debugstr_hstring(filter), additional_properties, kind, async_operation );
    if (!async_operation) return E_POINTER;
    *async_operation = NULL;
    if (type == DevObjectTypeUnknown) return E_INVALIDARG;

    return device_find_all( (IUnknown *)iface, filter, additional_properties, type, async_operation );
}

static const char *debugstr_DeviceInformationKind( DeviceInformationKind kind )
{
    static const char *str[] = {
        "Unknown",
        "DeviceInterface",
        "DeviceContainer",
        "Device",
        "DeviceInterfaceClass",
        "AssociationEndpoint",
        "AssociationEndpointContainer",
        "AssociationEndpointService",
        "DevicePanel",
    };
    if (kind < ARRAY_SIZE( str )) return wine_dbg_sprintf( "DeviceInformationKind_%s", str[kind] );
    return wine_dbg_sprintf( "(unknown %u)\n", kind );
}

static HRESULT WINAPI device_statics2_CreateWatcher( IDeviceInformationStatics2 *iface, HSTRING filter,
                                                     IIterable_HSTRING *additional_properties, DeviceInformationKind kind,
                                                     IDeviceWatcher **watcher )
{
    TRACE( "iface %p, filter %s, additional_properties %p, kind %s, watcher %p\n",
            iface, debugstr_hstring( filter ), additional_properties, debugstr_DeviceInformationKind( kind ), watcher );
    return device_watcher_create( filter, additional_properties, kind, watcher );
}

static const struct IDeviceInformationStatics2Vtbl device_statics2_vtbl =
{
    device_statics2_QueryInterface,
    device_statics2_AddRef,
    device_statics2_Release,
    /* IInspectable methods */
    device_statics2_GetIids,
    device_statics2_GetRuntimeClassName,
    device_statics2_GetTrustLevel,
    /* IDeviceInformationStatics2 methods */
    device_statics2_GetAqsFilterFromDeviceClass,
    device_statics2_CreateFromIdAsync,
    device_statics2_FindAllAsync,
    device_statics2_CreateWatcher
};

static struct device_information_statics device_information_statics =
{
    {&activation_factory_vtbl},
    {&device_statics_vtbl},
    {&device_statics2_vtbl},
    1
};

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* PnP object activation; methods report unsupported operations until implemented. */
static const GUID pnp_statics_iid = {0xb3c32a3d,0xd168,0x4660,{0xbb,0xf3,0xa7,0x33,0xb1,0x4b,0x6e,0x01}};
struct pnp_statics;
struct pnp_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *create)(struct pnp_statics *, INT32, HSTRING, IInspectable *, IInspectable **); HRESULT (WINAPI *find)(struct pnp_statics *, INT32, IInspectable *, IInspectable **); HRESULT (WINAPI *find_filter)(struct pnp_statics *, INT32, IInspectable *, HSTRING, IInspectable **); HRESULT (WINAPI *watch)(struct pnp_statics *, INT32, IInspectable *, IInspectable **); HRESULT (WINAPI *watch_filter)(struct pnp_statics *, INT32, IInspectable *, HSTRING, IInspectable **); };
struct pnp_statics { const struct pnp_vtbl *lpVtbl; };
struct pnp_factory { IActivationFactory activation; struct pnp_statics statics; };
static struct pnp_factory pnp;
static HRESULT WINAPI pnp_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &pnp.activation; else if (IsEqualGUID(iid, &pnp_statics_iid)) *out = &pnp.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI pnp_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI pnp_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pnp_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Devices.Enumeration.Pnp.PnpObject"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI pnp_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI pnp_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl pnp_activation_vtbl = {pnp_query, pnp_ref, pnp_ref, pnp_iids, pnp_name, pnp_trust, pnp_activate};
static HRESULT WINAPI pnp_statics_query(IInspectable *iface, REFIID iid, void **out) { return pnp_query(&pnp.activation, iid, out); }
static ULONG WINAPI pnp_statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI pnp_statics_iids(IInspectable *iface, ULONG *count, IID **iids) { return pnp_iids(&pnp.activation, count, iids); }
static HRESULT WINAPI pnp_statics_name(IInspectable *iface, HSTRING *out) { return pnp_name(&pnp.activation, out); }
static HRESULT WINAPI pnp_statics_trust(IInspectable *iface, TrustLevel *out) { return pnp_trust(&pnp.activation, out); }
static HRESULT WINAPI pnp_create(struct pnp_statics *iface, INT32 type, HSTRING id, IInspectable *props, IInspectable **out) { FIXME("create type %d\n", type); if (out) *out = NULL; return E_NOTIMPL; }
static const GUID pnp_object_iid = {0x95c66258,0x733b,0x4a8f,{0x93,0xa3,0xdb,0x07,0x8a,0xc8,0x70,0xc1}};
static const GUID pnp_async_iid = {0xf383c2cc,0xf326,0x5bbe,{0x95,0xd1,0xcb,0xc2,0x47,0x14,0xef,0x86}};
static const GUID pnp_view_iid = {0xcce5a798,0xd269,0x5fce,{0x99,0xce,0xef,0x0a,0xe3,0xcd,0x05,0x69}};
static const GUID pnp_iterable_iid = {0x30b50092,0x36ee,0x53ff,{0x94,0x50,0x02,0x90,0x04,0x43,0x6c,0x60}};
static const GUID pnp_iterator_iid = {0x6bb6d2f1,0xb5fb,0x57f0,{0x82,0x51,0xf2,0x0c,0xde,0x5a,0x68,0x71}};
static const GUID pnp_vector_iid = {0x51ded63f,0xe60f,0x5205,{0xb7,0x78,0x68,0x0d,0x5e,0x39,0xb5,0xfc}};
struct pnp_object { IInspectable iface; LONG ref; IDeviceInformation *info; INT32 type; };
struct pnp_object_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *type)(IInspectable *, INT32 *); HRESULT (WINAPI *id)(IInspectable *, HSTRING *); HRESULT (WINAPI *properties)(IInspectable *, IMapView_HSTRING_IInspectable **); HRESULT (WINAPI *update)(IInspectable *, IInspectable *); };
static struct pnp_object *pnp_from_object(IInspectable *iface) { return CONTAINING_RECORD(iface, struct pnp_object, iface); }
static HRESULT WINAPI pnp_object_query(IInspectable *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &pnp_object_iid)) return E_NOINTERFACE; *out = iface; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI pnp_object_addref(IInspectable *iface) { return InterlockedIncrement(&pnp_from_object(iface)->ref); }
static ULONG WINAPI pnp_object_release(IInspectable *iface) { struct pnp_object *object = pnp_from_object(iface); ULONG ref = InterlockedDecrement(&object->ref); if (!ref) { IDeviceInformation_Release(object->info); free(object); } return ref; }
static HRESULT WINAPI pnp_object_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pnp_object_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Devices.Enumeration.Pnp.PnpObject"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI pnp_object_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI pnp_object_type(IInspectable *iface, INT32 *out) { if (!out) return E_POINTER; *out = pnp_from_object(iface)->type; return S_OK; }
static HRESULT WINAPI pnp_object_id(IInspectable *iface, HSTRING *out) { return IDeviceInformation_get_Id(pnp_from_object(iface)->info, out); }
static HRESULT WINAPI pnp_object_properties(IInspectable *iface, IMapView_HSTRING_IInspectable **out) { return IDeviceInformation_get_Properties(pnp_from_object(iface)->info, out); }
static HRESULT WINAPI pnp_object_update(IInspectable *iface, IInspectable *update) { return E_NOTIMPL; }
static const struct pnp_object_vtbl pnp_object_vtbl = {{pnp_object_query,pnp_object_addref,pnp_object_release,pnp_object_iids,pnp_object_name,pnp_object_trust},pnp_object_type,pnp_object_id,pnp_object_properties,pnp_object_update};
static HRESULT pnp_find_all_async(IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async)
{
    static const struct vector_iids iids = {&pnp_vector_iid, &pnp_view_iid, &pnp_iterable_iid, &pnp_iterator_iid};
    struct devquery_params *params = impl_from_IUnknown(param); const DEV_OBJECT *objects; ULONG count, i;
    IVector_IInspectable *vector; IVectorView_IInspectable *view; HRESULT hr;
    if (!called_async) return STATUS_PENDING;
    if (FAILED(hr = vector_create(&iids, (void **)&vector))) return hr;
    hr = DevGetObjects(params->type, DevQueryFlagNone, params->prop_keys_len, params->prop_keys, 0, NULL, &count, &objects);
    if (SUCCEEDED(hr))
    {
        for (i = 0; i < count && SUCCEEDED(hr); i++)
        {
            struct pnp_object *object;
            if (!(object = calloc(1, sizeof(*object)))) { hr = E_OUTOFMEMORY; break; }
            object->iface.lpVtbl = &pnp_object_vtbl.inspectable; object->ref = 1; object->type = 3;
            if (SUCCEEDED(hr = device_information_create(&objects[i], &object->info)))
            { hr = IVector_IInspectable_Append(vector, &object->iface); IInspectable_Release(&object->iface); }
            else free(object);
        }
        DevFreeObjects(count, objects);
    }
    if (SUCCEEDED(hr)) hr = IVector_IInspectable_GetView(vector, &view);
    IVector_IInspectable_Release(vector); if (FAILED(hr)) return hr;
    result->vt = VT_UNKNOWN; result->punkVal = (IUnknown *)view; return S_OK;
}
static HRESULT WINAPI pnp_find(struct pnp_statics *iface, INT32 type, IInspectable *props, IInspectable **out)
{
    DEVPROPCOMPKEY *keys = NULL; ULONG count = 0; IUnknown *params; IIterable_HSTRING *iterable = NULL; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (type != 3) return E_NOTIMPL;
    if (props && FAILED(hr = IInspectable_QueryInterface(props, &IID_IIterable_HSTRING, (void **)&iterable))) return hr;
    if (iterable) { hr = devpropcompkeys_append_names(&keys, &count, iterable); IIterable_HSTRING_Release(iterable); if (FAILED(hr)) { free(keys); return hr; } }
    if (FAILED(hr = devquery_params_create(DevObjectTypeDevice, NULL, keys, count, &params))) { free(keys); return hr; }
    hr = async_operation_inspectable_create(&pnp_async_iid, (IUnknown *)&pnp.activation, params, pnp_find_all_async, (IAsyncOperation_IInspectable **)out);
    IUnknown_Release(params); return hr;
}
static HRESULT WINAPI pnp_find_filter(struct pnp_statics *iface, INT32 type, IInspectable *props, HSTRING filter, IInspectable **out) { FIXME("find type %d filter %s\n", type, debugstr_hstring(filter)); if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pnp_watch(struct pnp_statics *iface, INT32 type, IInspectable *props, IInspectable **out) { FIXME("watch type %d\n", type); if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pnp_watch_filter(struct pnp_statics *iface, INT32 type, IInspectable *props, HSTRING filter, IInspectable **out) { FIXME("watch type %d filter %s\n", type, debugstr_hstring(filter)); if (out) *out = NULL; return E_NOTIMPL; }
static const struct pnp_vtbl pnp_statics_vtbl = {{pnp_statics_query, pnp_statics_ref, pnp_statics_ref, pnp_statics_iids, pnp_statics_name, pnp_statics_trust}, pnp_create, pnp_find, pnp_find_filter, pnp_watch, pnp_watch_filter};
static struct pnp_factory pnp = {{&pnp_activation_vtbl}, {&pnp_statics_vtbl}};

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    *factory = NULL;

    if (!wcscmp( buffer, L"Windows.Devices.Enumeration.Pnp.PnpObject" ))
        IActivationFactory_QueryInterface( &pnp.activation, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Enumeration_DeviceInformation ))
        IActivationFactory_QueryInterface( &device_information_statics.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, RuntimeClass_Windows_Devices_Enumeration_DeviceAccessInformation ))
        IActivationFactory_QueryInterface( device_access_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
