/* WinRT access to the Windows clipboard.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdint.h>
#define WIDL_using_Windows_Storage_Streams
#include "private.h"
#include "objbase.h"
#include "winuser.h"

#include "wine/list.h"

static HRESULT inspectable_get_iids( const IID *iid, ULONG *count, IID **out )
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc( sizeof(**out) ))) return E_OUTOFMEMORY;
    **out = *iid;
    *count = 1;
    return S_OK;
}

static BOOL is_text_format( HSTRING format )
{
    UINT32 length;
    const WCHAR *data = WindowsGetStringRawBuffer( format, &length );

    return length == 4 && !memcmp( data, L"Text", 4 * sizeof(WCHAR) );
}

struct clipboard_view
{
    IDataPackageView iface;
    LONG ref;
    BOOL has_text;
    HSTRING text;
};

static struct clipboard_view *view_impl( IDataPackageView *iface )
{
    return CONTAINING_RECORD( iface, struct clipboard_view, iface );
}

static HRESULT WINAPI view_QueryInterface( IDataPackageView *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_IDataPackageView ))
        return E_NOINTERFACE;
    IDataPackageView_AddRef( iface );
    *out = iface;
    return S_OK;
}

static ULONG WINAPI view_AddRef( IDataPackageView *iface )
{
    return InterlockedIncrement( &view_impl(iface)->ref );
}

static ULONG WINAPI view_Release( IDataPackageView *iface )
{
    struct clipboard_view *impl = view_impl( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->text );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI view_GetIids( IDataPackageView *iface, ULONG *count, IID **out )
{
    return inspectable_get_iids( &IID_IDataPackageView, count, out );
}

static HRESULT WINAPI view_GetRuntimeClassName( IDataPackageView *iface, HSTRING *out )
{
    const WCHAR *name = RuntimeClass_Windows_ApplicationModel_DataTransfer_DataPackageView;
    return WindowsCreateString( name, wcslen(name), out );
}

static HRESULT WINAPI view_GetTrustLevel( IDataPackageView *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI view_get_RequestedOperation( IDataPackageView *iface, DataPackageOperation *out )
{
    if (!out) return E_POINTER;
    *out = DataPackageOperation_None;
    return S_OK;
}

static HRESULT WINAPI view_Contains( IDataPackageView *iface, HSTRING format, boolean *out )
{
    if (!out) return E_POINTER;
    *out = view_impl(iface)->has_text && is_text_format( format );
    return S_OK;
}

static HRESULT WINAPI view_GetTextAsync( IDataPackageView *iface, IAsyncOperation_HSTRING **out )
{
    struct clipboard_view *view = view_impl( iface );
    HRESULT error = view->has_text ? S_OK : HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    return completed_async_hstring_create( error, view->text, out );
}

static HRESULT WINAPI view_GetCustomTextAsync( IDataPackageView *iface, HSTRING format,
                                              IAsyncOperation_HSTRING **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_text_format( format )) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
    return view_GetTextAsync( iface, out );
}

static HRESULT WINAPI view_get_Properties( IDataPackageView *iface, IDataPackagePropertySetView **out )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_ReportOperationCompleted( IDataPackageView *iface, DataPackageOperation operation )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_get_AvailableFormats( IDataPackageView *iface, IVectorView_HSTRING **out )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_GetDataAsync( IDataPackageView *iface, HSTRING format, IAsyncOperation_IInspectable **out )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_GetUriAsync( IDataPackageView *iface, IAsyncOperation_Uri **out ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetHtmlFormatAsync( IDataPackageView *iface, IAsyncOperation_HSTRING **out ) { return E_NOTIMPL; }
static HRESULT WINAPI view_GetRtfAsync( IDataPackageView *iface, IAsyncOperation_HSTRING **out ) { return E_NOTIMPL; }

static HRESULT WINAPI view_GetResourceMapAsync( IDataPackageView *iface,
                                               IAsyncOperation_IMapView_HSTRING_RandomAccessStreamReference **out )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_GetBitmapAsync( IDataPackageView *iface, IAsyncOperation_RandomAccessStreamReference **out )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI view_GetStorageItemsAsync( IDataPackageView *iface, IAsyncOperation_IVectorView_IStorageItem **out )
{
    return E_NOTIMPL;
}

static const IDataPackageViewVtbl view_vtbl =
{
    view_QueryInterface, view_AddRef, view_Release, view_GetIids, view_GetRuntimeClassName,
    view_GetTrustLevel, view_get_Properties, view_get_RequestedOperation, view_ReportOperationCompleted,
    view_get_AvailableFormats, view_Contains, view_GetDataAsync, view_GetTextAsync, view_GetCustomTextAsync,
    view_GetUriAsync, view_GetHtmlFormatAsync, view_GetResourceMapAsync, view_GetRtfAsync, view_GetBitmapAsync,
    view_GetStorageItemsAsync,
};

struct clipboard_factory
{
    IActivationFactory factory;
    IClipboardStatics statics;
    LONG ref;
};

static struct clipboard_factory *factory_impl( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct clipboard_factory, factory );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct clipboard_factory *impl = factory_impl( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
        *out = iface;
    else if (IsEqualGUID( iid, &IID_IClipboardStatics ))
        *out = &impl->statics;
    else
        return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &factory_impl(iface)->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &factory_impl(iface)->ref );
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **out )
{
    return inspectable_get_iids( &IID_IClipboardStatics, count, out );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *out )
{
    const WCHAR *name = RuntimeClass_Windows_ApplicationModel_DataTransfer_Clipboard;
    return WindowsCreateString( name, wcslen(name), out );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};

DEFINE_IINSPECTABLE_( clipboard, IClipboardStatics, struct clipboard_factory,
                      impl_from_statics, statics, &impl->factory )

static BOOL clipboard_has_foreground_access(void)
{
    HWND foreground = GetForegroundWindow();

    return foreground && GetWindowThreadProcessId( foreground, NULL ) == GetCurrentThreadId();
}

static HRESULT WINAPI clipboard_GetContent( IClipboardStatics *iface, IDataPackageView **out )
{
    struct clipboard_view *view;
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(view = calloc( 1, sizeof(*view) ))) return E_OUTOFMEMORY;
    view->iface.lpVtbl = &view_vtbl;
    view->ref = 1;

    if (clipboard_has_foreground_access() && OpenClipboard( NULL ))
    {
        HANDLE data = GetClipboardData( CF_UNICODETEXT );
        const WCHAR *text;

        if (data && (text = GlobalLock( data )))
        {
            SIZE_T length = 0, capacity = GlobalSize( data ) / sizeof(*text);

            while (length < capacity && text[length]) ++length;
            if (length <= UINT32_MAX && length < capacity)
            {
                hr = WindowsCreateString( text, length, &view->text );
                view->has_text = SUCCEEDED( hr );
            }
            GlobalUnlock( data );
        }
        CloseClipboard();
    }
    if (FAILED( hr ))
    {
        IDataPackageView_Release( &view->iface );
        return hr;
    }
    *out = &view->iface;
    return S_OK;
}

static HRESULT WINAPI clipboard_SetContent( IClipboardStatics *iface, IDataPackage *content )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI clipboard_Flush( IClipboardStatics *iface ) { return E_NOTIMPL; }

static HRESULT WINAPI clipboard_Clear( IClipboardStatics *iface )
{
    HRESULT hr;

    if (!clipboard_has_foreground_access()) return E_ACCESSDENIED;
    if (!OpenClipboard( NULL )) return HRESULT_FROM_WIN32( GetLastError() );
    hr = EmptyClipboard() ? S_OK : HRESULT_FROM_WIN32( GetLastError() );
    CloseClipboard();
    return hr;
}

struct clipboard_listener
{
    struct list entry;
    HWND window;
    LONGLONG token;
    BOOL listening;
    IEventHandler_IInspectable *handler;
};

static const WCHAR listener_class[] = L"WineWinRTClipboardListener";
static INIT_ONCE listener_class_once = INIT_ONCE_STATIC_INIT;
static SRWLOCK listener_lock = SRWLOCK_INIT;
static struct list listeners = LIST_INIT( listeners );
static LONGLONG next_token;

static LRESULT CALLBACK clipboard_window_proc( HWND window, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct clipboard_listener *listener = (void *)GetWindowLongPtrW( window, GWLP_USERDATA );

    switch (msg)
    {
    case WM_CLIPBOARDUPDATE:
        if (listener)
        {
            IEventHandler_IInspectable *handler = NULL;

            AcquireSRWLockShared( &listener_lock );
            if (listener->listening)
            {
                handler = listener->handler;
                IEventHandler_IInspectable_AddRef( handler );
            }
            ReleaseSRWLockShared( &listener_lock );
            if (handler)
            {
                IEventHandler_IInspectable_Invoke( handler, NULL, NULL );
                IEventHandler_IInspectable_Release( handler );
            }
        }
        return 0;
    case WM_APP:
        DestroyWindow( window );
        return 0;
    case WM_NCDESTROY:
        if (listener)
        {
            SetWindowLongPtrW( window, GWLP_USERDATA, 0 );
            RemoveClipboardFormatListener( window );
            AcquireSRWLockExclusive( &listener_lock );
            list_remove( &listener->entry );
            ReleaseSRWLockExclusive( &listener_lock );
            IEventHandler_IInspectable_Release( listener->handler );
            free( listener );
        }
        break;
    }
    return DefWindowProcW( window, msg, wparam, lparam );
}

static BOOL CALLBACK register_listener_class( INIT_ONCE *once, void *param, void **context )
{
    WNDCLASSW class = {0};

    class.lpfnWndProc = clipboard_window_proc;
    if (!GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                             listener_class, &class.hInstance )) return FALSE;
    class.lpszClassName = listener_class;
    if (!RegisterClassW( &class )) return FALSE;
    *context = class.hInstance;
    return TRUE;
}

static HRESULT WINAPI clipboard_add_ContentChanged( IClipboardStatics *iface,
                                                     IEventHandler_IInspectable *handler,
                                                     EventRegistrationToken *token )
{
    struct clipboard_listener *listener;
    HMODULE module;
    HWND window;
    HRESULT hr;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!InitOnceExecuteOnce( &listener_class_once, register_listener_class, NULL, (void **)&module ))
        return HRESULT_FROM_WIN32( GetLastError() );
    if (!(listener = calloc( 1, sizeof(*listener) ))) return E_OUTOFMEMORY;
    if (!(window = CreateWindowExW( 0, listener_class, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE,
                                    NULL, module, NULL )))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        free( listener );
        return hr;
    }
    if (!AddClipboardFormatListener( window ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        DestroyWindow( window );
        free( listener );
        return hr;
    }

    listener->window = window;
    listener->handler = handler;
    listener->listening = TRUE;
    IEventHandler_IInspectable_AddRef( handler );
    AcquireSRWLockExclusive( &listener_lock );
    token->value = listener->token = ++next_token;
    list_add_tail( &listeners, &listener->entry );
    ReleaseSRWLockExclusive( &listener_lock );
    SetWindowLongPtrW( window, GWLP_USERDATA, (LONG_PTR)listener );
    return S_OK;
}

static HRESULT WINAPI clipboard_remove_ContentChanged( IClipboardStatics *iface, EventRegistrationToken token )
{
    struct clipboard_listener *listener;
    HWND window = NULL;

    AcquireSRWLockExclusive( &listener_lock );
    LIST_FOR_EACH_ENTRY( listener, &listeners, struct clipboard_listener, entry )
    {
        if (listener->token != token.value || !listener->listening) continue;
        listener->listening = FALSE;
        window = listener->window;
        break;
    }
    ReleaseSRWLockExclusive( &listener_lock );
    if (window) SendNotifyMessageW( window, WM_APP, 0, 0 );
    return S_OK;
}

static const IClipboardStaticsVtbl clipboard_vtbl =
{
    clipboard_QueryInterface, clipboard_AddRef, clipboard_Release, clipboard_GetIids,
    clipboard_GetRuntimeClassName, clipboard_GetTrustLevel, clipboard_GetContent,
    clipboard_SetContent, clipboard_Flush, clipboard_Clear, clipboard_add_ContentChanged,
    clipboard_remove_ContentChanged,
};

static struct clipboard_factory clipboard =
{
    {&factory_vtbl}, {&clipboard_vtbl},
};

IActivationFactory *clipboard_factory = &clipboard.factory;
