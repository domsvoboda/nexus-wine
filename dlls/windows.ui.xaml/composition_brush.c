/* Composable XAML brush base with software-renderer fallback color. */
#include "private.h"
#include <math.h>
#include <stdlib.h>

typedef __x_ABI_CWine_CXaml_CXamlColor XamlColor;
struct composition_brush
{
    IInspectable inner;
    IXamlCompositionBrushBase iface;
    IBrush brush;
    LONG ref;
    IInspectable *outer, *dependency_inner, *dependency, *transform, *relative;
    XamlColor fallback;
    DOUBLE opacity;
};
static struct composition_brush *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct composition_brush, inner); }
static struct composition_brush *from_composition(IXamlCompositionBrushBase *iface) { return CONTAINING_RECORD(iface, struct composition_brush, iface); }
static HRESULT local_query(struct composition_brush *b, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) { *out = &b->inner; IInspectable_AddRef(&b->inner); return S_OK; }
    if (IsEqualGUID(iid, &IID_IXamlCompositionBrushBase)) *out = &b->iface;
    else if (IsEqualGUID(iid, &IID_IBrush)) *out = &b->brush;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = b->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(b->dependency_inner, iid, out);
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out);
    return S_OK;
}
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out) { return local_query(from_inner(iface), iid, out); }
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface)
{
    struct composition_brush *b = from_inner(iface);
    ULONG ref = InterlockedDecrement(&b->ref);
    if (!ref) { if (b->dependency_inner) IInspectable_Release(b->dependency_inner); if (b->transform) IInspectable_Release(b->transform); if (b->relative) IInspectable_Release(b->relative); free(b); }
    return ref;
}
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.XamlCompositionBrushBase"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
static HRESULT WINAPI composition_query(IXamlCompositionBrushBase *iface, REFIID iid, void **out) { struct composition_brush *b = from_composition(iface); return b->outer ? IInspectable_QueryInterface(b->outer, iid, out) : local_query(b, iid, out); }
static ULONG WINAPI composition_addref(IXamlCompositionBrushBase *iface) { struct composition_brush *b = from_composition(iface); return b->outer ? IInspectable_AddRef(b->outer) : inner_addref(&b->inner); }
static ULONG WINAPI composition_release(IXamlCompositionBrushBase *iface) { struct composition_brush *b = from_composition(iface); return b->outer ? IInspectable_Release(b->outer) : inner_release(&b->inner); }
static HRESULT WINAPI composition_iids(IXamlCompositionBrushBase *iface, ULONG *count, IID **out) { return inner_iids(NULL, count, out); }
static HRESULT WINAPI composition_name(IXamlCompositionBrushBase *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI composition_trust(IXamlCompositionBrushBase *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT WINAPI get_fallback(IXamlCompositionBrushBase *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_composition(iface)->fallback; return S_OK; }
static HRESULT WINAPI set_fallback(IXamlCompositionBrushBase *iface, XamlColor value) { from_composition(iface)->fallback = value; return S_OK; }
static const IXamlCompositionBrushBaseVtbl composition_vtbl = {composition_query, composition_addref, composition_release, composition_iids, composition_name, composition_trust, get_fallback, set_fallback};
DEFINE_IINSPECTABLE_(brush, IBrush, struct composition_brush, from_brush, brush, &impl->iface)
static HRESULT WINAPI get_opacity(IBrush *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_brush(iface)->opacity; return S_OK; }
static HRESULT WINAPI set_opacity(IBrush *iface, DOUBLE value) { if (isnan(value) || value < 0 || value > 1) return E_INVALIDARG; from_brush(iface)->opacity = value; return S_OK; }
static HRESULT get_object(IInspectable *value, IInspectable **out) { if (!out) return E_POINTER; *out = value; if (value) IInspectable_AddRef(value); return S_OK; }
static HRESULT set_object(IInspectable **slot, IInspectable *value) { IInspectable *old = *slot; if (value) IInspectable_AddRef(value); *slot = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI get_transform(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->transform, out); }
static HRESULT WINAPI set_transform(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->transform, value); }
static HRESULT WINAPI get_relative(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->relative, out); }
static HRESULT WINAPI set_relative(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->relative, value); }
static const IBrushVtbl brush_vtbl = {brush_QueryInterface, brush_AddRef, brush_Release, brush_GetIids, brush_GetRuntimeClassName, brush_GetTrustLevel, get_opacity, set_opacity, get_transform, set_transform, get_relative, set_relative};
struct composition_factory { IActivationFactory activation; IXamlCompositionBrushBaseFactory factory; };
static struct composition_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IXamlCompositionBrushBaseFactory)) *out = &factory.factory; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return inner_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT create_brush(IInspectable *outer, IInspectable **inner, IXamlCompositionBrushBase **out)
{
    struct composition_brush *b;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    *inner = NULL; *out = NULL;
    if (!(b = calloc(1, sizeof(*b)))) return E_OUTOFMEMORY;
    b->inner.lpVtbl = &inner_vtbl; b->iface.lpVtbl = &composition_vtbl; b->brush.lpVtbl = &brush_vtbl;
    b->outer = outer; b->ref = 1; b->opacity = 1;
    hr = xaml_create_dependency_base(outer ? outer : (IInspectable *)&b->iface, &b->dependency_inner, &b->dependency);
    if (FAILED(hr)) { free(b); return hr; }
    IInspectable_Release(b->dependency);
    *inner = &b->inner; *out = &b->iface; IXamlCompositionBrushBase_AddRef(*out); return S_OK;
}
static HRESULT WINAPI activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = create_brush(NULL, &inner, (IXamlCompositionBrushBase **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, activate};
DEFINE_IINSPECTABLE_(composable, IXamlCompositionBrushBaseFactory, struct composition_factory, from_factory, factory, &impl->activation)
static HRESULT WINAPI factory_create(IXamlCompositionBrushBaseFactory *iface, IInspectable *outer, IInspectable **inner, IXamlCompositionBrushBase **out) { return create_brush(outer, inner, out); }
static const IXamlCompositionBrushBaseFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, factory_create};
static struct composition_factory factory = {{&activation_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_composition_brush_factory = &factory.activation;
