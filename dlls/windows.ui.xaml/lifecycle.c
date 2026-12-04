/* XAML application lifecycle over CoreApplication.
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
#include "winternl.h"
#include <stdlib.h>

struct xaml_run
{
    IFrameworkViewSource source;
    IFrameworkView view;
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs activated;
    IApplicationInitializationCallbackParams params;
    IApplicationInitializationCallback *callback;
    ICoreApplicationView *app_view;
    ICoreWindow *window;
    IInspectable *outer;
    IApplication *application;
    EventRegistrationToken activated_token;
    BOOL subscribed;
    BOOL shutting_down;
    DWORD thread_id;
    LONG ref;
    HRESULT result;
};

static struct xaml_run *current_run;
static SRWLOCK current_run_lock = SRWLOCK_INIT;

static ULONG run_release( struct xaml_run *run )
{
    ULONG ref = InterlockedDecrement( &run->ref );
    if (!ref) free( run );
    return ref;
}

static struct xaml_run *run_from_source( IFrameworkViewSource *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_run, source );
}
static struct xaml_run *run_from_view( IFrameworkView *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_run, view );
}
static struct xaml_run *run_from_activated( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_run, activated );
}
static struct xaml_run *run_from_params( IApplicationInitializationCallbackParams *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_run, params );
}

static struct xaml_run *acquire_current_run(void)
{
    struct xaml_run *run;
    AcquireSRWLockShared( &current_run_lock );
    run = current_run;
    if (!run || run->shutting_down || run->thread_id != GetCurrentThreadId()) run = NULL;
    else InterlockedIncrement( &run->ref );
    ReleaseSRWLockShared( &current_run_lock );
    return run;
}

HRESULT xaml_lifecycle_set_application( IInspectable *outer, IApplication *application )
{
    struct xaml_run *run = acquire_current_run();
    HRESULT hr = S_OK;
    if (!run) return RPC_E_WRONG_THREAD;
    if (outer) IInspectable_AddRef( outer );
    else IApplication_AddRef( application );
    AcquireSRWLockExclusive( &current_run_lock );
    if (run->application) hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        run->application = application;
        run->outer = outer;
    }
    ReleaseSRWLockExclusive( &current_run_lock );
    if (FAILED( hr ))
    {
        if (outer) IInspectable_Release( outer );
        else IApplication_Release( application );
    }
    run_release( run );
    return hr;
}

HRESULT xaml_lifecycle_get_core_window( ICoreWindow **value )
{
    struct xaml_run *run;
    HRESULT hr = S_OK;
    if (!value) return E_POINTER;
    *value = NULL;
    if (!(run = acquire_current_run())) return RPC_E_WRONG_THREAD;
    if (!run->window) hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        ICoreWindow_AddRef( run->window );
        *value = run->window;
    }
    run_release( run );
    return hr;
}

HRESULT xaml_lifecycle_get_current_application( IInspectable **value, BOOL *has_run )
{
    struct xaml_run *run;
    HRESULT hr = S_OK;
    if (!value) return E_POINTER;
    *value = NULL;
    /* Application.Current is process-wide; Window.Current remains bound to
     * its UI thread. Pin the application before shutdown can release it. */
    AcquireSRWLockShared( &current_run_lock );
    run = current_run;
    if (has_run) *has_run = !!run;
    if (!run || run->shutting_down) hr = RPC_E_WRONG_THREAD;
    else if (run->application)
    {
        IApplication_AddRef( run->application );
        *value = (IInspectable *)run->application;
    }
    ReleaseSRWLockShared( &current_run_lock );
    return hr;
}

HRESULT xaml_lifecycle_get_application( IInspectable **value )
{
    return xaml_lifecycle_get_current_application( value, NULL );
}

HRESULT xaml_lifecycle_request_exit(void)
{
    struct xaml_run *run;
    ICoreWindow *window = NULL;
    HRESULT hr;

    AcquireSRWLockShared( &current_run_lock );
    run = current_run;
    if (run && !run->shutting_down && run->window)
    {
        window = run->window;
        ICoreWindow_AddRef( window );
    }
    ReleaseSRWLockShared( &current_run_lock );
    if (!window) return E_ILLEGAL_METHOD_CALL;
    /* Close posts to the owning UI thread. Let Application.Start return and
     * the packaged entry thread finish its cleanup before ending the process. */
    hr = ICoreWindow_Close( window );
    ICoreWindow_Release( window );
    return hr;
}

static HRESULT WINAPI source_QueryInterface( IFrameworkViewSource *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IFrameworkViewSource )) return E_NOINTERFACE;
    *out = iface;
    IFrameworkViewSource_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI source_AddRef( IFrameworkViewSource *iface )
{
    return InterlockedIncrement( &run_from_source( iface )->ref );
}
static ULONG WINAPI source_Release( IFrameworkViewSource *iface )
{
    return run_release( run_from_source( iface ) );
}
static HRESULT WINAPI source_GetIids( IFrameworkViewSource *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI source_GetRuntimeClassName( IFrameworkViewSource *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI source_GetTrustLevel( IFrameworkViewSource *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI source_CreateView( IFrameworkViewSource *iface, IFrameworkView **view )
{
    if (!view) return E_POINTER;
    *view = &run_from_source( iface )->view;
    IFrameworkView_AddRef( *view );
    return S_OK;
}
static const IFrameworkViewSourceVtbl source_vtbl =
{
    source_QueryInterface, source_AddRef, source_Release, source_GetIids,
    source_GetRuntimeClassName, source_GetTrustLevel, source_CreateView
};

static HRESULT WINAPI view_QueryInterface( IFrameworkView *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IFrameworkView )) return E_NOINTERFACE;
    *out = iface;
    IFrameworkView_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI view_AddRef( IFrameworkView *iface ) { return InterlockedIncrement( &run_from_view( iface )->ref ); }
static ULONG WINAPI view_Release( IFrameworkView *iface ) { return run_release( run_from_view( iface ) ); }
static HRESULT WINAPI view_GetIids( IFrameworkView *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetRuntimeClassName( IFrameworkView *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetTrustLevel( IFrameworkView *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI view_Initialize( IFrameworkView *iface, ICoreApplicationView *app_view )
{
    struct xaml_run *run = run_from_view( iface );
    HRESULT hr;
    ICoreApplicationView_AddRef( app_view );
    run->app_view = app_view;
    hr = ICoreApplicationView_add_Activated( app_view, &run->activated, &run->activated_token );
    run->subscribed = SUCCEEDED( hr );
    return hr;
}
static HRESULT WINAPI view_SetWindow( IFrameworkView *iface, ICoreWindow *window )
{
    struct xaml_run *run = run_from_view( iface );
    ICoreWindow_AddRef( window );
    AcquireSRWLockExclusive( &current_run_lock );
    run->window = window;
    ReleaseSRWLockExclusive( &current_run_lock );
    return IApplicationInitializationCallback_Invoke( run->callback, (IInspectable *)&run->params );
}
static HRESULT WINAPI view_Load( IFrameworkView *iface, HSTRING entry_point ) { return S_OK; }
static HRESULT WINAPI view_Run( IFrameworkView *iface )
{
    struct xaml_run *run = run_from_view( iface );
    ICoreDispatcher *dispatcher;
    HRESULT hr;
    if (FAILED( hr = ICoreWindow_get_Dispatcher( run->window, &dispatcher ))) return hr;
    hr = ICoreDispatcher_ProcessEvents( dispatcher, CoreProcessEventsOption_ProcessUntilQuit );
    ICoreDispatcher_Release( dispatcher );
    return hr;
}
static HRESULT WINAPI view_Uninitialize( IFrameworkView *iface )
{
    struct xaml_run *run = run_from_view( iface );
    HRESULT hr = S_OK;
    if (run->subscribed)
    {
        hr = ICoreApplicationView_remove_Activated( run->app_view, run->activated_token );
        run->subscribed = FALSE;
    }
    return hr;
}
static const IFrameworkViewVtbl view_vtbl =
{
    view_QueryInterface, view_AddRef, view_Release, view_GetIids, view_GetRuntimeClassName,
    view_GetTrustLevel, view_Initialize, view_SetWindow, view_Load, view_Run, view_Uninitialize
};

static HRESULT WINAPI activated_QueryInterface( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface,
        REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) &&
        !IsEqualGUID( iid, &IID_ITypedEventHandler_CoreApplicationView_IActivatedEventArgs )) return E_NOINTERFACE;
    *out = iface;
    ITypedEventHandler_CoreApplicationView_IActivatedEventArgs_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI activated_AddRef( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface )
{
    return InterlockedIncrement( &run_from_activated( iface )->ref );
}
static ULONG WINAPI activated_Release( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface )
{
    return run_release( run_from_activated( iface ) );
}
static HRESULT WINAPI activated_Invoke( ITypedEventHandler_CoreApplicationView_IActivatedEventArgs *iface,
        ICoreApplicationView *sender, IActivatedEventArgs *args )
{
    struct xaml_run *run = run_from_activated( iface );
    IApplicationOverrides *overrides;
    ILaunchActivatedEventArgs *launch;
    HRESULT hr;
    if (!run->outer) return E_UNEXPECTED;
    if (FAILED( hr = IInspectable_QueryInterface( run->outer, &IID_IApplicationOverrides, (void **)&overrides ))) return hr;
    if (SUCCEEDED( hr = IActivatedEventArgs_QueryInterface( args, &IID_ILaunchActivatedEventArgs, (void **)&launch )))
    {
        hr = IApplicationOverrides_OnLaunched( overrides, (IInspectable *)launch );
        ILaunchActivatedEventArgs_Release( launch );
    }
    IApplicationOverrides_Release( overrides );
    return hr;
}
static const ITypedEventHandler_CoreApplicationView_IActivatedEventArgsVtbl activated_vtbl =
{
    activated_QueryInterface, activated_AddRef, activated_Release, activated_Invoke
};

static HRESULT WINAPI params_QueryInterface( IApplicationInitializationCallbackParams *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IApplicationInitializationCallbackParams )) return E_NOINTERFACE;
    *out = iface;
    IApplicationInitializationCallbackParams_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI params_AddRef( IApplicationInitializationCallbackParams *iface )
{
    return InterlockedIncrement( &run_from_params( iface )->ref );
}
static ULONG WINAPI params_Release( IApplicationInitializationCallbackParams *iface )
{
    return run_release( run_from_params( iface ) );
}
static HRESULT WINAPI params_GetIids( IApplicationInitializationCallbackParams *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI params_GetRuntimeClassName( IApplicationInitializationCallbackParams *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.ApplicationInitializationCallbackParams";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI params_GetTrustLevel( IApplicationInitializationCallbackParams *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static const IApplicationInitializationCallbackParamsVtbl params_vtbl =
{
    params_QueryInterface, params_AddRef, params_Release, params_GetIids,
    params_GetRuntimeClassName, params_GetTrustLevel
};

HRESULT xaml_get_core_application_factory( REFIID iid, void **out )
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Core.CoreApplication";
    HSTRING_HEADER header;
    HSTRING name;
    HRESULT hr;

    if (FAILED( hr = WindowsCreateStringReference( class_name, ARRAY_SIZE(class_name) - 1, &header, &name )))
        return hr;
    return RoGetActivationFactory( name, iid, out );
}

static DWORD WINAPI xaml_run_thread( void *arg )
{
    struct xaml_run *run = arg;
    ICoreApplication *core;
    HRESULT hr;

    AcquireSRWLockExclusive( &current_run_lock );
    run->thread_id = GetCurrentThreadId();
    ReleaseSRWLockExclusive( &current_run_lock );
    if (FAILED( hr = RoInitialize( RO_INIT_SINGLETHREADED ))) goto done;
    if (SUCCEEDED( hr = xaml_get_core_application_factory( &IID_ICoreApplication, (void **)&core )))
    {
        hr = ICoreApplication_Run( core, &run->source );
        ICoreApplication_Release( core );
    }
    AcquireSRWLockExclusive( &current_run_lock );
    run->shutting_down = TRUE;
    ReleaseSRWLockExclusive( &current_run_lock );
    xaml_window_cleanup();
    if (run->window) ICoreWindow_Release( run->window );
    if (run->app_view) ICoreApplicationView_Release( run->app_view );
    if (run->outer)
    {
        IInspectable *outer = run->outer;
        run->outer = NULL;
        run->application = NULL;
        IInspectable_Release( outer );
    }
    else if (run->application)
    {
        IApplication *application = run->application;
        run->application = NULL;
        IApplication_Release( application );
    }
    RoUninitialize();
done:
    run->result = hr;
    return 0;
}

/* A packaged application's last view has closed.  Let its entry thread return
 * from Application.Start and run its own cleanup before ending background
 * framework threads. Restrict this to the initial thread of a packaged app. */
static DWORD WINAPI wait_for_application_entry( void *arg )
{
    HANDLE entry = arg;
    DWORD code;
    BOOL exited = WaitForSingleObject( entry, INFINITE ) == WAIT_OBJECT_0 &&
                  GetExitCodeThread( entry, &code );
    CloseHandle( entry );
    if (exited) ExitProcess( code );
    return 0;
}

static void monitor_packaged_application_entry(void)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)GetModuleHandleW( NULL );
    IMAGE_NT_HEADERS *nt;
    void *start;
    UINT32 length = 0;
    HANDLE entry, thread;

    if (GetCurrentPackageFullName( &length, NULL ) != ERROR_INSUFFICIENT_BUFFER) return;
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    nt = (IMAGE_NT_HEADERS *)((char *)dos + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    if (NtQueryInformationThread( GetCurrentThread(), ThreadQuerySetWin32StartAddress,
                                 &start, sizeof(start), NULL )) return;
    if (start != (char *)dos + nt->OptionalHeader.AddressOfEntryPoint) return;
    if (!DuplicateHandle( GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                          &entry, 0, FALSE, DUPLICATE_SAME_ACCESS )) return;
    if ((thread = CreateThread( NULL, 0, wait_for_application_entry, entry, 0, NULL )))
        CloseHandle( thread );
    else CloseHandle( entry );
}

HRESULT xaml_lifecycle_start( IApplicationInitializationCallback *callback )
{
    struct xaml_run *run;
    IUnknown *agile;
    HANDLE thread;
    HRESULT hr;
    if (!callback) return E_INVALIDARG;
    /* Until callback marshalling is implemented, do not use an apartment-bound
     * delegate on the new UI thread. */
    if (FAILED( IApplicationInitializationCallback_QueryInterface( callback, &IID_IAgileObject, (void **)&agile )))
        return E_NOTIMPL;
    IUnknown_Release( agile );
    if (!(run = calloc( 1, sizeof(*run) ))) return E_OUTOFMEMORY;
    run->source.lpVtbl = &source_vtbl;
    run->view.lpVtbl = &view_vtbl;
    run->activated.lpVtbl = &activated_vtbl;
    run->params.lpVtbl = &params_vtbl;
    run->ref = 1;
    run->callback = callback;
    IApplicationInitializationCallback_AddRef( callback );
    AcquireSRWLockExclusive( &current_run_lock );
    if (current_run)
    {
        ReleaseSRWLockExclusive( &current_run_lock );
        IApplicationInitializationCallback_Release( callback );
        free( run );
        return E_ILLEGAL_METHOD_CALL;
    }
    current_run = run;
    ReleaseSRWLockExclusive( &current_run_lock );
    if ((thread = CreateThread( NULL, 0, xaml_run_thread, run, 0, NULL )))
    {
        WaitForSingleObject( thread, INFINITE );
        CloseHandle( thread );
        hr = run->result;
    }
    else hr = HRESULT_FROM_WIN32( GetLastError() );
    AcquireSRWLockExclusive( &current_run_lock );
    current_run = NULL;
    ReleaseSRWLockExclusive( &current_run_lock );
    IApplicationInitializationCallback_Release( callback );
    run_release( run );
    if (SUCCEEDED( hr )) monitor_packaged_application_entry();
    return hr;
}
