/* Composable DataTemplateSelector. */
#include "private.h"
#include <stdlib.h>
struct selector { IInspectable inner; IDataTemplateSelector iface; IInspectable *outer; LONG ref; };
static struct selector *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct selector, inner); }
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{ struct selector *s = from_inner(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = iface; else if (IsEqualGUID(iid, &IID_IDataTemplateSelector)) *out = &s->iface; else return E_NOINTERFACE; IInspectable_AddRef(*out); return S_OK; }
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface) { struct selector *s = from_inner(iface); ULONG ref = InterlockedDecrement(&s->ref); if (!ref) free(s); return ref; }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.DataTemplateSelector"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
DEFINE_IINSPECTABLE_(selector, IDataTemplateSelector, struct selector, from_selector, iface, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI selector_select(IDataTemplateSelector *iface, IInspectable *item, IInspectable *container, IInspectable **out)
{
    struct selector *s = from_selector(iface); IDataTemplateSelectorOverrides *overrides; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!s->outer || FAILED(IInspectable_QueryInterface(s->outer, &IID_IDataTemplateSelectorOverrides, (void **)&overrides))) return S_OK;
    hr = IDataTemplateSelectorOverrides_SelectTemplateCore(overrides, item, container, out);
    IDataTemplateSelectorOverrides_Release(overrides); return hr;
}
static const IDataTemplateSelectorVtbl selector_vtbl = {selector_QueryInterface, selector_AddRef, selector_Release, selector_GetIids, selector_GetRuntimeClassName, selector_GetTrustLevel, selector_select};
static HRESULT create_selector(IInspectable *outer, IInspectable **inner, IDataTemplateSelector **out)
{ struct selector *s; if (!inner || !out) return E_POINTER; *inner = NULL; *out = NULL; if (!(s = calloc(1, sizeof(*s)))) return E_OUTOFMEMORY; s->inner.lpVtbl = &inner_vtbl; s->iface.lpVtbl = &selector_vtbl; s->outer = outer; s->ref = 1; *inner = &s->inner; *out = &s->iface; IDataTemplateSelector_AddRef(*out); return S_OK; }
struct factory { IActivationFactory activation; IDataTemplateSelectorFactory composable; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IDataTemplateSelectorFactory)) *out = &factory.composable; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return inner_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { IInspectable *inner; HRESULT hr = create_selector(NULL, &inner, (IDataTemplateSelector **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IDataTemplateSelectorFactory, struct factory, from_factory, composable, &impl->activation)
static HRESULT WINAPI composable_create(IDataTemplateSelectorFactory *iface, IInspectable *outer, IInspectable **inner, IDataTemplateSelector **out) { return create_selector(outer, inner, out); }
static const IDataTemplateSelectorFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct factory factory = {{&activation_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_template_selector_factory = &factory.activation;
