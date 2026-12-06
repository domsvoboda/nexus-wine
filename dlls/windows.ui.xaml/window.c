/* XAML Window backed by the current CoreWindow.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include "wine/uwp_window.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct size_handler { struct size_handler *next; IWindowSizeChangedEventHandler *handler; INT64 token; };
struct activation_handler { struct activation_handler *next; IWindowActivatedEventHandler *handler; INT64 token; };
struct xaml_window
{
    IWindow window;
    IWindow3 window3;
    IWindow2 window2;
    LONG ref;
    ICoreWindow *core;
    IInspectable *content;
    IInspectable *compositor;
    IInspectable *titlebar;
    struct xaml_element *pressed, *focused;
    HWND hwnd;
    WNDPROC previous_proc;
    struct size_handler *size_handlers;
    struct activation_handler *activation_handlers;
    INT64 next_size_token;
};
static struct xaml_window *current_window;
HRESULT xaml_window_focus_element(struct xaml_element *element, boolean *focused)
{
    struct xaml_window *window = current_window;
    struct xaml_element *root, *cursor;
    if (!focused) return E_POINTER;
    *focused = FALSE;
    if (!window || !element || !window->content || !(root = xaml_element_from_interface(window->content))) return S_OK;
    for (cursor = element; cursor && cursor != root; cursor = cursor->parent)
        if (cursor->visibility) return S_OK;
    if (cursor != root || root->visibility) return S_OK;
    IInspectable_AddRef(element->owner);
    if (window->focused) IInspectable_Release(window->focused->owner);
    window->focused = element;
    SetFocus(window->hwnd);
    *focused = TRUE;
    return S_OK;
}
static const WCHAR window_property[] = L"Wine.Xaml.Window";
static struct xaml_window *impl_from_window( IWindow *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_window, window );
}
static HRESULT WINAPI window_QueryInterface( IWindow *iface, REFIID iid, void **out )
{
    TRACE("window %p iid %s\n", iface, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || IsEqualGUID( iid, &IID_IWindow )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IWindow3 )) *out = &impl_from_window(iface)->window3;
    else if (IsEqualGUID( iid, &IID_IWindow2 )) *out = &impl_from_window(iface)->window2;
    else return E_NOINTERFACE;
    IWindow_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI window_AddRef( IWindow *iface ) { return InterlockedIncrement( &impl_from_window( iface )->ref ); }
static ULONG WINAPI window_Release( IWindow *iface )
{
    struct xaml_window *window = impl_from_window( iface );
    ULONG ref = InterlockedDecrement( &window->ref );
    if (!ref)
    {
        struct size_handler *handler;
        struct activation_handler *activation;
        while ((handler = window->size_handlers)) { window->size_handlers = handler->next; IWindowSizeChangedEventHandler_Release(handler->handler); free(handler); }
        while ((activation = window->activation_handlers)) { window->activation_handlers=activation->next; IWindowActivatedEventHandler_Release(activation->handler); free(activation); }
        if (window->content)
        {
            struct xaml_element *element = xaml_element_from_interface( window->content );
            if (element) element->hwnd = NULL;
            IInspectable_Release( window->content );
        }
        if (window->pressed) IInspectable_Release( window->pressed->owner );
        if (window->focused) IInspectable_Release( window->focused->owner );
        if (window->compositor) IInspectable_Release( window->compositor );
        if (window->titlebar) IInspectable_Release( window->titlebar );
        ICoreWindow_Release( window->core );
        free( window );
    }
    return ref;
}
static HRESULT WINAPI window_GetIids( IWindow *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI window_GetRuntimeClassName( IWindow *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Window";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI window_GetTrustLevel( IWindow *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
DEFINE_IINSPECTABLE_(window3, IWindow3, struct xaml_window, from_window3, window3, &impl->window)
static HRESULT WINAPI window3_compositor(IWindow3 *iface, IInspectable **out)
{
    struct xaml_window *window = from_window3(iface);
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!window->compositor && FAILED(hr = xaml_create_compositor(&window->compositor))) return hr;
    *out = window->compositor;
    IInspectable_AddRef(*out);
    return S_OK;
}
static const IWindow3Vtbl window3_vtbl = {window3_QueryInterface, window3_AddRef, window3_Release,
    window3_GetIids, window3_GetRuntimeClassName, window3_GetTrustLevel, window3_compositor};
DEFINE_IINSPECTABLE_(window2, IWindow2, struct xaml_window, from_window2, window2, &impl->window)
static HRESULT WINAPI window2_set_titlebar(IWindow2 *iface, IInspectable *value)
{
    struct xaml_window *window = from_window2(iface);
    if (value && !xaml_element_from_interface(value)) return E_INVALIDARG;
    if (value) IInspectable_AddRef(value);
    if (window->titlebar) IInspectable_Release(window->titlebar);
    window->titlebar = value;
    return S_OK;
}
static const IWindow2Vtbl window2_vtbl = {window2_QueryInterface, window2_AddRef, window2_Release,
    window2_GetIids, window2_GetRuntimeClassName, window2_GetTrustLevel, window2_set_titlebar};
static HRESULT WINAPI window_get_Bounds( IWindow *iface, __x_ABI_CWine_CXaml_CXamlRect *value )
{
    RECT rect;
    TRACE("Window.Bounds\n");
    if (!value) return E_POINTER;
    if (!GetClientRect( impl_from_window( iface )->hwnd, &rect )) return HRESULT_FROM_WIN32( GetLastError() );
    value->x = value->y = 0;
    value->width = rect.right - rect.left;
    value->height = rect.bottom - rect.top;
    return S_OK;
}
static HRESULT WINAPI window_get_Visible( IWindow *iface, boolean *value )
{
    TRACE("Window.Visible\n");
    if (!value) return E_POINTER;
    *value = IsWindowVisible( impl_from_window( iface )->hwnd );
    return S_OK;
}
static HRESULT WINAPI window_get_Content( IWindow *iface, IInspectable **value )
{
    TRACE("Window.Content get\n");
    if (!value) return E_POINTER;
    if ((*value = impl_from_window( iface )->content)) IInspectable_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI window_put_Content( IWindow *iface, IInspectable *value )
{
    struct xaml_window *window = impl_from_window( iface );
    struct xaml_element *element = value ? xaml_element_from_interface( value ) : NULL, *old;
    IInspectable *old_content;
    TRACE("Window.Content set %p\n", value);
    if (value && !element) return E_INVALIDARG;
    if (window->content == value) return S_OK;
    if (element && (element->parent || element->hwnd)) return E_INVALIDARG;
    if (value) IInspectable_AddRef( value );
    old_content = window->content;
    window->content = value;
    if (old_content)
    {
        old = xaml_element_from_interface( old_content );
        if (old) old->hwnd = NULL;
    }
    if (element) element->hwnd = window->hwnd;
    if (window->hwnd) InvalidateRect( window->hwnd, NULL, TRUE );
    if (old_content) IInspectable_Release( old_content );
    return S_OK;
}
static HRESULT WINAPI window_get_CoreWindow( IWindow *iface, IInspectable **value )
{
    struct xaml_window *window = impl_from_window( iface );
    TRACE("Window.CoreWindow\n");
    if (!value) return E_POINTER;
    ICoreWindow_AddRef( window->core );
    *value = (IInspectable *)window->core;
    return S_OK;
}
static HRESULT WINAPI window_get_Dispatcher( IWindow *iface, IInspectable **value )
{
    ICoreDispatcher *dispatcher;
    HRESULT hr;
    TRACE("Window.Dispatcher\n");
    if (!value) return E_POINTER;
    *value = NULL;
    if (SUCCEEDED( hr = ICoreWindow_get_Dispatcher( impl_from_window( iface )->core, &dispatcher )))
        *value = (IInspectable *)dispatcher;
    return hr;
}
#define WINDOW_EVENT(name) \
    static HRESULT WINAPI window_add_##name( IWindow *iface, IUnknown *handler, EventRegistrationToken *token ) { TRACE("Window event " #name " registration not implemented\n"); return E_NOTIMPL; } \
    static HRESULT WINAPI window_remove_##name( IWindow *iface, EventRegistrationToken token ) { return E_NOTIMPL; }
WINDOW_EVENT( Closed )
WINDOW_EVENT( VisibilityChanged )
#undef WINDOW_EVENT
static HRESULT WINAPI window_add_Activated(IWindow *iface,IUnknown *handler,EventRegistrationToken *token)
{
    struct xaml_window *window=impl_from_window(iface); struct activation_handler *entry; HRESULT hr;
    if (!handler || !token) return E_POINTER;
    if (!(entry=calloc(1,sizeof(*entry)))) return E_OUTOFMEMORY;
    if (FAILED(hr=IUnknown_QueryInterface(handler,&IID_IWindowActivatedEventHandler,(void **)&entry->handler))) { free(entry); return hr; }
    entry->token=++window->next_size_token; entry->next=window->activation_handlers; window->activation_handlers=entry; token->value=entry->token; return S_OK;
}
static HRESULT WINAPI window_remove_Activated(IWindow *iface,EventRegistrationToken token)
{
    struct activation_handler **p,*entry;
    for (p=&impl_from_window(iface)->activation_handlers;(entry=*p);p=&entry->next)
        if (entry->token==token.value) { *p=entry->next; IWindowActivatedEventHandler_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static HRESULT WINAPI window_add_SizeChanged(IWindow *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct xaml_window *window = impl_from_window(iface); struct size_handler *entry; HRESULT hr;
    if (!handler || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    hr = IUnknown_QueryInterface(handler, &IID_IWindowSizeChangedEventHandler, (void **)&entry->handler);
    if (FAILED(hr)) { free(entry); return hr; }
    entry->token = ++window->next_size_token; entry->next = window->size_handlers; window->size_handlers = entry; token->value = entry->token; return S_OK;
}
static HRESULT WINAPI window_remove_SizeChanged(IWindow *iface, EventRegistrationToken token)
{
    struct size_handler **cursor, *entry;
    for (cursor = &impl_from_window(iface)->size_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IWindowSizeChangedEventHandler_Release(entry->handler); free(entry); break; }
    return S_OK;
}

struct window_size_args { IWindowSizeChangedEventArgs iface; ICoreWindowEventArgs event; LONG ref; Size size; boolean handled; };
static struct window_size_args *from_size_args(IWindowSizeChangedEventArgs *iface) { return CONTAINING_RECORD(iface, struct window_size_args, iface); }
static HRESULT WINAPI size_args_query(IWindowSizeChangedEventArgs *iface, REFIID iid, void **out)
{ struct window_size_args *args = from_size_args(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IWindowSizeChangedEventArgs)) *out = iface; else if (IsEqualGUID(iid, &IID_ICoreWindowEventArgs)) *out = &args->event; else return E_NOINTERFACE; IWindowSizeChangedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI size_args_addref(IWindowSizeChangedEventArgs *iface) { return InterlockedIncrement(&from_size_args(iface)->ref); }
static ULONG WINAPI size_args_release(IWindowSizeChangedEventArgs *iface) { struct window_size_args *args = from_size_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI size_args_iids(IWindowSizeChangedEventArgs *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI size_args_name(IWindowSizeChangedEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Core.WindowSizeChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI size_args_trust(IWindowSizeChangedEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI size_args_get_size(IWindowSizeChangedEventArgs *iface, Size *out) { if (!out) return E_POINTER; *out = from_size_args(iface)->size; return S_OK; }
static const IWindowSizeChangedEventArgsVtbl size_args_vtbl = {size_args_query, size_args_addref, size_args_release, size_args_iids, size_args_name, size_args_trust, size_args_get_size};
static struct window_size_args *from_size_event(ICoreWindowEventArgs *iface) { return CONTAINING_RECORD(iface, struct window_size_args, event); }
static HRESULT WINAPI size_event_query(ICoreWindowEventArgs *iface, REFIID iid, void **out) { return size_args_query(&from_size_event(iface)->iface, iid, out); }
static ULONG WINAPI size_event_addref(ICoreWindowEventArgs *iface) { return size_args_addref(&from_size_event(iface)->iface); }
static ULONG WINAPI size_event_release(ICoreWindowEventArgs *iface) { return size_args_release(&from_size_event(iface)->iface); }
static HRESULT WINAPI size_event_iids(ICoreWindowEventArgs *iface, ULONG *count, IID **out) { return size_args_iids(&from_size_event(iface)->iface, count, out); }
static HRESULT WINAPI size_event_name(ICoreWindowEventArgs *iface, HSTRING *out) { return size_args_name(&from_size_event(iface)->iface, out); }
static HRESULT WINAPI size_event_trust(ICoreWindowEventArgs *iface, TrustLevel *out) { return size_args_trust(&from_size_event(iface)->iface, out); }
static HRESULT WINAPI size_event_get_handled(ICoreWindowEventArgs *iface, boolean *out) { if (!out) return E_POINTER; *out = from_size_event(iface)->handled; return S_OK; }
static HRESULT WINAPI size_event_put_handled(ICoreWindowEventArgs *iface, boolean value) { from_size_event(iface)->handled = value; return S_OK; }
static const ICoreWindowEventArgsVtbl size_event_vtbl = {size_event_query, size_event_addref, size_event_release, size_event_iids, size_event_name, size_event_trust, size_event_get_handled, size_event_put_handled};
struct window_activation_args { IWindowActivatedEventArgs iface; ICoreWindowEventArgs event; LONG ref; CoreWindowActivationState state; boolean handled; };
static struct window_activation_args *activation_from_iface(IWindowActivatedEventArgs *iface) { return CONTAINING_RECORD(iface,struct window_activation_args,iface); }
static HRESULT WINAPI activation_args_query(IWindowActivatedEventArgs *iface,REFIID iid,void **out)
{ struct window_activation_args *a=activation_from_iface(iface); if (!out) return E_POINTER; *out=NULL; if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IWindowActivatedEventArgs)) *out=iface; else if (IsEqualGUID(iid,&IID_ICoreWindowEventArgs)) *out=&a->event; else return E_NOINTERFACE; IWindowActivatedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI activation_args_addref(IWindowActivatedEventArgs *iface) { return InterlockedIncrement(&activation_from_iface(iface)->ref); }
static ULONG WINAPI activation_args_release(IWindowActivatedEventArgs *iface) { struct window_activation_args *a=activation_from_iface(iface); ULONG ref=InterlockedDecrement(&a->ref); if (!ref) free(a); return ref; }
static HRESULT WINAPI activation_args_iids(IWindowActivatedEventArgs *iface,ULONG *count,IID **out) { if (!count || !out) return E_POINTER; *count=0; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI activation_args_name(IWindowActivatedEventArgs *iface,HSTRING *out) { static const WCHAR n[]=L"Windows.UI.Core.WindowActivatedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(n,ARRAY_SIZE(n)-1,out); }
static HRESULT WINAPI activation_args_trust(IWindowActivatedEventArgs *iface,TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI activation_args_state(IWindowActivatedEventArgs *iface,CoreWindowActivationState *out) { if (!out) return E_POINTER; *out=activation_from_iface(iface)->state; return S_OK; }
static const IWindowActivatedEventArgsVtbl activation_args_vtbl={activation_args_query,activation_args_addref,activation_args_release,activation_args_iids,activation_args_name,activation_args_trust,activation_args_state};
static struct window_activation_args *activation_from_event(ICoreWindowEventArgs *iface) { return CONTAINING_RECORD(iface,struct window_activation_args,event); }
static HRESULT WINAPI activation_event_query(ICoreWindowEventArgs *iface,REFIID iid,void **out) { return activation_args_query(&activation_from_event(iface)->iface,iid,out); }
static ULONG WINAPI activation_event_addref(ICoreWindowEventArgs *iface) { return activation_args_addref(&activation_from_event(iface)->iface); }
static ULONG WINAPI activation_event_release(ICoreWindowEventArgs *iface) { return activation_args_release(&activation_from_event(iface)->iface); }
static HRESULT WINAPI activation_event_iids(ICoreWindowEventArgs *iface,ULONG *count,IID **out) { return activation_args_iids(&activation_from_event(iface)->iface,count,out); }
static HRESULT WINAPI activation_event_name(ICoreWindowEventArgs *iface,HSTRING *out) { return activation_args_name(&activation_from_event(iface)->iface,out); }
static HRESULT WINAPI activation_event_trust(ICoreWindowEventArgs *iface,TrustLevel *out) { return activation_args_trust(&activation_from_event(iface)->iface,out); }
static HRESULT WINAPI activation_event_get(ICoreWindowEventArgs *iface,boolean *out) { if (!out) return E_POINTER; *out=activation_from_event(iface)->handled; return S_OK; }
static HRESULT WINAPI activation_event_set(ICoreWindowEventArgs *iface,boolean value) { activation_from_event(iface)->handled=value; return S_OK; }
static const ICoreWindowEventArgsVtbl activation_event_vtbl={activation_event_query,activation_event_addref,activation_event_release,activation_event_iids,activation_event_name,activation_event_trust,activation_event_get,activation_event_set};
static void notify_activation(struct xaml_window *window,CoreWindowActivationState state)
{
    struct activation_handler *entry; struct window_activation_args *args; IWindowActivatedEventHandler **handlers; UINT32 count=0,i=0;
    for (entry=window->activation_handlers;entry;entry=entry->next) ++count;
    if (!count || !(handlers=calloc(count,sizeof(*handlers)))) return;
    if (!(args=calloc(1,sizeof(*args)))) { free(handlers); return; }
    args->iface.lpVtbl=&activation_args_vtbl; args->event.lpVtbl=&activation_event_vtbl; args->ref=1; args->state=state;
    for (entry=window->activation_handlers;entry;entry=entry->next) { handlers[i]=entry->handler; IWindowActivatedEventHandler_AddRef(handlers[i]); ++i; }
    for (i=0;i<count;++i) { HRESULT hr=IWindowActivatedEventHandler_Invoke(handlers[i],(IInspectable *)&window->window,(IInspectable *)&args->iface); if (FAILED(hr)) WARN("activation handler failed %#lx\n",hr); IWindowActivatedEventHandler_Release(handlers[i]); }
    IWindowActivatedEventArgs_Release(&args->iface); free(handlers);
}
static void notify_size_changed(struct xaml_window *window, UINT width, UINT height)
{
    struct size_handler *entry; struct window_size_args *args; IWindowSizeChangedEventHandler **handlers; UINT32 count = 0, i = 0;
    for (entry = window->size_handlers; entry; entry = entry->next) ++count;
    if (!count || !(handlers = calloc(count, sizeof(*handlers)))) return;
    if (!(args = calloc(1, sizeof(*args)))) { free(handlers); return; }
    args->iface.lpVtbl = &size_args_vtbl; args->event.lpVtbl = &size_event_vtbl; args->ref = 1; args->size.Width = width; args->size.Height = height;
    for (entry = window->size_handlers; entry; entry = entry->next) { handlers[i] = entry->handler; IWindowSizeChangedEventHandler_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i) { HRESULT hr = IWindowSizeChangedEventHandler_Invoke(handlers[i], (IInspectable *)&window->window, (IInspectable *)&args->iface); if (FAILED(hr)) WARN("size handler failed %#lx\n", hr); IWindowSizeChangedEventHandler_Release(handlers[i]); }
    IWindowSizeChangedEventArgs_Release(&args->iface); free(handlers);
}
static HRESULT WINAPI window_Activate( IWindow *iface )
{
    struct xaml_window *window = impl_from_window( iface );
    HRESULT hr = ICoreWindow_Activate( window->core );
    if (SUCCEEDED( hr ) && window->hwnd)
    {
        struct xaml_element *element = xaml_element_from_interface(window->content);
        if (element) xaml_element_loaded(element);
        InvalidateRect( window->hwnd, NULL, TRUE );
    }
    return hr;
}
static HRESULT WINAPI window_Close( IWindow *iface ) { return ICoreWindow_Close( impl_from_window( iface )->core ); }
static const IWindowVtbl window_vtbl =
{
    window_QueryInterface, window_AddRef, window_Release, window_GetIids, window_GetRuntimeClassName,
    window_GetTrustLevel, window_get_Bounds, window_get_Visible, window_get_Content, window_put_Content,
    window_get_CoreWindow, window_get_Dispatcher, window_add_Activated, window_remove_Activated,
    window_add_Closed, window_remove_Closed, window_add_SizeChanged, window_remove_SizeChanged,
    window_add_VisibilityChanged, window_remove_VisibilityChanged, window_Activate, window_Close
};

static LRESULT CALLBACK xaml_window_proc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam )
{
    struct xaml_window *window = GetPropW( hwnd, window_property );
    struct xaml_element *root, *hit;
    WNDPROC previous;
    POINT point;
    if (!window) return DefWindowProcW( hwnd, message, wparam, lparam );
    previous = window->previous_proc;
    root = window->content ? xaml_element_from_interface( window->content ) : NULL;
    switch (message)
    {
    case WM_NCHITTEST:
        if (window->titlebar)
        {
            struct xaml_element *title = xaml_element_from_interface(window->titlebar);
            point.x = (SHORT)LOWORD(lparam); point.y = (SHORT)HIWORD(lparam);
            ScreenToClient(hwnd, &point);
            if (title && PtInRect(&title->bounds, point) && !(root && xaml_element_hit_test(root, point))) return HTCAPTION;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        RECT bounds;
        HDC dc = BeginPaint( hwnd, &paint );
        GetClientRect( hwnd, &bounds );
        FillRect( dc, &bounds, (HBRUSH)(COLOR_WINDOW + 1) );
        if (root) xaml_element_draw( root, dc, &bounds );
        EndPaint( hwnd, &paint );
        return 0;
    }
    case WM_LBUTTONDOWN:
        point.x = (SHORT)LOWORD( lparam );
        point.y = (SHORT)HIWORD( lparam );
        TRACE("pointer down at %ld,%ld\n", point.x, point.y);
        if (root && (hit = xaml_element_hit_test( root, point )))
        {
            TRACE("pointer hit element %p owner %p\n", hit, hit->owner);
            if (window->pressed) IInspectable_Release( window->pressed->owner );
            window->pressed = hit;
            IInspectable_AddRef( hit->owner );
            if (window->focused) IInspectable_Release(window->focused->owner);
            window->focused = hit; IInspectable_AddRef(hit->owner);
            SetCapture( hwnd );
        }
        break;
    case WM_LBUTTONUP:
        point.x = (SHORT)LOWORD( lparam );
        point.y = (SHORT)HIWORD( lparam );
        if (window->pressed)
        {
            struct xaml_element *pressed = window->pressed;
            window->pressed = NULL;
            ReleaseCapture();
            if (root && xaml_element_hit_test( root, point ) == pressed)
            {
                HRESULT hr = xaml_button_click( pressed );
                if (hr == S_FALSE) hr = xaml_list_view_click( pressed, point );
                if (hr == S_FALSE) hr = xaml_pivot_click( pressed, point );
                if (FAILED( hr )) WARN( "button handler failed, hr %#lx.\n", hr );
                InvalidateRect(hwnd, NULL, TRUE);
            }
            IInspectable_Release( pressed->owner );
        }
        break;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        if (window->pressed)
        {
            struct xaml_element *pressed = window->pressed;
            window->pressed = NULL;
            if (message == WM_CANCELMODE && GetCapture() == hwnd) ReleaseCapture();
            IInspectable_Release( pressed->owner );
        }
        break;
    case WM_RBUTTONUP:
    {
        BOOL handled = FALSE;
        point.x = (SHORT)LOWORD(lparam); point.y = (SHORT)HIWORD(lparam);
        hit = root ? xaml_element_hit_test(root, point) : NULL;
        if (hit) xaml_element_right_tapped(hit, point, &handled);
        if (handled) return 0;
        break;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        BOOL handled = FALSE;
        HRESULT hr = xaml_element_key_down(window->focused ? window->focused : root, wparam, lparam, &handled);
        if (FAILED(hr)) WARN("key handler failed %#lx.\n", hr);
        if (handled) return 0;
        break;
    }
    case WM_SIZE:
        notify_size_changed(window, LOWORD(lparam), HIWORD(lparam));
        InvalidateRect( hwnd, NULL, TRUE );
        break;
    case WM_ACTIVATE:
        notify_activation(window, LOWORD(wparam)==WA_INACTIVE ? CoreWindowActivationState_Deactivated :
                LOWORD(wparam)==WA_CLICKACTIVE ? CoreWindowActivationState_PointerActivated : CoreWindowActivationState_CodeActivated);
        break;
    case WM_NCDESTROY:
        if (root) root->hwnd = NULL;
        window->hwnd = NULL;
        RemovePropW( hwnd, window_property );
        break;
    }
    return CallWindowProcW( previous, hwnd, message, wparam, lparam );
}

static HRESULT create_window( struct xaml_window **out )
{
    struct uwp_window_interop *interop;
    struct xaml_window *window;
    ICoreWindow *core;
    HWND hwnd;
    HRESULT hr;
    if (FAILED( hr = xaml_lifecycle_get_core_window( &core ))) return hr;
    if (FAILED( hr = ICoreWindow_QueryInterface( core, &uwp_core_window_interop_iid, (void **)&interop )))
    {
        ICoreWindow_Release( core );
        return hr;
    }
    hr = interop->lpVtbl->get_WindowHandle( interop, &hwnd );
    interop->lpVtbl->Release( interop );
    if (FAILED( hr )) { ICoreWindow_Release( core ); return hr; }
    if (!(window = calloc( 1, sizeof(*window) ))) { ICoreWindow_Release( core ); return E_OUTOFMEMORY; }
    window->window.lpVtbl = &window_vtbl;
    window->window3.lpVtbl = &window3_vtbl;
    window->window2.lpVtbl = &window2_vtbl;
    window->ref = 1;
    window->core = core;
    window->hwnd = hwnd;
    if (!SetPropW( hwnd, window_property, window ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        IWindow_Release( &window->window );
        return hr;
    }
    SetLastError( 0 );
    window->previous_proc = (WNDPROC)SetWindowLongPtrW( hwnd, GWLP_WNDPROC, (LONG_PTR)xaml_window_proc );
    if (!window->previous_proc && GetLastError())
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        RemovePropW( hwnd, window_property );
        IWindow_Release( &window->window );
        return hr;
    }
    *out = window;
    return S_OK;
}
void xaml_window_cleanup(void)
{
    struct xaml_window *window = current_window;
    current_window = NULL;
    if (!window) return;
    if (window->hwnd)
    {
        SetWindowLongPtrW( window->hwnd, GWLP_WNDPROC, (LONG_PTR)window->previous_proc );
        RemovePropW( window->hwnd, window_property );
    }
    IWindow_Release( &window->window );
}

struct window_factory { IActivationFactory activation; IWindowStatics statics; LONG ref; };
static struct window_factory *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct window_factory, activation );
}
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct window_factory *factory = impl_from_activation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) *out = &factory->activation;
    else if (IsEqualGUID( iid, &IID_IWindowStatics )) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_activation( iface )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_activation( iface )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return window_GetRuntimeClassName( NULL, name ); }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return window_GetTrustLevel( NULL, level ); }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids, factory_GetRuntimeClassName,
    factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE_( statics, IWindowStatics, struct window_factory, impl_from_statics,
        statics, &impl->activation )
static HRESULT WINAPI statics_get_Current( IWindowStatics *iface, IInspectable **value )
{
    ICoreWindow *core;
    HRESULT hr;
    if (!value) return E_POINTER;
    *value = NULL;
    /* A thread without a XAML window has no current window. */
    hr = xaml_lifecycle_get_core_window( &core );
    if (hr == RPC_E_WRONG_THREAD) return S_OK;
    if (FAILED( hr )) return hr;
    ICoreWindow_Release( core );
    if (!current_window && FAILED( hr = create_window( &current_window ))) return hr;
    IWindow_AddRef( &current_window->window );
    *value = (IInspectable *)&current_window->window;
    return S_OK;
}
static const IWindowStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel, statics_get_Current
};
static struct window_factory window_factory = { { &activation_vtbl }, { &statics_vtbl }, 1 };
IActivationFactory *xaml_window_factory = &window_factory.activation;
