/* Windows.UI.Xaml.Controls.StackPanel.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

struct element_vector
{
    IElementVector vector;
    LONG ref;
    struct xaml_element *parent;
    IInspectable **items;
    UINT32 count, capacity;
};

static HRESULT create_element_vector( struct xaml_element *parent, struct element_vector **out );
static void detach_element_vector( struct element_vector *vector );

struct stack_panel
{
    IStackPanel stack;
    struct xaml_element element;
    IPanel panel;
    LONG ref;
    INT32 orientation;
    boolean regular_snap_points;
    struct element_vector *children;
    IInspectable *framework_inner, *framework, *dependency, *background;
};
static struct stack_panel *impl_from_stack( IStackPanel *iface )
{
    return CONTAINING_RECORD( iface, struct stack_panel, stack );
}
static HRESULT WINAPI stack_QueryInterface( IStackPanel *iface, REFIID iid, void **out )
{
    struct stack_panel *panel = impl_from_stack( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IStackPanel )) *out = &panel->stack;
    else if (IsEqualGUID( iid, &IID_IPanel )) *out = &panel->panel;
    else if (IsEqualGUID( iid, &IID_IFrameworkElement )) *out = panel->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2) || (IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(panel->framework_inner, iid, out);
    else if (IsEqualGUID( iid, &xaml_iid_dependency_object )) *out = panel->dependency;
    else if (IsEqualGUID( iid, &xaml_iid_ui_element )) *out = &panel->element.ui;
    else if (IsEqualGUID( iid, &xaml_iid_ui_element4 )) *out = &panel->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &panel->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &panel->element.ui7;
    else return E_NOINTERFACE;
    IStackPanel_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI stack_AddRef( IStackPanel *iface ) { return InterlockedIncrement( &impl_from_stack( iface )->ref ); }
static ULONG WINAPI stack_Release( IStackPanel *iface )
{
    struct stack_panel *panel = impl_from_stack( iface );
    ULONG ref = InterlockedDecrement( &panel->ref );
    if (!ref)
    {
        detach_element_vector( panel->children );
        IElementVector_Release( &panel->children->vector );
        if (panel->background) IInspectable_Release(panel->background);
        if (panel->framework_inner) IInspectable_Release(panel->framework_inner);
        xaml_element_cleanup(&panel->element);
        free( panel );
    }
    return ref;
}
static HRESULT WINAPI stack_GetIids( IStackPanel *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI stack_GetRuntimeClassName( IStackPanel *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Controls.StackPanel";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI stack_GetTrustLevel( IStackPanel *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI stack_get_AreScrollSnapPointsRegular( IStackPanel *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_stack( iface )->regular_snap_points;
    return S_OK;
}
static HRESULT WINAPI stack_put_AreScrollSnapPointsRegular( IStackPanel *iface, boolean value )
{
    if (value) return E_NOTIMPL;
    impl_from_stack( iface )->regular_snap_points = value;
    return S_OK;
}
static HRESULT WINAPI stack_get_Orientation( IStackPanel *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_stack( iface )->orientation;
    return S_OK;
}
static HRESULT WINAPI stack_put_Orientation( IStackPanel *iface, INT32 value )
{
    if (value != 0 && value != 1) return E_INVALIDARG;
    impl_from_stack( iface )->orientation = value;
    xaml_element_invalidate( &impl_from_stack( iface )->element );
    return S_OK;
}
static const IStackPanelVtbl stack_vtbl =
{
    stack_QueryInterface, stack_AddRef, stack_Release, stack_GetIids, stack_GetRuntimeClassName,
    stack_GetTrustLevel, stack_get_AreScrollSnapPointsRegular, stack_put_AreScrollSnapPointsRegular,
    stack_get_Orientation, stack_put_Orientation
};

DEFINE_IINSPECTABLE_( panel, IPanel, struct stack_panel, impl_from_panel, panel, &impl->stack )
static HRESULT WINAPI panel_get_Children( IPanel *iface, IInspectable **value )
{
    struct element_vector *vector = impl_from_panel( iface )->children;
    if (!value) return E_POINTER;
    IElementVector_AddRef( &vector->vector );
    *value = (IInspectable *)&vector->vector;
    return S_OK;
}
static HRESULT WINAPI panel_get_Background( IPanel *iface, IInspectable **value )
{ if (!value) return E_POINTER; *value = impl_from_panel(iface)->background; if (*value) IInspectable_AddRef(*value); return S_OK; }
static HRESULT WINAPI panel_put_Background( IPanel *iface, IInspectable *value )
{ struct stack_panel *panel = impl_from_panel(iface); IInspectable *old = panel->background; if (value) IInspectable_AddRef(value); panel->background = value; if (old) IInspectable_Release(old); xaml_element_invalidate(&panel->element); return S_OK; }
static HRESULT WINAPI panel_get_IsItemsHost( IPanel *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}
static HRESULT WINAPI panel_get_ChildrenTransitions( IPanel *iface, IInspectable **value ) { return E_NOTIMPL; }
static HRESULT WINAPI panel_put_ChildrenTransitions( IPanel *iface, IInspectable *value ) { return E_NOTIMPL; }
static const IPanelVtbl panel_vtbl =
{
    panel_QueryInterface, panel_AddRef, panel_Release, panel_GetIids, panel_GetRuntimeClassName,
    panel_GetTrustLevel, panel_get_Children, panel_get_Background, panel_put_Background,
    panel_get_IsItemsHost, panel_get_ChildrenTransitions, panel_put_ChildrenTransitions
};

struct stack_panel_factory
{
    IActivationFactory activation;
    IStackPanelFactory factory;
    LONG ref;
};
static struct stack_panel_factory *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct stack_panel_factory, activation );
}
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct stack_panel_factory *factory = impl_from_activation( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &factory->activation;
    else if (IsEqualGUID( iid, &IID_IStackPanelFactory )) *out = &factory->factory;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_activation( iface )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_activation( iface )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return stack_GetRuntimeClassName( NULL, name ); }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return stack_GetTrustLevel( NULL, level ); }
static void panel_loaded(struct xaml_element *element)
{
    struct stack_panel *panel = impl_from_stack((IStackPanel *)element->owner);
    xaml_framework_loaded(panel->framework_inner);
    xaml_element_vector_loaded(&panel->children->vector);
}
static const struct xaml_element_ops panel_ops = { xaml_panel_measure, xaml_panel_draw, xaml_panel_hit_test, panel_loaded };

static HRESULT create_stack_panel( IInspectable **instance )
{
    struct stack_panel *panel;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(panel = calloc( 1, sizeof(*panel) ))) return E_OUTOFMEMORY;
    panel->stack.lpVtbl = &stack_vtbl;
    panel->panel.lpVtbl = &panel_vtbl;
    panel->ref = 1;
    xaml_element_init( &panel->element, (IInspectable *)&panel->stack, &panel_ops );
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&panel->stack, &panel->element, &panel->framework_inner, &panel->framework, &panel->dependency)))
    { free(panel); return hr; }
    panel->orientation = 1; /* Vertical */
    if (FAILED( create_element_vector( &panel->element, &panel->children ) ))
    {
        IInspectable_Release(panel->framework_inner);
        free( panel );
        return E_OUTOFMEMORY;
    }
    *instance = (IInspectable *)&panel->stack;
    return S_OK;
}
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    return create_stack_panel( instance );
}
static const IActivationFactoryVtbl activation_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids, factory_GetRuntimeClassName,
    factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE_( composable, IStackPanelFactory, struct stack_panel_factory, impl_from_composable,
        factory, &impl->activation )
static HRESULT WINAPI composable_CreateInstance( IStackPanelFactory *iface, IInspectable *outer,
        IInspectable **inner, IInspectable **instance )
{
    HRESULT hr;
    if (!inner || !instance) return E_POINTER;
    *inner = NULL;
    *instance = NULL;
    if (outer) return E_NOTIMPL;
    if (SUCCEEDED( hr = create_stack_panel( instance )))
    {
        *inner = *instance;
        IInspectable_AddRef( *inner );
    }
    return hr;
}
static const IStackPanelFactoryVtbl composable_vtbl =
{
    composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids,
    composable_GetRuntimeClassName, composable_GetTrustLevel, composable_CreateInstance
};
static struct stack_panel_factory stack_factory = { { &activation_vtbl }, { &composable_vtbl }, 1 };
IActivationFactory *xaml_stack_panel_factory = &stack_factory.activation;

static struct element_vector *impl_from_vector( IElementVector *iface )
{
    return CONTAINING_RECORD( iface, struct element_vector, vector );
}
static HRESULT WINAPI vector_QueryInterface( IElementVector *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IElementVector )) return E_NOINTERFACE;
    *out = iface;
    IElementVector_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI vector_AddRef( IElementVector *iface ) { return InterlockedIncrement( &impl_from_vector( iface )->ref ); }
static void vector_clear( struct element_vector *vector )
{
    IInspectable **items = vector->items;
    UINT32 i, count = vector->count;
    vector->items = NULL;
    vector->count = vector->capacity = 0;
    for (i = 0; i < count; ++i)
    {
        struct xaml_element *element = xaml_element_from_interface( items[i] );
        if (element && element->parent == vector->parent) element->parent = NULL;
    }
    if (vector->parent) xaml_element_invalidate( vector->parent );
    for (i = 0; i < count; ++i) IInspectable_Release( items[i] );
    free( items );
}
static ULONG WINAPI vector_Release( IElementVector *iface )
{
    struct element_vector *vector = impl_from_vector( iface );
    ULONG ref = InterlockedDecrement( &vector->ref );
    if (!ref)
    {
        vector_clear( vector );
        free( vector->items );
        free( vector );
    }
    return ref;
}
static HRESULT WINAPI vector_GetIids( IElementVector *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI vector_GetRuntimeClassName( IElementVector *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Controls.UIElementCollection";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI vector_GetTrustLevel( IElementVector *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI vector_GetAt( IElementVector *iface, UINT32 index, IInspectable **value )
{
    struct element_vector *vector = impl_from_vector( iface );
    if (!value) return E_POINTER;
    *value = NULL;
    if (index >= vector->count) return E_BOUNDS;
    *value = vector->items[index];
    IInspectable_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI vector_get_Size( IElementVector *iface, UINT32 *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_vector( iface )->count;
    return S_OK;
}
static HRESULT WINAPI vector_GetView( IElementVector *iface, IInspectable **value ) { return E_NOTIMPL; }
static HRESULT WINAPI vector_IndexOf( IElementVector *iface, IInspectable *value, UINT32 *index, boolean *found )
{
    struct element_vector *vector = impl_from_vector( iface );
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < vector->count; ++i)
    {
        if (vector->items[i] != value) continue;
        *index = i;
        *found = TRUE;
        break;
    }
    return S_OK;
}
static HRESULT vector_validate_child( struct element_vector *vector, IInspectable *value )
{
    struct xaml_element *element = xaml_element_from_interface( value ), *parent;
    if (!element) return E_INVALIDARG;
    if (element->parent || element->hwnd) return E_INVALIDARG;
    for (parent = vector->parent; parent; parent = parent->parent)
        if (parent == element) return E_INVALIDARG;
    return S_OK;
}
static HRESULT WINAPI vector_InsertAt( IElementVector *iface, UINT32 index, IInspectable *value )
{
    struct element_vector *vector = impl_from_vector( iface );
    struct xaml_element *element;
    IInspectable **items;
    UINT32 capacity;
    HRESULT hr;
    if (index > vector->count) return E_BOUNDS;
    if (FAILED( hr = vector_validate_child( vector, value ))) return hr;
    if (vector->count == vector->capacity)
    {
        if (vector->capacity > UINT32_MAX / 2) return E_OUTOFMEMORY;
        capacity = vector->capacity ? vector->capacity * 2 : 4;
        if (!(items = realloc( vector->items, (size_t)capacity * sizeof(*items) ))) return E_OUTOFMEMORY;
        vector->items = items;
        vector->capacity = capacity;
    }
    memmove( vector->items + index + 1, vector->items + index, (vector->count - index) * sizeof(*items) );
    IInspectable_AddRef( value );
    vector->items[index] = value;
    ++vector->count;
    element = xaml_element_from_interface( value );
    element->parent = vector->parent;
    if (vector->parent) xaml_element_invalidate( vector->parent );
    return S_OK;
}
static HRESULT WINAPI vector_SetAt( IElementVector *iface, UINT32 index, IInspectable *value )
{
    struct element_vector *vector = impl_from_vector( iface );
    struct xaml_element *element, *old;
    IInspectable *old_value;
    HRESULT hr;
    if (index >= vector->count) return E_BOUNDS;
    if (vector->items[index] == value) return S_OK;
    if (FAILED( hr = vector_validate_child( vector, value ))) return hr;
    old_value = vector->items[index];
    old = xaml_element_from_interface( old_value );
    IInspectable_AddRef( value );
    vector->items[index] = value;
    if (old && old->parent == vector->parent) old->parent = NULL;
    element = xaml_element_from_interface( value );
    element->parent = vector->parent;
    if (vector->parent) xaml_element_invalidate( vector->parent );
    IInspectable_Release( old_value );
    return S_OK;
}
static HRESULT WINAPI vector_RemoveAt( IElementVector *iface, UINT32 index )
{
    struct element_vector *vector = impl_from_vector( iface );
    struct xaml_element *element;
    IInspectable *old_value;
    if (index >= vector->count) return E_BOUNDS;
    old_value = vector->items[index];
    element = xaml_element_from_interface( old_value );
    if (element && element->parent == vector->parent) element->parent = NULL;
    --vector->count;
    memmove( vector->items + index, vector->items + index + 1, (vector->count - index) * sizeof(*vector->items) );
    if (vector->parent) xaml_element_invalidate( vector->parent );
    IInspectable_Release( old_value );
    return S_OK;
}
static HRESULT WINAPI vector_Append( IElementVector *iface, IInspectable *value )
{
    return vector_InsertAt( iface, impl_from_vector( iface )->count, value );
}
static HRESULT WINAPI vector_RemoveAtEnd( IElementVector *iface )
{
    struct element_vector *vector = impl_from_vector( iface );
    if (!vector->count) return E_BOUNDS;
    return vector_RemoveAt( iface, vector->count - 1 );
}
static HRESULT WINAPI vector_Clear( IElementVector *iface )
{
    vector_clear( impl_from_vector( iface ) );
    return S_OK;
}
static HRESULT WINAPI vector_GetMany( IElementVector *iface, UINT32 start, UINT32 capacity, IInspectable **items, UINT32 *actual )
{
    struct element_vector *vector = impl_from_vector( iface );
    UINT32 i, count;
    if (!actual || (capacity && !items)) return E_POINTER;
    *actual = 0;
    if (start > vector->count) return E_BOUNDS;
    count = min( capacity, vector->count - start );
    for (i = 0; i < count; ++i)
    {
        items[i] = vector->items[start + i];
        IInspectable_AddRef( items[i] );
    }
    *actual = count;
    return S_OK;
}
static HRESULT WINAPI vector_ReplaceAll( IElementVector *iface, UINT32 count, IInspectable **items ) { return E_NOTIMPL; }
static const IElementVectorVtbl vector_vtbl =
{
    vector_QueryInterface, vector_AddRef, vector_Release, vector_GetIids, vector_GetRuntimeClassName,
    vector_GetTrustLevel, vector_GetAt, vector_get_Size, vector_GetView, vector_IndexOf, vector_SetAt,
    vector_InsertAt, vector_RemoveAt, vector_Append, vector_RemoveAtEnd, vector_Clear, vector_GetMany,
    vector_ReplaceAll
};
static HRESULT create_element_vector( struct xaml_element *parent, struct element_vector **out )
{
    struct element_vector *vector;
    if (!(vector = calloc( 1, sizeof(*vector) ))) return E_OUTOFMEMORY;
    vector->vector.lpVtbl = &vector_vtbl;
    vector->parent = parent;
    vector->ref = 1;
    *out = vector;
    return S_OK;
}
static void detach_element_vector( struct element_vector *vector )
{
    UINT32 i;
    for (i = 0; i < vector->count; ++i)
    {
        struct xaml_element *element = xaml_element_from_interface( vector->items[i] );
        if (element && element->parent == vector->parent) element->parent = NULL;
    }
    vector->parent = NULL;
}
HRESULT xaml_element_vector_create(struct xaml_element *parent, IElementVector **out)
{
    struct element_vector *vector;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (SUCCEEDED(hr = create_element_vector(parent, &vector))) *out = &vector->vector;
    return hr;
}
void xaml_element_vector_detach(IElementVector *vector) { detach_element_vector(impl_from_vector(vector)); }
void xaml_element_vector_loaded(IElementVector *vector)
{
    IInspectable **items = NULL; UINT32 count, actual = 0, i;
    if (FAILED(IElementVector_get_Size(vector, &count)) || !count || !(items = calloc(count, sizeof(*items)))) return;
    if (SUCCEEDED(IElementVector_GetMany(vector, 0, count, items, &actual)))
        for (i = 0; i < actual; ++i) { xaml_element_loaded(xaml_element_from_interface(items[i])); IInspectable_Release(items[i]); }
    free(items);
}

LONG xaml_panel_measure( struct xaml_element *element, HDC dc, LONG width )
{
    struct stack_panel *panel = impl_from_stack( (IStackPanel *)element->owner );
    LONG height = 0, child_height;
    UINT32 i;
    for (i = 0; i < panel->children->count; ++i)
    {
        struct xaml_element *child = xaml_element_from_interface( panel->children->items[i] );
        if (!child) continue;
        child_height = xaml_element_measure( child, dc, width );
        if (panel->orientation == 0) height = max(height, child_height);
        else height += child_height;
    }
    return height;
}
LONG xaml_panel_measure_width( struct xaml_element *element, HDC dc, LONG width )
{
    struct stack_panel *panel = impl_from_stack( (IStackPanel *)element->owner );
    LONG measured = 0;
    UINT32 i;
    for (i = 0; i < panel->children->count; ++i)
    {
        struct xaml_element *child = xaml_element_from_interface(panel->children->items[i]);
        LONG child_width;
        if (!child) continue;
        child_width = xaml_element_measure_width(child, dc, max(0, width - (panel->orientation == 0 ? measured : 0)));
        if (panel->orientation == 0) measured += child_width;
        else measured = max(measured, child_width);
    }
    return measured;
}
void xaml_panel_draw( struct xaml_element *element, HDC dc, const RECT *bounds )
{
    struct stack_panel *panel = impl_from_stack( (IStackPanel *)element->owner );
    RECT child_bounds = *bounds;
    UINT32 i;
    LONG width = bounds->right - bounds->left;
    if (panel->background) xaml_brush_fill(panel->background, dc, bounds);
    for (i = 0; i < panel->children->count; ++i)
    {
        struct xaml_element *child = xaml_element_from_interface( panel->children->items[i] );
        if (!child) continue;
        if (panel->orientation == 0)
            child_bounds.right = min(bounds->right, child_bounds.left + xaml_element_measure_width(child, dc, max(0, bounds->right - child_bounds.left)));
        else
            child_bounds.bottom = min( bounds->bottom,
                    child_bounds.top + xaml_element_measure( child, dc, width ) );
        xaml_element_draw( child, dc, &child_bounds );
        if (panel->orientation == 0) child_bounds.left = child_bounds.right;
        else child_bounds.top = child_bounds.bottom;
    }
}
struct xaml_element *xaml_panel_hit_test( struct xaml_element *element, POINT point )
{
    struct stack_panel *panel = impl_from_stack( (IStackPanel *)element->owner );
    UINT32 i = panel->children->count;
    while (i--)
    {
        struct xaml_element *child = xaml_element_from_interface( panel->children->items[i] ), *hit;
        if (child && (hit = xaml_element_hit_test( child, point ))) return hit;
    }
    return panel->background ? element : NULL;
}
