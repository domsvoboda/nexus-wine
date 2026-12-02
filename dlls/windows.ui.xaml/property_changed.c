/* XAML property-change event arguments. */
#include "private.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct args { IInspectable inner; IPropertyChangedEventArgs iface; IInspectable *outer; HSTRING name; LONG ref; };
static struct args *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct args, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{
    struct args *args = from_inner(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = &args->inner;
    else if (IsEqualGUID(iid, &IID_IPropertyChangedEventArgs)) *out = &args->iface;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out); return S_OK;
}
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface) { struct args *args = from_inner(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) { WindowsDeleteString(args->name); free(args); } return ref; }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Data.PropertyChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
DEFINE_IINSPECTABLE_(args, IPropertyChangedEventArgs, struct args, from_args, iface, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI args_get_name(IPropertyChangedEventArgs *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_args(iface)->name, out); }
static const IPropertyChangedEventArgsVtbl args_vtbl = {args_QueryInterface, args_AddRef, args_Release, args_GetIids,
    args_GetRuntimeClassName, args_GetTrustLevel, args_get_name};
struct factory { IActivationFactory activation; IPropertyChangedEventArgsFactory composable; LONG ref; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *factory = from_factory(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IPropertyChangedEventArgsFactory)) *out = &factory->composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IPropertyChangedEventArgsFactory, struct factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_create(IPropertyChangedEventArgsFactory *iface, HSTRING name, IInspectable *outer,
                                        IInspectable **inner, IPropertyChangedEventArgs **out)
{
    struct args *args; HRESULT hr;
    TRACE("name %s outer %p inner %p out %p\n", debugstr_hstring(name), outer, inner, out);
    if (!out || (outer && !inner)) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(name, &args->name))) { free(args); return hr; }
    args->inner.lpVtbl = &inner_vtbl; args->iface.lpVtbl = &args_vtbl; args->outer = outer; args->ref = 1;
    if (inner) *inner = &args->inner;
    *out = &args->iface;
    IPropertyChangedEventArgs_AddRef(*out);
    if (!inner) IInspectable_Release(&args->inner);
    return S_OK;
}
static const IPropertyChangedEventArgsFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release,
    composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct factory factory = {{&activation_vtbl}, {&composable_vtbl}, 1};
IActivationFactory *xaml_property_changed_factory = &factory.activation;
