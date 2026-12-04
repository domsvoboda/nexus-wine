/* Solid color brushes used by the XAML renderer. */
#include "private.h"
#include <math.h>
#include <stdlib.h>

typedef __x_ABI_CWine_CXaml_CXamlColor XamlColor;
struct solid_brush { ISolidColorBrush solid; IBrush brush; LONG ref; XamlColor color; DOUBLE opacity; IInspectable *transform, *relative; };
static struct solid_brush *from_solid(ISolidColorBrush *iface) { return CONTAINING_RECORD(iface, struct solid_brush, solid); }
static HRESULT WINAPI solid_query(ISolidColorBrush *iface, REFIID iid, void **out)
{
    struct solid_brush *brush = from_solid(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ISolidColorBrush) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IBrush)) *out = &brush->brush;
    else return E_NOINTERFACE;
    ISolidColorBrush_AddRef(iface); return S_OK;
}
static ULONG WINAPI solid_addref(ISolidColorBrush *iface) { return InterlockedIncrement(&from_solid(iface)->ref); }
static ULONG WINAPI solid_release(ISolidColorBrush *iface)
{
    struct solid_brush *brush = from_solid(iface); ULONG ref = InterlockedDecrement(&brush->ref);
    if (!ref) { if (brush->transform) IInspectable_Release(brush->transform); if (brush->relative) IInspectable_Release(brush->relative); free(brush); } return ref;
}
static HRESULT WINAPI solid_iids(ISolidColorBrush *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI solid_name(ISolidColorBrush *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.SolidColorBrush"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI solid_trust(ISolidColorBrush *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI solid_get_color(ISolidColorBrush *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_solid(iface)->color; return S_OK; }
static HRESULT WINAPI solid_set_color(ISolidColorBrush *iface, XamlColor color) { from_solid(iface)->color = color; return S_OK; }
static const ISolidColorBrushVtbl solid_vtbl = {solid_query, solid_addref, solid_release, solid_iids, solid_name, solid_trust, solid_get_color, solid_set_color};
DEFINE_IINSPECTABLE_(brush, IBrush, struct solid_brush, from_brush, brush, &impl->solid)
static HRESULT WINAPI brush_get_opacity(IBrush *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_brush(iface)->opacity; return S_OK; }
static HRESULT WINAPI brush_set_opacity(IBrush *iface, DOUBLE value) { if (isnan(value) || value < 0 || value > 1) return E_INVALIDARG; from_brush(iface)->opacity = value; return S_OK; }
static HRESULT get_object(IInspectable *object, IInspectable **out) { if (!out) return E_POINTER; *out = object; if (object) IInspectable_AddRef(object); return S_OK; }
static HRESULT set_object(IInspectable **slot, IInspectable *value) { if (value) IInspectable_AddRef(value); if (*slot) IInspectable_Release(*slot); *slot = value; return S_OK; }
static HRESULT WINAPI brush_get_transform(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->transform, out); }
static HRESULT WINAPI brush_set_transform(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->transform, value); }
static HRESULT WINAPI brush_get_relative(IBrush *iface, IInspectable **out) { return get_object(from_brush(iface)->relative, out); }
static HRESULT WINAPI brush_set_relative(IBrush *iface, IInspectable *value) { return set_object(&from_brush(iface)->relative, value); }
static const IBrushVtbl brush_vtbl = {brush_QueryInterface, brush_AddRef, brush_Release, brush_GetIids, brush_GetRuntimeClassName, brush_GetTrustLevel,
    brush_get_opacity, brush_set_opacity, brush_get_transform, brush_set_transform, brush_get_relative, brush_set_relative};

void xaml_brush_fill(IInspectable *object, HDC dc, const RECT *bounds)
{
    ISolidColorBrush *solid;
    IXamlCompositionBrushBase *composition;
    IBrush *brush;
    XamlColor color;
    DOUBLE opacity = 1.0;
    HDC source;
    HBITMAP bitmap, previous;
    BITMAPINFO info = {0};
    DWORD *pixel;
    BYTE alpha;
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};

    if (!object || bounds->right <= bounds->left || bounds->bottom <= bounds->top) return;
    if (SUCCEEDED(IInspectable_QueryInterface(object, &IID_ISolidColorBrush, (void **)&solid)))
    {
        HRESULT hr = ISolidColorBrush_get_Color(solid, &color);
        ISolidColorBrush_Release(solid);
        if (FAILED(hr)) return;
    }
    else if (SUCCEEDED(IInspectable_QueryInterface(object, &IID_IXamlCompositionBrushBase, (void **)&composition)))
    {
        HRESULT hr = IXamlCompositionBrushBase_get_FallbackColor(composition, &color);
        IXamlCompositionBrushBase_Release(composition);
        if (FAILED(hr)) return;
    }
    else { xaml_gradient_fill(object, dc, bounds); return; }
    if (SUCCEEDED(IInspectable_QueryInterface(object, &IID_IBrush, (void **)&brush)))
    {
        IBrush_get_Opacity(brush, &opacity);
        IBrush_Release(brush);
    }
    alpha = (BYTE)(color.a * max(0.0, min(1.0, opacity)) + 0.5);
    if (!alpha) return;
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = info.bmiHeader.biHeight = 1;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    if (!(source = CreateCompatibleDC(dc))) return;
    if (!(bitmap = CreateDIBSection(source, &info, DIB_RGB_COLORS, (void **)&pixel, NULL, 0)))
    { DeleteDC(source); return; }
    *pixel = ((DWORD)alpha << 24) | ((DWORD)(color.r * alpha / 255) << 16) |
             ((DWORD)(color.g * alpha / 255) << 8) | (color.b * alpha / 255);
    previous = SelectObject(source, bitmap);
    GdiAlphaBlend(dc, bounds->left, bounds->top, bounds->right - bounds->left,
                  bounds->bottom - bounds->top, source, 0, 0, 1, 1, blend);
    SelectObject(source, previous);
    DeleteObject(bitmap);
    DeleteDC(source);
}
static HRESULT create_brush(XamlColor color, ISolidColorBrush **out)
{
    struct solid_brush *brush;
    if (!out) return E_POINTER; *out = NULL;
    if (!(brush = calloc(1, sizeof(*brush)))) return E_OUTOFMEMORY;
    brush->solid.lpVtbl = &solid_vtbl; brush->brush.lpVtbl = &brush_vtbl; brush->ref = 1; brush->color = color; brush->opacity = 1;
    *out = &brush->solid; return S_OK;
}
HRESULT xaml_create_solid_color_brush(XamlColor color, IInspectable **out)
{ return create_brush(color, (ISolidColorBrush **)out); }
struct factory { IActivationFactory activation; ISolidColorBrushFactory color_factory; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ISolidColorBrushFactory)) *out = &factory.color_factory;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return solid_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return solid_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return solid_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { XamlColor color = {0}; return create_brush(color, (ISolidColorBrush **)out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(color_factory, ISolidColorBrushFactory, struct factory, from_factory, color_factory, &impl->activation)
static HRESULT WINAPI color_factory_create(ISolidColorBrushFactory *iface, XamlColor color, ISolidColorBrush **out) { return create_brush(color, out); }
static const ISolidColorBrushFactoryVtbl color_factory_vtbl = {color_factory_QueryInterface, color_factory_AddRef, color_factory_Release, color_factory_GetIids, color_factory_GetRuntimeClassName, color_factory_GetTrustLevel, color_factory_create};
static struct factory factory = {{&activation_vtbl}, {&color_factory_vtbl}};
IActivationFactory *xaml_solid_color_brush_factory = &factory.activation;
