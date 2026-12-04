/* XAML collection-change event arguments. */
#include "private.h"
#include <stdlib.h>

struct args { IInspectable inner; ICollectionChangedArgs iface; IInspectable *outer, *new_items, *old_items; INT32 action, new_index, old_index; LONG ref; };
static struct args *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct args, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{
    struct args *args = from_inner(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = &args->inner;
    else if (IsEqualGUID(iid, &IID_ICollectionChangedArgs)) *out = &args->iface;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out); return S_OK;
}
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface)
{
    struct args *args = from_inner(iface); ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref) { if (args->new_items) IInspectable_Release(args->new_items); if (args->old_items) IInspectable_Release(args->old_items); free(args); }
    return ref;
}
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Interop.NotifyCollectionChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
DEFINE_IINSPECTABLE_(args, ICollectionChangedArgs, struct args, from_args, iface, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI get_action(ICollectionChangedArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_args(iface)->action; return S_OK; }
static HRESULT WINAPI get_new(ICollectionChangedArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->new_items; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI get_old(ICollectionChangedArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->old_items; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI get_new_index(ICollectionChangedArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_args(iface)->new_index; return S_OK; }
static HRESULT WINAPI get_old_index(ICollectionChangedArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_args(iface)->old_index; return S_OK; }
static const ICollectionChangedArgsVtbl args_vtbl = {args_QueryInterface, args_AddRef, args_Release, args_GetIids, args_GetRuntimeClassName, args_GetTrustLevel, get_action, get_new, get_old, get_new_index, get_old_index};
struct factory { IActivationFactory activation; ICollectionChangedArgsFactory composable; LONG ref; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *factory = from_factory(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_ICollectionChangedArgsFactory)) *out = &factory->composable;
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
DEFINE_IINSPECTABLE_(composable, ICollectionChangedArgsFactory, struct factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_create(ICollectionChangedArgsFactory *iface, INT32 action, IInspectable *new_items, IInspectable *old_items, INT32 new_index, INT32 old_index, IInspectable *outer, IInspectable **inner, ICollectionChangedArgs **out)
{
    struct args *args;
    if (!out || (outer && !inner)) return E_POINTER;
    if (inner) *inner = NULL; *out = NULL;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    args->inner.lpVtbl = &inner_vtbl; args->iface.lpVtbl = &args_vtbl; args->outer = outer; args->ref = 1;
    args->action = action; args->new_index = new_index; args->old_index = old_index;
    args->new_items = new_items; args->old_items = old_items;
    if (new_items) IInspectable_AddRef(new_items); if (old_items) IInspectable_AddRef(old_items);
    if (inner) *inner = &args->inner;
    *out = &args->iface; ICollectionChangedArgs_AddRef(*out);
    if (!inner) IInspectable_Release(&args->inner);
    return S_OK;
}
static const ICollectionChangedArgsFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct factory factory = {{&activation_vtbl}, {&composable_vtbl}, 1};
IActivationFactory *xaml_collection_changed_factory = &factory.activation;
