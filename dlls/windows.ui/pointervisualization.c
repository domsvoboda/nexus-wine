/* Windows.UI.Input.PointerVisualizationSettings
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

struct visualization
{
    IPointerVisualizationSettings iface;
    LONG ref;
    LONG contact, barrel;
};
static struct visualization *impl_from_settings( IPointerVisualizationSettings *iface )
{
    return CONTAINING_RECORD( iface, struct visualization, iface );
}
static HRESULT WINAPI settings_QueryInterface( IPointerVisualizationSettings *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_IPointerVisualizationSettings )) return E_NOINTERFACE;
    *out = iface;
    IPointerVisualizationSettings_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI settings_AddRef( IPointerVisualizationSettings *iface ) { return InterlockedIncrement( &impl_from_settings( iface )->ref ); }
static ULONG WINAPI settings_Release( IPointerVisualizationSettings *iface )
{
    struct visualization *settings = impl_from_settings( iface );
    ULONG ref = InterlockedDecrement( &settings->ref );
    if (!ref) free( settings );
    return ref;
}
static HRESULT WINAPI settings_GetIids( IPointerVisualizationSettings *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI settings_GetRuntimeClassName( IPointerVisualizationSettings *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI settings_GetTrustLevel( IPointerVisualizationSettings *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI settings_put_contact( IPointerVisualizationSettings *iface, boolean value ) { InterlockedExchange(&impl_from_settings(iface)->contact, !!value); return S_OK; }
static HRESULT WINAPI settings_get_contact( IPointerVisualizationSettings *iface, boolean *value ) { if (!value) return E_POINTER; *value = !!InterlockedCompareExchange(&impl_from_settings(iface)->contact, 0, 0); return S_OK; }
static HRESULT WINAPI settings_put_barrel( IPointerVisualizationSettings *iface, boolean value ) { InterlockedExchange(&impl_from_settings(iface)->barrel, !!value); return S_OK; }
static HRESULT WINAPI settings_get_barrel( IPointerVisualizationSettings *iface, boolean *value ) { if (!value) return E_POINTER; *value = !!InterlockedCompareExchange(&impl_from_settings(iface)->barrel, 0, 0); return S_OK; }
static const IPointerVisualizationSettingsVtbl settings_vtbl =
{
    settings_QueryInterface, settings_AddRef, settings_Release, settings_GetIids,
    settings_GetRuntimeClassName, settings_GetTrustLevel, settings_put_contact, settings_get_contact,
    settings_put_barrel, settings_get_barrel
};
HRESULT pointer_visualization_create( IPointerVisualizationSettings **out )
{
    struct visualization *settings;
    if (!(settings = calloc( 1, sizeof(*settings) ))) return E_OUTOFMEMORY;
    settings->iface.lpVtbl = &settings_vtbl;
    settings->ref = 1;
    settings->contact = settings->barrel = TRUE;
    *out = &settings->iface;
    return S_OK;
}
struct visualization_factory { IActivationFactory activation; IPointerVisualizationSettingsStatics statics; LONG ref; };
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct visualization_factory *factory = CONTAINING_RECORD( iface, struct visualization_factory, activation );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IPointerVisualizationSettingsStatics )) *out = &factory->statics;
    if (!*out) return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &CONTAINING_RECORD( iface, struct visualization_factory, activation )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &CONTAINING_RECORD( iface, struct visualization_factory, activation )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
DEFINE_IINSPECTABLE_( statics, IPointerVisualizationSettingsStatics, struct visualization_factory, impl_from_statics, statics, &impl->activation )
static HRESULT WINAPI statics_GetForCurrentView( IPointerVisualizationSettingsStatics *iface, IPointerVisualizationSettings **out )
{
    return core_window_get_pointer_visualization( out );
}
static const IPointerVisualizationSettingsStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetForCurrentView};
static struct visualization_factory factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *pointer_visualization_factory = &factory.activation;
