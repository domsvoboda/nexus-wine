/* Acrylic brush fallback for the software XAML renderer. */
#include "private.h"
#include <math.h>
#include <stdlib.h>

typedef __x_ABI_CWine_CXaml_CXamlColor XamlColor;
struct acrylic_brush
{
    IAcrylicBrush acrylic;
    IAcrylicBrush2 acrylic2;
    IXamlCompositionBrushBase composition;
    IRevealBrush reveal;
    IBrush brush;
    LONG ref;
    XamlColor tint, fallback;
    DOUBLE tint_opacity, opacity;
    INT64 duration;
    INT32 source;
    INT32 reveal_kind, target_theme;
    boolean always_fallback;
    IInspectable *transform, *relative;
    IInspectable *luminosity;
};
static struct acrylic_brush *from_acrylic(IAcrylicBrush *iface) { return CONTAINING_RECORD(iface, struct acrylic_brush, acrylic); }
static HRESULT WINAPI acrylic_query(IAcrylicBrush *iface, REFIID iid, void **out)
{
    struct acrylic_brush *brush = from_acrylic(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) ||
        (!brush->reveal_kind && IsEqualGUID(iid, &IID_IAcrylicBrush)) ||
        (brush->reveal_kind == 1 && IsEqualGUID(iid, &IID_IRevealBorderBrush)) ||
        (brush->reveal_kind == 2 && IsEqualGUID(iid, &IID_IRevealBackgroundBrush))) *out = iface;
    else if (brush->reveal_kind && IsEqualGUID(iid, &IID_IRevealBrush)) *out = &brush->reveal;
    else if (IsEqualGUID(iid, &IID_IXamlCompositionBrushBase)) *out = &brush->composition;
    else if (!brush->reveal_kind && IsEqualGUID(iid, &IID_IAcrylicBrush2)) *out = &brush->acrylic2;
    else if (IsEqualGUID(iid, &IID_IBrush)) *out = &brush->brush;
    else return E_NOINTERFACE;
    IAcrylicBrush_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI acrylic_addref(IAcrylicBrush *iface) { return InterlockedIncrement(&from_acrylic(iface)->ref); }
static ULONG WINAPI acrylic_release(IAcrylicBrush *iface)
{
    struct acrylic_brush *brush = from_acrylic(iface);
    ULONG ref = InterlockedDecrement(&brush->ref);
    if (!ref)
    {
        if (brush->transform) IInspectable_Release(brush->transform);
        if (brush->relative) IInspectable_Release(brush->relative);
        if (brush->luminosity) IInspectable_Release(brush->luminosity);
        free(brush);
    }
    return ref;
}
static HRESULT WINAPI acrylic_iids(IAcrylicBrush *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI acrylic_name(IAcrylicBrush *iface, HSTRING *out) { const WCHAR *name = iface && from_acrylic(iface)->reveal_kind == 1 ? L"Windows.UI.Xaml.Media.RevealBorderBrush" : iface && from_acrylic(iface)->reveal_kind == 2 ? L"Windows.UI.Xaml.Media.RevealBackgroundBrush" : L"Windows.UI.Xaml.Media.AcrylicBrush"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI acrylic_trust(IAcrylicBrush *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI get_source(IAcrylicBrush *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_acrylic(iface)->source; return S_OK; }
static HRESULT WINAPI set_source(IAcrylicBrush *iface, INT32 value) { if (value < 0 || value > 1) return E_INVALIDARG; from_acrylic(iface)->source = value; return S_OK; }
static HRESULT WINAPI get_tint(IAcrylicBrush *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_acrylic(iface)->tint; return S_OK; }
static HRESULT WINAPI set_tint(IAcrylicBrush *iface, XamlColor value) { from_acrylic(iface)->tint = value; return S_OK; }
static HRESULT WINAPI get_tint_opacity(IAcrylicBrush *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_acrylic(iface)->tint_opacity; return S_OK; }
static HRESULT WINAPI set_tint_opacity(IAcrylicBrush *iface, DOUBLE value) { if (isnan(value) || value < 0 || value > 1) return E_INVALIDARG; from_acrylic(iface)->tint_opacity = value; return S_OK; }
static HRESULT WINAPI get_duration(IAcrylicBrush *iface, INT64 *out) { if (!out) return E_POINTER; *out = from_acrylic(iface)->duration; return S_OK; }
static HRESULT WINAPI set_duration(IAcrylicBrush *iface, INT64 value) { from_acrylic(iface)->duration = value; return S_OK; }
static HRESULT WINAPI get_always(IAcrylicBrush *iface, boolean *out) { if (!out) return E_POINTER; *out = from_acrylic(iface)->always_fallback; return S_OK; }
static HRESULT WINAPI set_always(IAcrylicBrush *iface, boolean value) { from_acrylic(iface)->always_fallback = !!value; return S_OK; }
static const IAcrylicBrushVtbl acrylic_vtbl = {acrylic_query, acrylic_addref, acrylic_release, acrylic_iids, acrylic_name, acrylic_trust,
    get_source, set_source, get_tint, set_tint, get_tint_opacity, set_tint_opacity, get_duration, set_duration, get_always, set_always};
DEFINE_IINSPECTABLE_(acrylic2, IAcrylicBrush2, struct acrylic_brush, from_acrylic2, acrylic2, &impl->acrylic)
static HRESULT WINAPI get_luminosity(IAcrylicBrush2 *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_acrylic2(iface)->luminosity; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI set_luminosity(IAcrylicBrush2 *iface, IInspectable *value)
{
    struct acrylic_brush *brush = from_acrylic2(iface);
    IInspectable *old = brush->luminosity;
    if (value) IInspectable_AddRef(value);
    brush->luminosity = value;
    if (old) IInspectable_Release(old);
    return S_OK;
}
static const IAcrylicBrush2Vtbl acrylic2_vtbl = {acrylic2_QueryInterface, acrylic2_AddRef, acrylic2_Release, acrylic2_GetIids, acrylic2_GetRuntimeClassName, acrylic2_GetTrustLevel, get_luminosity, set_luminosity};
DEFINE_IINSPECTABLE_(composition, IXamlCompositionBrushBase, struct acrylic_brush, from_composition, composition, &impl->acrylic)
static HRESULT WINAPI get_fallback(IXamlCompositionBrushBase *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_composition(iface)->fallback; return S_OK; }
static HRESULT WINAPI set_fallback(IXamlCompositionBrushBase *iface, XamlColor value) { from_composition(iface)->fallback = value; return S_OK; }
static const IXamlCompositionBrushBaseVtbl composition_vtbl = {composition_QueryInterface, composition_AddRef, composition_Release, composition_GetIids, composition_GetRuntimeClassName, composition_GetTrustLevel, get_fallback, set_fallback};
DEFINE_IINSPECTABLE_(reveal, IRevealBrush, struct acrylic_brush, from_reveal, reveal, &impl->acrylic)
static HRESULT WINAPI reveal_get_color(IRevealBrush *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_reveal(iface)->tint; return S_OK; }
static HRESULT WINAPI reveal_set_color(IRevealBrush *iface, XamlColor value) { from_reveal(iface)->tint = value; return S_OK; }
static HRESULT WINAPI reveal_get_theme(IRevealBrush *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_reveal(iface)->target_theme; return S_OK; }
static HRESULT WINAPI reveal_set_theme(IRevealBrush *iface, INT32 value) { if (value < 0 || value > 1) return E_INVALIDARG; from_reveal(iface)->target_theme = value; return S_OK; }
static HRESULT WINAPI reveal_get_always(IRevealBrush *iface, boolean *out) { if (!out) return E_POINTER; *out = from_reveal(iface)->always_fallback; return S_OK; }
static HRESULT WINAPI reveal_set_always(IRevealBrush *iface, boolean value) { from_reveal(iface)->always_fallback = !!value; return S_OK; }
static const IRevealBrushVtbl reveal_vtbl = {reveal_QueryInterface, reveal_AddRef, reveal_Release, reveal_GetIids, reveal_GetRuntimeClassName, reveal_GetTrustLevel, reveal_get_color, reveal_set_color, reveal_get_theme, reveal_set_theme, reveal_get_always, reveal_set_always};
DEFINE_IINSPECTABLE_(acrylic_brush, IBrush, struct acrylic_brush, from_brush, brush, &impl->acrylic)
static HRESULT WINAPI get_opacity(IBrush *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_brush(iface)->opacity; return S_OK; }
static HRESULT WINAPI set_opacity(IBrush *iface, DOUBLE value) { if (isnan(value) || value < 0 || value > 1) return E_INVALIDARG; from_brush(iface)->opacity = value; return S_OK; }
static HRESULT get_object(IInspectable *value, IInspectable **out) { if (!out) return E_POINTER; *out = value; if (value) IInspectable_AddRef(value); return S_OK; }
static HRESULT set_object(IInspectable **slot, IInspectable *value) { IInspectable *old = *slot; if (value) IInspectable_AddRef(value); *slot = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI get_transform(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->transform, out); }
static HRESULT WINAPI set_transform(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->transform, value); }
static HRESULT WINAPI get_relative(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->relative, out); }
static HRESULT WINAPI set_relative(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->relative, value); }
static const IBrushVtbl brush_vtbl = {acrylic_brush_QueryInterface, acrylic_brush_AddRef, acrylic_brush_Release, acrylic_brush_GetIids, acrylic_brush_GetRuntimeClassName, acrylic_brush_GetTrustLevel, get_opacity, set_opacity, get_transform, set_transform, get_relative, set_relative};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return acrylic_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return acrylic_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return acrylic_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct acrylic_brush *brush;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(brush = calloc(1, sizeof(*brush)))) return E_OUTOFMEMORY;
    brush->acrylic.lpVtbl = &acrylic_vtbl; brush->acrylic2.lpVtbl = &acrylic2_vtbl; brush->composition.lpVtbl = &composition_vtbl; brush->reveal.lpVtbl = &reveal_vtbl; brush->brush.lpVtbl = &brush_vtbl;
    brush->ref = 1; brush->opacity = 1; brush->tint_opacity = 0.5; brush->source = 1;
    *out = (IInspectable *)&brush->acrylic;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_acrylic_brush_factory = &factory;
static HRESULT WINAPI reveal_border_activate(IActivationFactory *iface, IInspectable **out)
{ HRESULT hr = factory_activate(iface, out); if (SUCCEEDED(hr)) from_acrylic((IAcrylicBrush *)*out)->reveal_kind = 1; return hr; }
static HRESULT WINAPI reveal_background_activate(IActivationFactory *iface, IInspectable **out)
{ HRESULT hr = factory_activate(iface, out); if (SUCCEEDED(hr)) from_acrylic((IAcrylicBrush *)*out)->reveal_kind = 2; return hr; }
static const IActivationFactoryVtbl reveal_border_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, reveal_border_activate};
static const IActivationFactoryVtbl reveal_background_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, reveal_background_activate};
static IActivationFactory reveal_border_factory = {&reveal_border_factory_vtbl}, reveal_background_factory = {&reveal_background_factory_vtbl};
IActivationFactory *xaml_reveal_border_brush_factory = &reveal_border_factory, *xaml_reveal_background_brush_factory = &reveal_background_factory;
