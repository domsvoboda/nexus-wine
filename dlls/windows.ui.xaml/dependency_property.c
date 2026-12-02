/* Windows.UI.Xaml.DependencyProperty registration.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#define WIDL_using_Windows_UI_Xaml_Interop
#include "windows.ui.xaml.h"
HRESULT xaml_create_property_metadata(IInspectable *, ICreateDefaultValueCallback *, IPropertyChangedCallback *, IPropertyMetadata **);

struct dependency_property
{
    IDependencyProperty iface;
    LONG ref;
    HSTRING name;
    TypeName type, owner;
    IPropertyMetadata *metadata;
};
static struct dependency_property *property_from_iface(IDependencyProperty *iface)
{ return CONTAINING_RECORD(iface, struct dependency_property, iface); }
static HRESULT WINAPI property_query(IDependencyProperty *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IDependencyProperty)) return E_NOINTERFACE;
    *out = iface;
    IDependencyProperty_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI property_addref(IDependencyProperty *iface)
{ return InterlockedIncrement(&property_from_iface(iface)->ref); }
static ULONG WINAPI property_release(IDependencyProperty *iface)
{
    struct dependency_property *property = property_from_iface(iface);
    ULONG ref = InterlockedDecrement(&property->ref);
    if (!ref)
    {
        WindowsDeleteString(property->name);
        WindowsDeleteString(property->type.Name);
        WindowsDeleteString(property->owner.Name);
        if (property->metadata) IPropertyMetadata_Release(property->metadata);
        free(property);
    }
    return ref;
}
static HRESULT WINAPI property_iids(IDependencyProperty *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI property_name(IDependencyProperty *iface, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(L"Windows.UI.Xaml.DependencyProperty", 34, name); }
static HRESULT WINAPI property_trust(IDependencyProperty *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI property_metadata(IDependencyProperty *iface, TypeName type, IPropertyMetadata **out)
{
    struct dependency_property *property = property_from_iface(iface);
    if (!out) return E_POINTER;
    *out = property->metadata;
    if (*out) IPropertyMetadata_AddRef(*out);
    return S_OK;
}
static const IDependencyPropertyVtbl property_vtbl = {property_query, property_addref, property_release,
    property_iids, property_name, property_trust, property_metadata};

struct property_factory
{
    IActivationFactory activation;
    IDependencyPropertyStatics statics;
    LONG ref;
};
static struct property_factory *from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct property_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct property_factory *factory = from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IDependencyPropertyStatics)) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(L"Windows.UI.Xaml.DependencyProperty", 34, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IDependencyPropertyStatics, struct property_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI statics_unset(IDependencyPropertyStatics *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_register(IDependencyPropertyStatics *iface, HSTRING name, TypeName type,
                                       TypeName owner, IPropertyMetadata *metadata, IDependencyProperty **out)
{
    struct dependency_property *property;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!name || !type.Name || !owner.Name) return E_INVALIDARG;
    if (!(property = calloc(1, sizeof(*property)))) return E_OUTOFMEMORY;
    property->iface.lpVtbl = &property_vtbl;
    property->ref = 1;
    property->type.Kind = type.Kind;
    property->owner.Kind = owner.Kind;
    if (FAILED(hr = WindowsDuplicateString(name, &property->name)) ||
        FAILED(hr = WindowsDuplicateString(type.Name, &property->type.Name)) ||
        FAILED(hr = WindowsDuplicateString(owner.Name, &property->owner.Name))) goto failed;
    if (metadata) { property->metadata = metadata; IPropertyMetadata_AddRef(metadata); }
    else if (FAILED(hr = xaml_create_property_metadata(NULL, NULL, NULL, &property->metadata))) goto failed;
    *out = &property->iface;
    return S_OK;
failed:
    IDependencyProperty_Release(&property->iface);
    return hr;
}
static const IDependencyPropertyStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_unset, statics_register, statics_register};
static struct property_factory factory = {{&activation_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *xaml_dependency_property_factory = &factory.activation;
const WCHAR *xaml_dependency_property_name(void *object)
{
    IDependencyProperty *iface = object;
    if (!iface || iface->lpVtbl != &property_vtbl) return L"<external>";
    return WindowsGetStringRawBuffer(property_from_iface(iface)->name, NULL);
}
HRESULT xaml_dependency_property_names(IInspectable *object, HSTRING *owner, HSTRING *name)
{
    IDependencyProperty *iface = NULL; struct dependency_property *property; HRESULT hr;
    if (!object || !owner || !name) return E_INVALIDARG;
    *owner = *name = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IDependencyProperty, (void **)&iface))) return hr;
    if (iface->lpVtbl != &property_vtbl) hr = E_NOINTERFACE;
    else
    {
        property = property_from_iface(iface);
        hr = WindowsDuplicateString(property->owner.Name, owner);
        if (SUCCEEDED(hr) && FAILED(hr = WindowsDuplicateString(property->name, name))) { WindowsDeleteString(*owner); *owner = NULL; }
    }
    IDependencyProperty_Release(iface); return hr;
}
