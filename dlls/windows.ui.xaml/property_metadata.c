/* Windows.UI.Xaml.PropertyMetadata
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */
#include "private.h"
#include "initguid.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct metadata
{
    IPropertyMetadata iface;
    LONG ref;
    IInspectable *value;
    ICreateDefaultValueCallback *create;
    IPropertyChangedCallback *changed;
};
static struct metadata *metadata_from_iface(IPropertyMetadata *iface)
{
    return CONTAINING_RECORD(iface, struct metadata, iface);
}
static HRESULT WINAPI metadata_query(IPropertyMetadata *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IPropertyMetadata)) return E_NOINTERFACE;
    *out = iface;
    IPropertyMetadata_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI metadata_addref(IPropertyMetadata *iface)
{
    return InterlockedIncrement(&metadata_from_iface(iface)->ref);
}
static ULONG WINAPI metadata_release(IPropertyMetadata *iface)
{
    struct metadata *object = metadata_from_iface(iface);
    ULONG ref = InterlockedDecrement(&object->ref);
    if (!ref)
    {
        if (object->value) IInspectable_Release(object->value);
        if (object->create) ICreateDefaultValueCallback_Release(object->create);
        if (object->changed) IPropertyChangedCallback_Release(object->changed);
        free(object);
    }
    return ref;
}
static HRESULT WINAPI metadata_iids(IPropertyMetadata *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI metadata_name(IPropertyMetadata *iface, HSTRING *name)
{
    if (!name) return E_POINTER;
    return WindowsCreateString(L"Windows.UI.Xaml.PropertyMetadata", 32, name);
}
static HRESULT WINAPI metadata_trust(IPropertyMetadata *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI metadata_value(IPropertyMetadata *iface, IInspectable **value)
{
    if (!value) return E_POINTER;
    *value = metadata_from_iface(iface)->value;
    if (*value) IInspectable_AddRef(*value);
    return S_OK;
}
static HRESULT WINAPI metadata_create_callback(IPropertyMetadata *iface, ICreateDefaultValueCallback **value)
{
    if (!value) return E_POINTER;
    *value = metadata_from_iface(iface)->create;
    if (*value) ICreateDefaultValueCallback_AddRef(*value);
    return S_OK;
}
static const IPropertyMetadataVtbl metadata_vtbl = {metadata_query, metadata_addref, metadata_release,
    metadata_iids, metadata_name, metadata_trust, metadata_value, metadata_create_callback};

HRESULT xaml_property_metadata_notify(IPropertyMetadata *iface, IDependencyObject *sender,
                                      IDependencyPropertyChangedEventArgs *event)
{
    struct metadata *metadata;
    if (!iface || iface->lpVtbl != &metadata_vtbl) return E_NOTIMPL;
    metadata = metadata_from_iface(iface);
    return metadata->changed ? IPropertyChangedCallback_Invoke(metadata->changed, sender, event) : S_OK;
}

HRESULT xaml_create_property_metadata(IInspectable *value, ICreateDefaultValueCallback *create,
                               IPropertyChangedCallback *changed, IPropertyMetadata **out)
{
    struct metadata *object;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(object = calloc(1, sizeof(*object)))) return E_OUTOFMEMORY;
    object->iface.lpVtbl = &metadata_vtbl;
    object->ref = 1;
    object->value = value; if (value) IInspectable_AddRef(value);
    object->create = create; if (create) ICreateDefaultValueCallback_AddRef(create);
    object->changed = changed; if (changed) IPropertyChangedCallback_AddRef(changed);
    *out = &object->iface;
    return S_OK;
}
struct metadata_factory
{
    IActivationFactory activation;
    IPropertyMetadataStatics statics;
    IPropertyMetadataFactory composable;
    LONG ref;
};
static struct metadata_factory *from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct metadata_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct metadata_factory *factory = from_activation(iface);
    TRACE("iid %s out %p\n", debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IPropertyMetadataStatics)) *out = &factory->statics;
    else if (IsEqualGUID(iid, &IID_IPropertyMetadataFactory)) *out = &factory->composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(L"Windows.UI.Xaml.PropertyMetadata", 32, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IPropertyMetadataStatics, struct metadata_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI statics_default(IPropertyMetadataStatics *iface, IInspectable *value, IPropertyMetadata **out)
{ TRACE("value %p out %p\n", value, out); return xaml_create_property_metadata(value, NULL, NULL, out); }
static HRESULT WINAPI statics_changed(IPropertyMetadataStatics *iface, IInspectable *value,
                                      IPropertyChangedCallback *changed, IPropertyMetadata **out)
{ return xaml_create_property_metadata(value, NULL, changed, out); }
static HRESULT WINAPI statics_factory(IPropertyMetadataStatics *iface, ICreateDefaultValueCallback *create, IPropertyMetadata **out)
{ return xaml_create_property_metadata(NULL, create, NULL, out); }
static HRESULT WINAPI statics_factory_changed(IPropertyMetadataStatics *iface, ICreateDefaultValueCallback *create,
                                              IPropertyChangedCallback *changed, IPropertyMetadata **out)
{ return xaml_create_property_metadata(NULL, create, changed, out); }
static const IPropertyMetadataStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_default, statics_changed, statics_factory, statics_factory_changed};
DEFINE_IINSPECTABLE_(composable, IPropertyMetadataFactory, struct metadata_factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_default(IPropertyMetadataFactory *iface, IInspectable *value, IInspectable *outer,
                                         IInspectable **inner, IPropertyMetadata **out)
{
    HRESULT hr;
    TRACE("value %p outer %p inner %p out %p\n", value, outer, inner, out);
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer) return E_NOTIMPL;
    hr = xaml_create_property_metadata(value, NULL, NULL, out);
    if (SUCCEEDED(hr) && inner) { *inner = (IInspectable *)*out; IInspectable_AddRef(*inner); }
    return hr;
}
static HRESULT WINAPI composable_changed(IPropertyMetadataFactory *iface, IInspectable *value,
                                         IPropertyChangedCallback *changed, IInspectable *outer,
                                         IInspectable **inner, IPropertyMetadata **out)
{
    HRESULT hr;
    TRACE("value %p changed %p outer %p inner %p out %p\n", value, changed, outer, inner, out);
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer) return E_NOTIMPL;
    hr = xaml_create_property_metadata(value, NULL, changed, out);
    if (SUCCEEDED(hr) && inner) { *inner = (IInspectable *)*out; IInspectable_AddRef(*inner); }
    return hr;
}
static const IPropertyMetadataFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release,
    composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_default, composable_changed};
static struct metadata_factory factory = {{&activation_vtbl}, {&statics_vtbl}, {&composable_vtbl}, 1};
IActivationFactory *xaml_property_metadata_factory = &factory.activation;
