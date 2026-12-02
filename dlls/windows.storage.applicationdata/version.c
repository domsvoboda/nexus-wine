/* WinRT package application data versioning.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "private.h"
#include "appmodel.h"
#include "roapi.h"
#include "initguid.h"

#define WIDL_using_Windows_System_Threading
#include "windows.system.threading.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(data);

static const WCHAR version_name[] = L"Version";

static HRESULT read_version( HKEY key, UINT32 *version )
{
    DWORD size = sizeof(*version), value;
    LONG error;

    *version = 0;
    error = RegGetValueW( key, NULL, version_name, RRF_RT_REG_DWORD, NULL, &value, &size );
    if (error == ERROR_FILE_NOT_FOUND) return S_OK;
    if (error) return HRESULT_FROM_WIN32(error);
    if (size != sizeof(value)) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    *version = value;
    return S_OK;
}

HRESULT application_data_get_version( UINT32 *version )
{
    HKEY key;
    HRESULT hr;

    if (!version) return E_POINTER;
    *version = 0;
    hr = application_data_open_settings( KEY_QUERY_VALUE, FALSE, &key );
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) return S_OK;
    if (FAILED(hr)) return hr;

    hr = read_version( key, version );
    RegCloseKey( key );
    return hr;
}

enum request_state
{
    deferral_taken = 1,
    handler_returned = 2,
    deferral_completed = 4,
};

struct version_request
{
    ISetVersionRequest ISetVersionRequest_iface;
    ISetVersionDeferral ISetVersionDeferral_iface;
    IWorkItemHandler IWorkItemHandler_iface;
    LONG ref;
    LONG state;
    UINT32 current_version;
    UINT32 desired_version;
    HANDLE completed;
    IAgileReference *handler;
};

static ULONG request_addref( struct version_request *request )
{
    return InterlockedIncrement( &request->ref );
}

static ULONG request_release( struct version_request *request )
{
    ULONG ref = InterlockedDecrement( &request->ref );
    if (!ref)
    {
        if (request->handler) IAgileReference_Release( request->handler );
        if (request->completed) CloseHandle( request->completed );
        free( request );
    }
    return ref;
}

#define DEFINE_VERSION_INTERFACE(prefix, type, member, identity) \
static struct version_request *prefix##_from_iface( type *iface ) \
{ \
    return CONTAINING_RECORD( iface, struct version_request, member ); \
} \
static HRESULT WINAPI prefix##_QueryInterface( type *iface, REFIID iid, void **out ) \
{ \
    if (!out) return E_POINTER; \
    *out = NULL; \
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IAgileObject ) && \
        !IsEqualGUID( iid, &IID_##type ) && !IsEqualGUID( iid, &IID_##identity )) return E_NOINTERFACE; \
    request_addref( prefix##_from_iface( iface )); \
    *out = iface; \
    return S_OK; \
} \
static ULONG WINAPI prefix##_AddRef( type *iface ) \
{ \
    return request_addref( prefix##_from_iface( iface )); \
} \
static ULONG WINAPI prefix##_Release( type *iface ) \
{ \
    return request_release( prefix##_from_iface( iface )); \
}

#define DEFINE_VERSION_INSPECTABLE(prefix, type, member, name) \
    DEFINE_VERSION_INTERFACE(prefix, type, member, IInspectable) \
    static HRESULT WINAPI prefix##_GetIids( type *iface, ULONG *count, IID **iids ) \
    { \
        if (!count || !iids) return E_POINTER; \
        *count = 0; \
        if (!(*iids = CoTaskMemAlloc( sizeof(**iids) ))) return E_OUTOFMEMORY; \
        **iids = IID_##type; \
        *count = 1; \
        return S_OK; \
    } \
    static HRESULT WINAPI prefix##_GetRuntimeClassName( type *iface, HSTRING *out ) \
    { \
        static const WCHAR class_name[] = L"Windows.Storage." name; \
        if (!out) return E_POINTER; \
        return WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, out ); \
    } \
    static HRESULT WINAPI prefix##_GetTrustLevel( type *iface, TrustLevel *out ) \
    { \
        if (!out) return E_POINTER; \
        *out = BaseTrust; \
        return S_OK; \
    }

DEFINE_VERSION_INSPECTABLE( version_request, ISetVersionRequest, ISetVersionRequest_iface, L"SetVersionRequest" )
DEFINE_VERSION_INSPECTABLE( version_deferral, ISetVersionDeferral, ISetVersionDeferral_iface, L"SetVersionDeferral" )
DEFINE_VERSION_INTERFACE( version_work, IWorkItemHandler, IWorkItemHandler_iface, IUnknown )

static HRESULT WINAPI version_request_get_CurrentVersion( ISetVersionRequest *iface, UINT32 *out )
{
    if (!out) return E_POINTER;
    *out = version_request_from_iface( iface )->current_version;
    return S_OK;
}

static HRESULT WINAPI version_request_get_DesiredVersion( ISetVersionRequest *iface, UINT32 *out )
{
    if (!out) return E_POINTER;
    *out = version_request_from_iface( iface )->desired_version;
    return S_OK;
}

static HRESULT WINAPI version_request_GetDeferral( ISetVersionRequest *iface, ISetVersionDeferral **out )
{
    struct version_request *request = version_request_from_iface( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (InterlockedCompareExchange( &request->state, deferral_taken, 0 )) return E_ILLEGAL_METHOD_CALL;
    ISetVersionDeferral_AddRef( (*out = &request->ISetVersionDeferral_iface) );
    return S_OK;
}

static HRESULT WINAPI version_deferral_Complete( ISetVersionDeferral *iface )
{
    struct version_request *request = version_deferral_from_iface( iface );

    if (InterlockedOr( &request->state, deferral_completed ) & deferral_completed) return E_ILLEGAL_METHOD_CALL;
    if (!SetEvent( request->completed )) return HRESULT_FROM_WIN32(GetLastError());
    return S_OK;
}

static const ISetVersionRequestVtbl version_request_vtbl =
{
    version_request_QueryInterface, version_request_AddRef, version_request_Release,
    version_request_GetIids, version_request_GetRuntimeClassName, version_request_GetTrustLevel,
    version_request_get_CurrentVersion, version_request_get_DesiredVersion, version_request_GetDeferral,
};

static const ISetVersionDeferralVtbl version_deferral_vtbl =
{
    version_deferral_QueryInterface, version_deferral_AddRef, version_deferral_Release,
    version_deferral_GetIids, version_deferral_GetRuntimeClassName, version_deferral_GetTrustLevel,
    version_deferral_Complete,
};

static HRESULT check_action( IAsyncInfo *info )
{
    AsyncStatus status;
    HRESULT hr;

    if (FAILED(hr = IAsyncInfo_get_Status( info, &status ))) return hr;
    return status == Started ? S_OK : E_ABORT;
}

static HRESULT wait_for_version( HANDLE handle, IAsyncInfo *info )
{
    HRESULT hr;

    while (SUCCEEDED(hr = check_action( info )))
    {
        switch (WaitForSingleObject( handle, 100 ))
        {
        case WAIT_OBJECT_0:
        case WAIT_ABANDONED:
            return S_OK;
        case WAIT_TIMEOUT:
            break;
        default:
            return HRESULT_FROM_WIN32(GetLastError());
        }
    }
    return hr;
}

static HRESULT migrate_version( struct version_request *request, IAsyncInfo *info )
{
    IApplicationDataSetVersionHandler *handler;
    HKEY key;
    LONG state;
    HRESULT hr;

    hr = application_data_open_settings( KEY_QUERY_VALUE | KEY_SET_VALUE, TRUE, &key );
    if (FAILED(hr)) return hr;

    if (FAILED(hr = read_version( key, &request->current_version ))) goto done;
    if (request->desired_version < request->current_version)
    {
        hr = E_INVALIDARG;
        goto done;
    }
    if (request->desired_version == request->current_version) goto done;

    hr = IAgileReference_Resolve( request->handler, &IID_IApplicationDataSetVersionHandler, (void **)&handler );
    if (FAILED(hr)) goto done;
    hr = IApplicationDataSetVersionHandler_Invoke( handler, &request->ISetVersionRequest_iface );
    IApplicationDataSetVersionHandler_Release( handler );
    state = InterlockedOr( &request->state, handler_returned );
    if (FAILED(hr)) goto done;

    /* Keep other migrations out until the handler finishes any deferred work. */
    if ((state & deferral_taken) && WaitForSingleObject( request->completed, INFINITE ) != WAIT_OBJECT_0)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }
    if (FAILED(hr = check_action( info ))) goto done;
    hr = HRESULT_FROM_WIN32(RegSetValueExW( key, version_name, 0, REG_DWORD,
                                          (const BYTE *)&request->desired_version, sizeof(request->desired_version) ));

done:
    RegCloseKey( key );
    return hr;
}

static HRESULT WINAPI version_work_Invoke( IWorkItemHandler *iface, IAsyncAction *action )
{
    static const WCHAR mutex_prefix[] = L"Local\\Wine.Uwp.ApplicationDataVersion.";
    struct version_request *request = version_work_from_iface( iface );
    WCHAR mutex_name[ARRAY_SIZE(mutex_prefix) + MAX_PATH];
    UINT32 size = ARRAY_SIZE(mutex_name) - ARRAY_SIZE(mutex_prefix) + 1;
    IAsyncInfo *info;
    HANDLE mutex;
    LONG error;
    HRESULT hr;

    wcscpy( mutex_name, mutex_prefix );
    error = GetCurrentPackageFamilyName( &size, mutex_name + ARRAY_SIZE(mutex_prefix) - 1 );
    if (error) return HRESULT_FROM_WIN32(error);
    if (FAILED(hr = CoInitializeEx( NULL, COINIT_MULTITHREADED ))) return hr;

    if (SUCCEEDED(hr = IAsyncAction_QueryInterface( action, &IID_IAsyncInfo, (void **)&info )))
    {
        if (!(mutex = CreateMutexW( NULL, FALSE, mutex_name ))) hr = HRESULT_FROM_WIN32(GetLastError());
        else
        {
            if (SUCCEEDED(hr = wait_for_version( mutex, info )))
            {
                if (SUCCEEDED(hr = check_action( info ))) hr = migrate_version( request, info );
                ReleaseMutex( mutex );
            }
            CloseHandle( mutex );
        }
        IAsyncInfo_Release( info );
    }
    IAgileReference_Release( request->handler );
    request->handler = NULL;
    CoUninitialize();
    TRACE( "version migration returned %#lx.\n", hr );
    return hr;
}

static const IWorkItemHandlerVtbl version_work_vtbl =
{
    version_work_QueryInterface, version_work_AddRef, version_work_Release, version_work_Invoke,
};

HRESULT application_data_set_version( UINT32 version, IApplicationDataSetVersionHandler *handler, IAsyncAction **out )
{
    static const WCHAR class_name[] = L"Windows.System.Threading.ThreadPool";
    struct version_request *request;
    IThreadPoolStatics *thread_pool;
    HSTRING_HEADER header;
    HSTRING name;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!handler) return E_INVALIDARG;
    if (!(request = calloc( 1, sizeof(*request) ))) return E_OUTOFMEMORY;

    request->ISetVersionRequest_iface.lpVtbl = &version_request_vtbl;
    request->ISetVersionDeferral_iface.lpVtbl = &version_deferral_vtbl;
    request->IWorkItemHandler_iface.lpVtbl = &version_work_vtbl;
    request->ref = 1;
    request->desired_version = version;
    if (!(request->completed = CreateEventW( NULL, TRUE, FALSE, NULL )))
        hr = HRESULT_FROM_WIN32(GetLastError());
    else if (SUCCEEDED(hr = RoGetAgileReference( AGILEREFERENCE_DEFAULT, &IID_IApplicationDataSetVersionHandler,
                                                (IUnknown *)handler, &request->handler )) &&
             SUCCEEDED(hr = WindowsCreateStringReference( class_name, ARRAY_SIZE(class_name) - 1, &header, &name )) &&
             SUCCEEDED(hr = RoGetActivationFactory( name, &IID_IThreadPoolStatics, (void **)&thread_pool )))
    {
        hr = IThreadPoolStatics_RunWithPriorityAndOptionsAsync( thread_pool, &request->IWorkItemHandler_iface,
                                                               WorkItemPriority_Normal, WorkItemOptions_TimeSliced, out );
        IThreadPoolStatics_Release( thread_pool );
    }
    request_release( request );
    return hr;
}
