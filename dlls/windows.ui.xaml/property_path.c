/* Windows.UI.Xaml.PropertyPath. */
#include "private.h"
#include <stdlib.h>
struct path { IPropertyPath iface; LONG ref; HSTRING value; };
static struct path *from_path(IPropertyPath *iface) { return CONTAINING_RECORD(iface, struct path, iface); }
static HRESULT WINAPI path_query(IPropertyPath *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IPropertyPath)) return E_NOINTERFACE; *out = iface; IPropertyPath_AddRef(iface); return S_OK; }
static ULONG WINAPI path_addref(IPropertyPath *iface) { return InterlockedIncrement(&from_path(iface)->ref); }
static ULONG WINAPI path_release(IPropertyPath *iface) { struct path *p = from_path(iface); ULONG ref = InterlockedDecrement(&p->ref); if (!ref) { WindowsDeleteString(p->value); free(p); } return ref; }
static HRESULT WINAPI path_iids(IPropertyPath *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI path_name(IPropertyPath *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.PropertyPath"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI path_trust(IPropertyPath *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI path_get(IPropertyPath *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_path(iface)->value, out); }
static const IPropertyPathVtbl path_vtbl = {path_query, path_addref, path_release, path_iids, path_name, path_trust, path_get};
struct path_factory { IActivationFactory activation; IPropertyPathFactory factory; };
static struct path_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IPropertyPathFactory)) *out = &factory.factory; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return path_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return path_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return path_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IPropertyPathFactory, struct path_factory, from_factory, factory, &impl->activation)
static HRESULT WINAPI path_create(IPropertyPathFactory *iface, HSTRING value, IInspectable **out)
{ struct path *p; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY; p->iface.lpVtbl = &path_vtbl; p->ref = 1; if (FAILED(hr = WindowsDuplicateString(value, &p->value))) { free(p); return hr; } *out = (IInspectable *)&p->iface; return S_OK; }
static const IPropertyPathFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, path_create};
static struct path_factory factory = {{&activation_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_property_path_factory = &factory.activation;
HRESULT xaml_create_property_path(HSTRING value, IInspectable **out)
{ return path_create(NULL, value, out); }
