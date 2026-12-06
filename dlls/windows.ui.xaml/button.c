/* Windows.UI.Xaml.Controls.Button.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include "weakref.h"
#include "wine/list.h"
#include <limits.h>
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct click_handler
{
    struct list entry;
    EventRegistrationToken token;
    IRoutedEventHandler *handler;
};
struct button
{
    IInspectable inner;
    IInspectable *outer;
    IButton button;
    IHyperlinkButton hyperlink;
    struct xaml_element element;
    IButtonBase base;
    IContentControl content_control;
    struct weak_reference_source weak_source;
    INT64 next_token;
    INT32 click_mode;
    IInspectable *content, *command, *command_parameter, *navigate_uri;
    BOOL is_hyperlink;
    IInspectable *dependency_inner, *dependency, *framework;
    struct list handlers;
};
static struct button *impl_from_button( IButton *iface ) { return CONTAINING_RECORD( iface, struct button, button ); }
static HRESULT WINAPI button_QueryInterface( IButton *iface, REFIID iid, void **out )
{
    struct button *button = impl_from_button( iface );
    TRACE("button %p iid %s\n", button, debugstr_guid(iid));
    if (button->outer) return IInspectable_QueryInterface(button->outer, iid, out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        (!button->is_hyperlink && IsEqualGUID( iid, &IID_IButton ))) *out = &button->button;
    else if (IsEqualGUID( iid, &IID_IWeakReferenceSource )) *out = &button->weak_source.IWeakReferenceSource_iface;
    else if (IsEqualGUID( iid, &IID_IButtonBase )) *out = &button->base;
    else if (button->is_hyperlink && IsEqualGUID(iid, &IID_IHyperlinkButton)) *out = &button->hyperlink;
    else if (IsEqualGUID( iid, &IID_IContentControl )) *out = &button->content_control;
    else if (IsEqualGUID( iid, &IID_IControl ) || IsEqualGUID( iid, &IID_IControl2 ) || IsEqualGUID( iid, &IID_IControl3 ) || IsEqualGUID( iid, &IID_IControl7 ) || IsEqualGUID( iid, &IID_IControlProtected ))
        return button->dependency_inner ? IInspectable_QueryInterface(button->dependency_inner, iid, out) : E_NOINTERFACE;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(button->dependency_inner, iid, out);
    else if (IsEqualGUID( iid, &IID_IFrameworkElement )) *out = button->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(button->dependency_inner, iid, out); else if (IsEqualGUID( iid, &xaml_iid_dependency_object )) *out = button->dependency;
    else if (IsEqualGUID( iid, &xaml_iid_ui_element )) *out = &button->element.ui;
    else if (IsEqualGUID( iid, &xaml_iid_ui_element4 )) *out = &button->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &button->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &button->element.ui7;
    else return E_NOINTERFACE;
    IButton_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI button_AddRef( IButton *iface )
{ struct button *button = impl_from_button(iface); return button->outer ? IInspectable_AddRef(button->outer) : weak_reference_strong_add_ref(&button->weak_source); }
static ULONG release_button_inner(struct button *button)
{
    ULONG ref = weak_reference_strong_release( &button->weak_source );
    if (!ref)
    {
        struct click_handler *handler, *next;
        LIST_FOR_EACH_ENTRY_SAFE( handler, next, &button->handlers, struct click_handler, entry )
        {
            list_remove( &handler->entry );
            IRoutedEventHandler_Release( handler->handler );
            free( handler );
        }
        if (button->content) IInspectable_Release( button->content );
        if (button->command) IInspectable_Release(button->command);
        if (button->command_parameter) IInspectable_Release(button->command_parameter);
        if (button->navigate_uri) IInspectable_Release(button->navigate_uri);
        if (button->dependency_inner) IInspectable_Release( button->dependency_inner );
        xaml_element_cleanup(&button->element);
        free( button );
    }
    return ref;
}
static ULONG WINAPI button_Release(IButton *iface)
{ struct button *button = impl_from_button(iface); return button->outer ? IInspectable_Release(button->outer) : release_button_inner(button); }
static HRESULT WINAPI button_GetIids( IButton *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI button_GetRuntimeClassName( IButton *iface, HSTRING *name )
{
    const WCHAR *class_name = iface && impl_from_button(iface)->is_hyperlink ? L"Windows.UI.Xaml.Controls.HyperlinkButton" : L"Windows.UI.Xaml.Controls.Button";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, wcslen(class_name), name );
}
static HRESULT WINAPI button_GetTrustLevel( IButton *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static struct button *impl_from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct button, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{
    struct button *button = impl_from_inner(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable))
    { *out = iface; IInspectable_AddRef(iface); return S_OK; }
    if (!button->is_hyperlink && IsEqualGUID(iid, &IID_IButton)) *out = &button->button;
    else if (button->is_hyperlink && IsEqualGUID(iid, &IID_IHyperlinkButton)) *out = &button->hyperlink;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &button->weak_source.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IButtonBase)) *out = &button->base;
    else if (IsEqualGUID(iid, &IID_IContentControl)) *out = &button->content_control;
    else if (IsEqualGUID(iid, &IID_IControl) || IsEqualGUID(iid, &IID_IControl2) || IsEqualGUID(iid, &IID_IControl3) ||
             IsEqualGUID(iid, &IID_IControl7) || IsEqualGUID(iid, &IID_IControlProtected))
        return button->dependency_inner ? IInspectable_QueryInterface(button->dependency_inner, iid, out) : E_NOINTERFACE;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(button->dependency_inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = button->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(button->dependency_inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = button->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &button->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &button->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &button->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &button->element.ui7;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out);
    return S_OK;
}
static ULONG WINAPI inner_addref(IInspectable *iface) { return weak_reference_strong_add_ref(&impl_from_inner(iface)->weak_source); }
static ULONG WINAPI inner_release(IInspectable *iface) { return release_button_inner(impl_from_inner(iface)); }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **out) { return button_GetIids(NULL, count, out); }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { return button_GetRuntimeClassName(NULL, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { return button_GetTrustLevel(NULL, out); }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
static const IButtonVtbl button_vtbl =
{
    button_QueryInterface, button_AddRef, button_Release, button_GetIids,
    button_GetRuntimeClassName, button_GetTrustLevel
};

DEFINE_IINSPECTABLE_( content, IContentControl, struct button, impl_from_content, content_control, &impl->button )
static HRESULT WINAPI content_get_Content( IContentControl *iface, IInspectable **value )
{
    struct button *button = impl_from_content( iface );
    if (!value) return E_POINTER;
    if ((*value = button->content)) IInspectable_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI content_put_Content( IContentControl *iface, IInspectable *value )
{
    struct button *button = impl_from_content( iface );
    IInspectable *old = button->content;
    TRACE("button %p content %p\n", button, value);
    if (TRACE_ON(xaml) && value)
    {
        IPropertyValue *property;
        if (SUCCEEDED(IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property)))
        {
            PropertyType type;
            WCHAR character;
            if (SUCCEEDED(IPropertyValue_get_Type(property, &type)) && type == PropertyType_Char16 &&
                SUCCEEDED(IPropertyValue_GetChar16(property, &character))) TRACE("character content %#x\n", character);
            IPropertyValue_Release(property);
        }
    }
    if (value) IInspectable_AddRef( value );
    button->content = value;
    xaml_element_invalidate( &button->element );
    if (old) IInspectable_Release( old );
    return S_OK;
}
static HRESULT WINAPI content_get_ContentTemplate(IContentControl *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT WINAPI content_put_ContentTemplate(IContentControl *iface, IInspectable *value) { return value ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI content_get_ContentTemplateSelector(IContentControl *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT WINAPI content_put_ContentTemplateSelector(IContentControl *iface, IInspectable *value) { return value ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI content_get_ContentTransitions(IContentControl *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT WINAPI content_put_ContentTransitions(IContentControl *iface, IInspectable *value) { return value ? E_NOTIMPL : S_OK; }
static const IContentControlVtbl content_vtbl =
{
    content_QueryInterface, content_AddRef, content_Release, content_GetIids, content_GetRuntimeClassName,
    content_GetTrustLevel, content_get_Content, content_put_Content, content_get_ContentTemplate,
    content_put_ContentTemplate, content_get_ContentTemplateSelector, content_put_ContentTemplateSelector,
    content_get_ContentTransitions, content_put_ContentTransitions
};

DEFINE_IINSPECTABLE_( base, IButtonBase, struct button, impl_from_base, base, &impl->button )
static HRESULT WINAPI base_get_ClickMode( IButtonBase *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_base( iface )->click_mode;
    return S_OK;
}
static HRESULT WINAPI base_put_ClickMode( IButtonBase *iface, INT32 value )
{
    if (value < 0 || value > 2) return E_INVALIDARG;
    if (value != 0) return E_NOTIMPL;
    impl_from_base( iface )->click_mode = value;
    return S_OK;
}
static HRESULT WINAPI base_get_IsPointerOver( IButtonBase *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI base_get_IsPressed( IButtonBase *iface, boolean *value ) { return E_NOTIMPL; }
static HRESULT WINAPI base_get_Command( IButtonBase *iface, IInspectable **value )
{
    struct button *button = impl_from_base(iface);
    if (!value) return E_POINTER;
    *value = NULL;
    if (button->element.command_binding) return xaml_binding_resolve_command(&button->element, value);
    *value = button->command; if (*value) IInspectable_AddRef(*value); return S_OK;
}
static HRESULT WINAPI base_put_Command( IButtonBase *iface, IInspectable *value )
{
    struct button *button = impl_from_base(iface);
    IXamlCommand *command;
    IInspectable *old = button->command;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IXamlCommand, (void **)&command))) return hr;
    if (value) { IXamlCommand_Release(command); IInspectable_AddRef(value); }
    button->command = value;
    if (button->element.command_binding) { IXamlBinding_Release(button->element.command_binding); button->element.command_binding = NULL; }
    if (old) IInspectable_Release(old);
    return S_OK;
}
static HRESULT WINAPI base_get_CommandParameter( IButtonBase *iface, IInspectable **value )
{ if (!value) return E_POINTER; *value = impl_from_base(iface)->command_parameter; if (*value) IInspectable_AddRef(*value); return S_OK; }
static HRESULT WINAPI base_put_CommandParameter( IButtonBase *iface, IInspectable *value )
{ struct button *button = impl_from_base(iface); IInspectable *old = button->command_parameter; if (value) IInspectable_AddRef(value); button->command_parameter = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI base_add_Click( IButtonBase *iface, IRoutedEventHandler *handler, EventRegistrationToken *token )
{
    struct button *button = impl_from_base( iface );
    struct click_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc( sizeof(*entry) ))) return E_OUTOFMEMORY;
    IRoutedEventHandler_AddRef( handler );
    entry->handler = handler;
    entry->token.value = ++button->next_token;
    *token = entry->token;
    list_add_tail( &button->handlers, &entry->entry );
    return S_OK;
}
static HRESULT WINAPI base_remove_Click( IButtonBase *iface, EventRegistrationToken token )
{
    struct click_handler *handler;
    LIST_FOR_EACH_ENTRY( handler, &impl_from_base( iface )->handlers, struct click_handler, entry )
    {
        if (handler->token.value != token.value) continue;
        list_remove( &handler->entry );
        IRoutedEventHandler_Release( handler->handler );
        free( handler );
        break;
    }
    return S_OK;
}
static const IButtonBaseVtbl base_vtbl =
{
    base_QueryInterface, base_AddRef, base_Release, base_GetIids, base_GetRuntimeClassName, base_GetTrustLevel,
    base_get_ClickMode, base_put_ClickMode, base_get_IsPointerOver, base_get_IsPressed, base_get_Command,
    base_put_Command, base_get_CommandParameter, base_put_CommandParameter, base_add_Click, base_remove_Click
};

struct button_factory { IActivationFactory activation; IButtonFactory factory; LONG ref; };
static struct button_factory *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct button_factory, activation );
}
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct button_factory *factory = impl_from_activation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) *out = &factory->activation;
    else if (IsEqualGUID( iid, &IID_IButtonFactory )) *out = &factory->factory;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_activation( iface )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_activation( iface )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return button_GetRuntimeClassName( NULL, name ); }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return button_GetTrustLevel( NULL, level ); }
static struct xaml_element *button_hit_test( struct xaml_element *element, POINT point ) { return element; }
static void button_loaded(struct xaml_element *element)
{
    struct button *button = impl_from_button((IButton *)element->owner);
    struct xaml_element *root;
    IInspectable *ui = NULL;
    xaml_framework_loaded(button->dependency_inner);
    if ((root = xaml_framework_template_root(button->dependency_inner))) { xaml_element_loaded(root); return; }
    if (button->content && SUCCEEDED(IInspectable_QueryInterface(button->content, &xaml_iid_ui_element, (void **)&ui)))
    { xaml_element_loaded(xaml_element_from_interface(ui)); IInspectable_Release(ui); }
}
static const struct xaml_element_ops button_ops = { xaml_button_measure, xaml_button_draw, button_hit_test, button_loaded };

DEFINE_IINSPECTABLE_(hyperlink, IHyperlinkButton, struct button, from_hyperlink, hyperlink, &impl->button)
static HRESULT WINAPI hyperlink_get_uri(IHyperlinkButton *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_hyperlink(iface)->navigate_uri; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI hyperlink_set_uri(IHyperlinkButton *iface, IInspectable *value)
{ struct button *button = from_hyperlink(iface); if (value) IInspectable_AddRef(value); if (button->navigate_uri) IInspectable_Release(button->navigate_uri); button->navigate_uri = value; return S_OK; }
static const IHyperlinkButtonVtbl hyperlink_vtbl = {hyperlink_QueryInterface, hyperlink_AddRef, hyperlink_Release, hyperlink_GetIids, hyperlink_GetRuntimeClassName, hyperlink_GetTrustLevel, hyperlink_get_uri, hyperlink_set_uri};

static HRESULT create_button( IInspectable *outer, IInspectable **inner, IInspectable **instance )
{
    struct button *button;
    HRESULT hr;
    if (!inner || !instance) return E_POINTER;
    *inner = *instance = NULL;
    if (!(button = calloc( 1, sizeof(*button) ))) return E_OUTOFMEMORY;
    button->inner.lpVtbl = &inner_vtbl; button->outer = outer;
    button->button.lpVtbl = &button_vtbl;
    button->hyperlink.lpVtbl = &hyperlink_vtbl;
    button->base.lpVtbl = &base_vtbl;
    button->content_control.lpVtbl = &content_vtbl;
    if (FAILED(hr = weak_reference_source_init(&button->weak_source, outer ? (IUnknown *)&button->inner : (IUnknown *)&button->button))) { free(button); return hr; }
    xaml_element_init( &button->element, (IInspectable *)&button->button, &button_ops );
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&button->button, &button->element, &button->dependency_inner, &button->framework, &button->dependency)))
    { weak_reference_strong_release(&button->weak_source); free(button); return hr; }
    list_init( &button->handlers );
    *inner = &button->inner;
    *instance = (IInspectable *)&button->button;
    IInspectable_AddRef(*instance);
    return S_OK;
}
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IInspectable *inner;
    HRESULT hr = create_button(NULL, &inner, instance);
    if (SUCCEEDED(hr)) IInspectable_Release(inner);
    return hr;
}
static const IActivationFactoryVtbl activation_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids, factory_GetRuntimeClassName,
    factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE_( composable, IButtonFactory, struct button_factory, impl_from_composable,
        factory, &impl->activation )
static HRESULT WINAPI composable_CreateInstance( IButtonFactory *iface, IInspectable *outer,
        IInspectable **inner, IInspectable **instance )
{
    HRESULT hr;
    if (!inner || !instance) return E_POINTER;
    *inner = NULL;
    *instance = NULL;
    hr = create_button(outer, inner, instance);
    return hr;
}
static const IButtonFactoryVtbl composable_vtbl =
{
    composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids,
    composable_GetRuntimeClassName, composable_GetTrustLevel, composable_CreateInstance
};
static struct button_factory button_factory = { { &activation_vtbl }, { &composable_vtbl }, 1 };
IActivationFactory *xaml_button_factory = &button_factory.activation;

static HRESULT WINAPI hyperlink_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    IInspectable *inner = NULL, *button_iface = NULL; struct button *button; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    hr = create_button(NULL, &inner, &button_iface);
    if (SUCCEEDED(hr))
    {
        button = impl_from_button((IButton *)button_iface); button->is_hyperlink = TRUE;
        hr = IInspectable_QueryInterface(button_iface, &IID_IHyperlinkButton, (void **)out);
    }
    if (button_iface) IInspectable_Release(button_iface); if (inner) IInspectable_Release(inner); return hr;
}
static HRESULT WINAPI hyperlink_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI hyperlink_factory_ref(IActivationFactory *iface) { return 2; }
static const IActivationFactoryVtbl hyperlink_factory_vtbl = {hyperlink_factory_query, hyperlink_factory_ref, hyperlink_factory_ref, factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, hyperlink_factory_activate};
static IActivationFactory hyperlink_factory = {&hyperlink_factory_vtbl};
IActivationFactory *xaml_hyperlink_button_factory = &hyperlink_factory;

struct routed_args
{
    IRoutedEventArgs iface;
    LONG ref;
    IInspectable *source;
};
static struct routed_args *impl_from_args( IRoutedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct routed_args, iface );
}
static HRESULT WINAPI args_QueryInterface( IRoutedEventArgs *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IRoutedEventArgs )) return E_NOINTERFACE;
    *out = iface;
    IRoutedEventArgs_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI args_AddRef( IRoutedEventArgs *iface ) { return InterlockedIncrement( &impl_from_args( iface )->ref ); }
static ULONG WINAPI args_Release( IRoutedEventArgs *iface )
{
    struct routed_args *args = impl_from_args( iface );
    ULONG ref = InterlockedDecrement( &args->ref );
    if (!ref) { IInspectable_Release( args->source ); free( args ); }
    return ref;
}
static HRESULT WINAPI args_GetIids( IRoutedEventArgs *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI args_GetRuntimeClassName( IRoutedEventArgs *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.RoutedEventArgs";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI args_GetTrustLevel( IRoutedEventArgs *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI args_get_OriginalSource( IRoutedEventArgs *iface, IInspectable **value )
{
    if (!value) return E_POINTER;
    *value = impl_from_args( iface )->source;
    IInspectable_AddRef( *value );
    return S_OK;
}
static const IRoutedEventArgsVtbl args_vtbl =
{
    args_QueryInterface, args_AddRef, args_Release, args_GetIids, args_GetRuntimeClassName,
    args_GetTrustLevel, args_get_OriginalSource
};

LONG xaml_button_measure( struct xaml_element *element, HDC dc, LONG width )
{
    struct button *button = impl_from_button((IButton *)element->owner);
    struct xaml_element *root = xaml_framework_template_root(button->dependency_inner);
    __x_ABI_CWine_CXaml_CXamlThickness padding = {0};
    IControl *control;
    TEXTMETRICW metrics;
    DOUBLE height = 0;
    if (root) return xaml_element_measure(root, dc, width);
    if (SUCCEEDED(IButton_QueryInterface(&button->button, &IID_IControl, (void **)&control)))
    {
        IControl_get_Padding(control, &padding);
        IControl_Release(control);
    }
    if (GetTextMetricsW(dc, &metrics)) height = metrics.tmHeight;
    height += padding.top + padding.bottom;
    return height >= INT_MAX ? INT_MAX : max(36, (LONG)(height + 0.5));
}
void xaml_button_draw( struct xaml_element *element, HDC dc, const RECT *bounds )
{
    struct button *button = impl_from_button( (IButton *)element->owner );
    struct xaml_element *root = xaml_framework_template_root(button->dependency_inner);
    IPropertyValue *property;
    IControl *control;
    IInspectable *background = NULL, *foreground = NULL, *family_object = NULL;
    ISolidColorBrush *solid = NULL;
    IFontFamily *family = NULL;
    __x_ABI_CWine_CXaml_CXamlColor color;
    __x_ABI_CWine_CXaml_CXamlFontWeight weight = {400};
    DOUBLE font_size = 14.0;
    HFONT font = NULL, previous = NULL;
    HSTRING family_name = NULL;
    __x_ABI_CWine_CXaml_CXamlThickness padding = {0};
    INT32 horizontal = 1, vertical = 1;
    UINT flags = DT_SINGLELINE | DT_NOPREFIX;
    HSTRING text = NULL;
    RECT rect = *bounds;
    const WCHAR *value;
    UINT32 length;
    if (root) { xaml_element_draw(root, dc, bounds); return; }
    DrawFrameControl( dc, &rect, DFC_BUTTON, DFCS_BUTTONPUSH );
    if (SUCCEEDED(IButton_QueryInterface(&button->button, &IID_IControl, (void **)&control)))
    {
        IControl_get_HorizontalContentAlignment(control, &horizontal);
        IControl_get_VerticalContentAlignment(control, &vertical);
        IControl_get_Padding(control, &padding);
        IControl_get_FontSize(control, &font_size);
        IControl_get_FontWeight(control, &weight);
        if (SUCCEEDED(IControl_get_FontFamily(control, &family_object)) && family_object &&
            SUCCEEDED(IInspectable_QueryInterface(family_object, &IID_IFontFamily, (void **)&family)))
        { xaml_font_family_get_face(family, &family_name); IFontFamily_Release(family); }
        if (family_object) IInspectable_Release(family_object);
        IControl_get_Foreground(control, &foreground);
        if (SUCCEEDED(IControl_get_Background(control, &background)) && background)
        { RECT interior = rect; InflateRect(&interior, -2, -2); xaml_brush_fill(background, dc, &interior); IInspectable_Release(background); }
        IControl_Release(control);
    }
    if (button->content && SUCCEEDED( IInspectable_QueryInterface( button->content, &IID_IPropertyValue, (void **)&property )))
    {
        PropertyType type;
        WCHAR character;
        if (SUCCEEDED(IPropertyValue_get_Type(property, &type)))
        {
            if (type == PropertyType_String) IPropertyValue_GetString(property, &text);
            else if (type == PropertyType_Char16 && SUCCEEDED(IPropertyValue_GetChar16(property, &character)))
                WindowsCreateString(&character, 1, &text);
        }
        IPropertyValue_Release( property );
    }
    value = WindowsGetStringRawBuffer( text, &length );
    xaml_inset_rect(&rect, padding);
    font = CreateFontW(-(INT)(font_size + 0.5), 0, 0, 0, weight.weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH,
            family_name ? WindowsGetStringRawBuffer(family_name, NULL) : L"Segoe UI");
    if (font) previous = SelectObject(dc, font);
    SetBkMode( dc, TRANSPARENT );
    if (foreground && SUCCEEDED(IInspectable_QueryInterface(foreground, &IID_ISolidColorBrush, (void **)&solid)))
    { if (SUCCEEDED(ISolidColorBrush_get_Color(solid, &color))) SetTextColor(dc, RGB(color.r, color.g, color.b)); ISolidColorBrush_Release(solid); }
    else SetTextColor( dc, RGB(0, 0, 0) );
    flags |= horizontal == 2 ? DT_RIGHT : horizontal == 1 || horizontal == 3 ? DT_CENTER : DT_LEFT;
    flags |= vertical == 2 ? DT_BOTTOM : vertical == 1 || vertical == 3 ? DT_VCENTER : DT_TOP;
    DrawTextW( dc, value, length, &rect, flags );
    if (previous) SelectObject(dc, previous);
    if (font) DeleteObject(font);
    if (foreground) IInspectable_Release(foreground);
    WindowsDeleteString(family_name);
    WindowsDeleteString( text );
}
static HRESULT execute_button_command(struct button *button)
{
    IInspectable *object = NULL;
    IXamlCommand *command = NULL;
    boolean can_execute = FALSE;
    HRESULT hr = base_get_Command(&button->base, &object);
    if (SUCCEEDED(hr) && object) hr = IInspectable_QueryInterface(object, &IID_IXamlCommand, (void **)&command);
    if (SUCCEEDED(hr) && command) hr = IXamlCommand_CanExecute(command, button->command_parameter, &can_execute);
    if (SUCCEEDED(hr) && command && can_execute) hr = IXamlCommand_Execute(command, button->command_parameter);
    TRACE("button %p command %p parameter %p can execute %u result %#lx\n",
            button, command, button->command_parameter, can_execute, hr);
    if (command) IXamlCommand_Release(command);
    if (object) IInspectable_Release(object);
    return hr;
}
HRESULT xaml_button_click( struct xaml_element *element )
{
    struct button *button;
    IRoutedEventHandler **handlers;
    struct click_handler *handler;
    struct routed_args *args;
    UINT32 count = 0, i = 0;
    HRESULT hr = S_OK;
    if (!element || element->ops != &button_ops) return S_FALSE;
    button = impl_from_button( (IButton *)element->owner );
    LIST_FOR_EACH_ENTRY( handler, &button->handlers, struct click_handler, entry ) ++count;
    if (!count) return execute_button_command(button);
    if (!(handlers = calloc( count, sizeof(*handlers) ))) return E_OUTOFMEMORY;
    if (!(args = calloc( 1, sizeof(*args) ))) { free( handlers ); return E_OUTOFMEMORY; }
    args->iface.lpVtbl = &args_vtbl;
    args->source = (IInspectable *)&button->button;
    args->ref = 1;
    IInspectable_AddRef( args->source );
    LIST_FOR_EACH_ENTRY( handler, &button->handlers, struct click_handler, entry )
    {
        handlers[i] = handler->handler;
        IRoutedEventHandler_AddRef( handlers[i] );
        ++i;
    }
    for (i = 0; i < count; ++i)
    {
        HRESULT result = IRoutedEventHandler_Invoke( handlers[i], args->source, (IInspectable *)&args->iface );
        if (FAILED( result ) && SUCCEEDED( hr )) hr = result;
        IRoutedEventHandler_Release( handlers[i] );
    }
    IRoutedEventArgs_Release( &args->iface );
    free( handlers );
    if (SUCCEEDED(hr)) hr = execute_button_command(button);
    return hr;
}
