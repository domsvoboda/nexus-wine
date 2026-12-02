/* Composable MarkupExtension. */
#include "private.h"
#include <stdlib.h>
struct extension { IInspectable inner; IMarkupExtension iface; IInspectable *outer; LONG ref; };
static struct extension *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct extension, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{ struct extension *s = from_inner(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = iface; else if (IsEqualGUID(iid, &IID_IMarkupExtension)) *out = &s->iface; else return E_NOINTERFACE; IInspectable_AddRef(*out); return S_OK; }
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface) { struct extension *s = from_inner(iface); ULONG ref = InterlockedDecrement(&s->ref); if (!ref) free(s); return ref; }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Markup.MarkupExtension"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
DEFINE_IINSPECTABLE_(extension, IMarkupExtension, struct extension, from_extension, iface, impl->outer ? impl->outer : &impl->inner)
static const IMarkupExtensionVtbl extension_vtbl = {extension_QueryInterface, extension_AddRef, extension_Release, extension_GetIids, extension_GetRuntimeClassName, extension_GetTrustLevel};
static HRESULT create_extension(IInspectable *outer, IInspectable **inner, IMarkupExtension **out)
{ struct extension *s; if (!inner || !out) return E_POINTER; *inner = NULL; *out = NULL; if (!(s = calloc(1, sizeof(*s)))) return E_OUTOFMEMORY; s->inner.lpVtbl = &inner_vtbl; s->iface.lpVtbl = &extension_vtbl; s->outer = outer; s->ref = 1; *inner = &s->inner; *out = &s->iface; IMarkupExtension_AddRef(*out); return S_OK; }
struct factory { IActivationFactory activation; IMarkupExtensionFactory composable; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IMarkupExtensionFactory)) *out = &factory.composable; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return inner_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { IInspectable *inner; HRESULT hr = create_extension(NULL, &inner, (IMarkupExtension **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IMarkupExtensionFactory, struct factory, from_factory, composable, &impl->activation)
static HRESULT WINAPI composable_create(IMarkupExtensionFactory *iface, IInspectable *outer, IInspectable **inner, IMarkupExtension **out) { return create_extension(outer, inner, out); }
static const IMarkupExtensionFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct factory factory = {{&activation_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_markup_extension_factory = &factory.activation;
