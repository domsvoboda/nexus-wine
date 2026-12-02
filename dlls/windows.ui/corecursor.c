/* Windows.UI.Core.CoreCursor
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 * This library is distributed WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 */
#include "private.h"
#include <stdlib.h>

struct core_cursor
{
    ICoreCursor iface;
    LONG ref;
    CoreCursorType type;
    UINT32 id;
};

static struct core_cursor *impl_from_cursor( ICoreCursor *iface )
{
    return CONTAINING_RECORD( iface, struct core_cursor, iface );
}
static HRESULT WINAPI cursor_QueryInterface( ICoreCursor *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_ICoreCursor )) return E_NOINTERFACE;
    *out = iface;
    ICoreCursor_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI cursor_AddRef( ICoreCursor *iface ) { return InterlockedIncrement( &impl_from_cursor( iface )->ref ); }
static ULONG WINAPI cursor_Release( ICoreCursor *iface )
{
    struct core_cursor *cursor = impl_from_cursor( iface );
    ULONG ref = InterlockedDecrement( &cursor->ref );
    if (!ref) free( cursor );
    return ref;
}
static HRESULT WINAPI cursor_GetIids( ICoreCursor *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI cursor_GetRuntimeClassName( ICoreCursor *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Core.CoreCursor";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, name );
}
static HRESULT WINAPI cursor_GetTrustLevel( ICoreCursor *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI cursor_get_Id( ICoreCursor *iface, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = impl_from_cursor( iface )->id;
    return S_OK;
}
static HRESULT WINAPI cursor_get_Type( ICoreCursor *iface, CoreCursorType *type )
{
    if (!type) return E_POINTER;
    *type = impl_from_cursor( iface )->type;
    return S_OK;
}
static const ICoreCursorVtbl cursor_vtbl =
{
    cursor_QueryInterface, cursor_AddRef, cursor_Release, cursor_GetIids,
    cursor_GetRuntimeClassName, cursor_GetTrustLevel, cursor_get_Id, cursor_get_Type
};

struct cursor_factory
{
    IActivationFactory activation;
    ICoreCursorFactory cursor;
    LONG ref;
};
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct cursor_factory *factory = CONTAINING_RECORD( iface, struct cursor_factory, activation );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) *out = iface;
    else if (IsEqualGUID( iid, &IID_ICoreCursorFactory )) *out = &factory->cursor;
    if (!*out) return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &CONTAINING_RECORD( iface, struct cursor_factory, activation )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &CONTAINING_RECORD( iface, struct cursor_factory, activation )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE_( cursor_factory, ICoreCursorFactory, struct cursor_factory, impl_from_cursor_factory, cursor, &impl->activation )
HRESULT core_cursor_create( CoreCursorType type, UINT32 id, ICoreCursor **out )
{
    struct core_cursor *cursor;
    if (!out) return E_POINTER;
    *out = NULL;
    if (type < CoreCursorType_Arrow || type > CoreCursorType_Person) return E_INVALIDARG;
    if (!(cursor = malloc( sizeof(*cursor) ))) return E_OUTOFMEMORY;
    cursor->iface.lpVtbl = &cursor_vtbl;
    cursor->ref = 1;
    cursor->type = type;
    cursor->id = id;
    *out = &cursor->iface;
    return S_OK;
}
static HRESULT WINAPI cursor_factory_CreateCursor( ICoreCursorFactory *iface, CoreCursorType type, UINT32 id, ICoreCursor **out )
{
    return core_cursor_create( type, id, out );
}
static const ICoreCursorFactoryVtbl cursor_factory_vtbl =
{
    cursor_factory_QueryInterface, cursor_factory_AddRef, cursor_factory_Release, cursor_factory_GetIids,
    cursor_factory_GetRuntimeClassName, cursor_factory_GetTrustLevel, cursor_factory_CreateCursor
};
static struct cursor_factory factory = {{&factory_vtbl}, {&cursor_factory_vtbl}, 1};
IActivationFactory *core_cursor_factory = &factory.activation;
