/* Linear gradient brushes and their color stops. */
#include "private.h"
#include <math.h>
#include <stdlib.h>
typedef __x_ABI_CWine_CXaml_CXamlColor XamlColor;
typedef __x_ABI_CWindows_CFoundation_CPoint Point;
struct stop { IGradientStop iface; LONG ref; XamlColor color; DOUBLE offset; };
static struct stop *from_stop(IGradientStop *iface) { return CONTAINING_RECORD(iface, struct stop, iface); }
static HRESULT WINAPI stop_query(IGradientStop *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IGradientStop)) return E_NOINTERFACE; *out = iface; IGradientStop_AddRef(iface); return S_OK; }
static ULONG WINAPI stop_addref(IGradientStop *iface) { return InterlockedIncrement(&from_stop(iface)->ref); }
static ULONG WINAPI stop_release(IGradientStop *iface) { struct stop *stop = from_stop(iface); ULONG ref = InterlockedDecrement(&stop->ref); if (!ref) free(stop); return ref; }
static HRESULT WINAPI stop_iids(IGradientStop *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI stop_name(IGradientStop *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.GradientStop"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI stop_trust(IGradientStop *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI stop_get_color(IGradientStop *iface, XamlColor *out) { if (!out) return E_POINTER; *out = from_stop(iface)->color; return S_OK; }
static HRESULT WINAPI stop_set_color(IGradientStop *iface, XamlColor value) { from_stop(iface)->color = value; return S_OK; }
static HRESULT WINAPI stop_get_offset(IGradientStop *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_stop(iface)->offset; return S_OK; }
static HRESULT WINAPI stop_set_offset(IGradientStop *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_stop(iface)->offset = value; return S_OK; }
static const IGradientStopVtbl stop_vtbl = {stop_query, stop_addref, stop_release, stop_iids, stop_name, stop_trust, stop_get_color, stop_set_color, stop_get_offset, stop_set_offset};
struct gradient { ILinearGradientBrush iface; IGradientBrush gradient; IBrush brush; LONG ref; Point start, end; DOUBLE opacity; INT32 spread, mapping, interpolation; IInspectable *stops, *transform, *relative; };
static struct gradient *from_linear(ILinearGradientBrush *iface) { return CONTAINING_RECORD(iface, struct gradient, iface); }
static HRESULT WINAPI linear_query(ILinearGradientBrush *iface, REFIID iid, void **out)
{
    struct gradient *g = from_linear(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ILinearGradientBrush)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IGradientBrush)) *out = &g->gradient;
    else if (IsEqualGUID(iid, &IID_IBrush)) *out = &g->brush;
    else return E_NOINTERFACE;
    ILinearGradientBrush_AddRef(iface); return S_OK;
}
static ULONG WINAPI linear_addref(ILinearGradientBrush *iface) { return InterlockedIncrement(&from_linear(iface)->ref); }
static ULONG WINAPI linear_release(ILinearGradientBrush *iface) { struct gradient *g = from_linear(iface); ULONG ref = InterlockedDecrement(&g->ref); if (!ref) { if (g->stops) IInspectable_Release(g->stops); if (g->transform) IInspectable_Release(g->transform); if (g->relative) IInspectable_Release(g->relative); free(g); } return ref; }
static HRESULT WINAPI linear_iids(ILinearGradientBrush *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI linear_name(ILinearGradientBrush *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.LinearGradientBrush"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI linear_trust(ILinearGradientBrush *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI linear_get_start(ILinearGradientBrush *iface, Point *out) { if (!out) return E_POINTER; *out = from_linear(iface)->start; return S_OK; }
static HRESULT WINAPI linear_set_start(ILinearGradientBrush *iface, Point value) { if (!isfinite(value.X) || !isfinite(value.Y)) return E_INVALIDARG; from_linear(iface)->start = value; return S_OK; }
static HRESULT WINAPI linear_get_end(ILinearGradientBrush *iface, Point *out) { if (!out) return E_POINTER; *out = from_linear(iface)->end; return S_OK; }
static HRESULT WINAPI linear_set_end(ILinearGradientBrush *iface, Point value) { if (!isfinite(value.X) || !isfinite(value.Y)) return E_INVALIDARG; from_linear(iface)->end = value; return S_OK; }
static const ILinearGradientBrushVtbl linear_vtbl = {linear_query, linear_addref, linear_release, linear_iids, linear_name, linear_trust, linear_get_start, linear_set_start, linear_get_end, linear_set_end};
DEFINE_IINSPECTABLE_(gradient, IGradientBrush, struct gradient, from_gradient, gradient, &impl->iface)
#define INT_PROPERTY(name, member, maxval, supported) \
static HRESULT WINAPI gradient_get_##name(IGradientBrush *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_gradient(iface)->member; return S_OK; } \
static HRESULT WINAPI gradient_set_##name(IGradientBrush *iface, INT32 value) { if (value < 0 || value > maxval) return E_INVALIDARG; if (supported >= 0 && value != supported) return E_NOTIMPL; from_gradient(iface)->member = value; return S_OK; }
INT_PROPERTY(spread, spread, 2, 0)
INT_PROPERTY(mapping, mapping, 1, -1)
INT_PROPERTY(interpolation, interpolation, 1, -1)
#undef INT_PROPERTY
static HRESULT WINAPI gradient_get_stops(IGradientBrush *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_gradient(iface)->stops; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI gradient_set_stops(IGradientBrush *iface, IInspectable *value) { return E_NOTIMPL; }
static const IGradientBrushVtbl gradient_vtbl = {gradient_QueryInterface, gradient_AddRef, gradient_Release, gradient_GetIids, gradient_GetRuntimeClassName, gradient_GetTrustLevel, gradient_get_spread, gradient_set_spread, gradient_get_mapping, gradient_set_mapping, gradient_get_interpolation, gradient_set_interpolation, gradient_get_stops, gradient_set_stops};
DEFINE_IINSPECTABLE_(brush, IBrush, struct gradient, from_brush, brush, &impl->iface)
static HRESULT WINAPI brush_get_opacity(IBrush *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_brush(iface)->opacity; return S_OK; }
static HRESULT WINAPI brush_set_opacity(IBrush *iface, DOUBLE value) { if (!isfinite(value) || value < 0 || value > 1) return E_INVALIDARG; from_brush(iface)->opacity = value; return S_OK; }
static HRESULT get_transform(IInspectable *value, IInspectable **out) { if (!out) return E_POINTER; *out = value; if (value) IInspectable_AddRef(value); return S_OK; }
static HRESULT set_transform(IInspectable **slot, IInspectable *value)
{
    ITransform *transform; HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_ITransform, (void **)&transform))) return hr;
    if (value) { ITransform_Release(transform); IInspectable_AddRef(value); }
    if (*slot) IInspectable_Release(*slot); *slot = value; return S_OK;
}
static HRESULT WINAPI brush_get_transform(IBrush *iface, IInspectable **out) { return get_transform(from_brush(iface)->transform, out); }
static HRESULT WINAPI brush_set_transform(IBrush *iface, IInspectable *value) { return set_transform(&from_brush(iface)->transform, value); }
static HRESULT WINAPI brush_get_relative(IBrush *iface, IInspectable **out) { return get_transform(from_brush(iface)->relative, out); }
static HRESULT WINAPI brush_set_relative(IBrush *iface, IInspectable *value) { return set_transform(&from_brush(iface)->relative, value); }
static const IBrushVtbl brush_vtbl = {brush_QueryInterface, brush_AddRef, brush_Release, brush_GetIids, brush_GetRuntimeClassName, brush_GetTrustLevel, brush_get_opacity, brush_set_opacity, brush_get_transform, brush_set_transform, brush_get_relative, brush_set_relative};
struct factory { IActivationFactory iface; BOOL is_stop; };
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return stop_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return CONTAINING_RECORD(iface, struct factory, iface)->is_stop ? stop_name(NULL, out) : linear_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return stop_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct stop *stop; struct gradient *g; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (CONTAINING_RECORD(iface, struct factory, iface)->is_stop)
    { if (!(stop = calloc(1, sizeof(*stop)))) return E_OUTOFMEMORY; stop->iface.lpVtbl = &stop_vtbl; stop->ref = 1; *out = (IInspectable *)&stop->iface; return S_OK; }
    if (!(g = calloc(1, sizeof(*g)))) return E_OUTOFMEMORY;
    g->iface.lpVtbl = &linear_vtbl; g->gradient.lpVtbl = &gradient_vtbl; g->brush.lpVtbl = &brush_vtbl; g->ref = 1; g->opacity = 1; g->mapping = g->interpolation = 1; g->end.X = g->end.Y = 1;
    if (FAILED(hr = xaml_visual_vector_create(3, &g->stops))) { free(g); return hr; }
    *out = (IInspectable *)&g->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static struct factory stop_factory = {{&factory_vtbl}, TRUE}, linear_factory = {{&factory_vtbl}, FALSE};
IActivationFactory *xaml_gradient_stop_factory = &stop_factory.iface, *xaml_linear_gradient_factory = &linear_factory.iface;

struct scale_transform { IScaleTransform iface; ITransform transform; LONG ref; DOUBLE cx, cy, sx, sy; };
static struct scale_transform *from_scale(IScaleTransform *iface) { return CONTAINING_RECORD(iface, struct scale_transform, iface); }
static HRESULT WINAPI scale_query(IScaleTransform *iface, REFIID iid, void **out)
{
    struct scale_transform *scale = from_scale(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IScaleTransform)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ITransform)) *out = &scale->transform;
    else return E_NOINTERFACE;
    IScaleTransform_AddRef(iface); return S_OK;
}
static ULONG WINAPI scale_addref(IScaleTransform *iface) { return InterlockedIncrement(&from_scale(iface)->ref); }
static ULONG WINAPI scale_release(IScaleTransform *iface) { struct scale_transform *scale = from_scale(iface); ULONG ref = InterlockedDecrement(&scale->ref); if (!ref) free(scale); return ref; }
static HRESULT WINAPI scale_iids(IScaleTransform *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI scale_name(IScaleTransform *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.ScaleTransform"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI scale_trust(IScaleTransform *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define SCALE_PROP(name, member) \
static HRESULT WINAPI scale_get_##name(IScaleTransform *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_scale(iface)->member; return S_OK; } \
static HRESULT WINAPI scale_set_##name(IScaleTransform *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_scale(iface)->member = value; return S_OK; }
SCALE_PROP(cx, cx)
SCALE_PROP(cy, cy)
SCALE_PROP(sx, sx)
SCALE_PROP(sy, sy)
#undef SCALE_PROP
static const IScaleTransformVtbl scale_vtbl = {scale_query, scale_addref, scale_release, scale_iids, scale_name, scale_trust,
    scale_get_cx, scale_set_cx, scale_get_cy, scale_set_cy, scale_get_sx, scale_set_sx, scale_get_sy, scale_set_sy};
DEFINE_IINSPECTABLE_(transform, ITransform, struct scale_transform, from_transform, transform, &impl->iface)
static const ITransformVtbl transform_vtbl = {transform_QueryInterface, transform_AddRef, transform_Release, transform_GetIids, transform_GetRuntimeClassName, transform_GetTrustLevel};
static HRESULT WINAPI scale_factory_name(IActivationFactory *iface, HSTRING *out) { return scale_name(NULL, out); }
static HRESULT WINAPI scale_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct scale_transform *scale;
    if (!out) return E_POINTER; *out = NULL;
    if (!(scale = calloc(1, sizeof(*scale)))) return E_OUTOFMEMORY;
    scale->iface.lpVtbl = &scale_vtbl; scale->transform.lpVtbl = &transform_vtbl; scale->ref = 1; scale->sx = scale->sy = 1;
    *out = (IInspectable *)&scale->iface; return S_OK;
}
static const IActivationFactoryVtbl scale_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, scale_factory_name, factory_trust, scale_factory_activate};
static IActivationFactory scale_factory = {&scale_factory_vtbl};
IActivationFactory *xaml_scale_transform_factory = &scale_factory;

struct gradient_color_stop { DOUBLE offset; XamlColor color; };
static DOUBLE srgb_to_linear(DOUBLE value)
{ value /= 255.0; return value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4); }
static BYTE interpolate_channel(BYTE a, BYTE b, DOUBLE position, BOOL linear)
{
    DOUBLE value;
    if (!linear) return (BYTE)(a + (b - a) * position + 0.5);
    value = srgb_to_linear(a) + (srgb_to_linear(b) - srgb_to_linear(a)) * position;
    value = value <= 0.0031308 ? 12.92 * value : 1.055 * pow(value, 1.0 / 2.4) - 0.055;
    return (BYTE)(max(0.0, min(1.0, value)) * 255.0 + 0.5);
}
struct scale_values { DOUBLE cx, cy, sx, sy; };
static BOOL read_scale(IInspectable *object, struct scale_values *values)
{
    IScaleTransform *scale;
    HRESULT hr;
    *values = (struct scale_values){0, 0, 1, 1};
    if (!object) return TRUE;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IScaleTransform, (void **)&scale))) return FALSE;
    hr = IScaleTransform_get_CenterX(scale, &values->cx);
    if (SUCCEEDED(hr)) hr = IScaleTransform_get_CenterY(scale, &values->cy);
    if (SUCCEEDED(hr)) hr = IScaleTransform_get_ScaleX(scale, &values->sx);
    if (SUCCEEDED(hr)) hr = IScaleTransform_get_ScaleY(scale, &values->sy);
    IScaleTransform_Release(scale);
    return SUCCEEDED(hr) && values->sx && values->sy;
}
static void inverse_scale(const struct scale_values *values, DOUBLE *x, DOUBLE *y)
{ *x = (*x - values->cx) / values->sx + values->cx; *y = (*y - values->cy) / values->sy + values->cy; }
BOOL xaml_gradient_fill(IInspectable *object, HDC dc, const RECT *bounds)
{
    ILinearGradientBrush *linear = NULL;
    IGradientBrush *gradient = NULL;
    IGradientStopVector *vector = NULL;
    IGradientStop *stop = NULL;
    IBrush *brush = NULL;
    IInspectable *stops = NULL, *item = NULL, *transform = NULL, *relative = NULL;
    struct gradient_color_stop *colors = NULL;
    struct scale_values relative_scale, absolute_scale;
    Point start, end;
    DOUBLE opacity = 1, dx, dy, length, x, y, t, position, alpha;
    INT32 mapping, interpolation;
    UINT32 count, i, left, right;
    int width = bounds->right - bounds->left, height = bounds->bottom - bounds->top, px, py;
    BITMAPINFO info = {0}; HDC source = NULL; HBITMAP bitmap = NULL, previous; DWORD *pixels;
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    BOOL result = FALSE;
    HRESULT hr;
    if (FAILED(IInspectable_QueryInterface(object, &IID_ILinearGradientBrush, (void **)&linear))) return FALSE;
    hr = IInspectable_QueryInterface(object, &IID_IGradientBrush, (void **)&gradient);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &IID_IBrush, (void **)&brush);
    if (SUCCEEDED(hr)) hr = ILinearGradientBrush_get_StartPoint(linear, &start);
    if (SUCCEEDED(hr)) hr = ILinearGradientBrush_get_EndPoint(linear, &end);
    if (SUCCEEDED(hr)) hr = IGradientBrush_get_MappingMode(gradient, &mapping);
    if (SUCCEEDED(hr)) hr = IGradientBrush_get_ColorInterpolationMode(gradient, &interpolation);
    if (SUCCEEDED(hr)) hr = IGradientBrush_get_GradientStops(gradient, &stops);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(stops, &IID_IGradientStopVector, (void **)&vector);
    if (SUCCEEDED(hr)) hr = IGradientStopVector_get_Size(vector, &count);
    if (SUCCEEDED(hr)) hr = IBrush_get_Opacity(brush, &opacity);
    if (SUCCEEDED(hr)) hr = IBrush_get_Transform(brush, &transform);
    if (SUCCEEDED(hr)) hr = IBrush_get_RelativeTransform(brush, &relative);
    if (FAILED(hr) || !count || count > 4096 || width <= 0 || height <= 0 || width > 32768 || height > 32768 ||
        (SIZE_T)width * height > 16777216 || !(colors = calloc(count, sizeof(*colors)))) goto done;
    for (i = 0; i < count; ++i)
    {
        hr = IGradientStopVector_GetAt(vector, i, &item);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(item, &IID_IGradientStop, (void **)&stop);
        if (SUCCEEDED(hr)) hr = IGradientStop_get_Offset(stop, &colors[i].offset);
        if (SUCCEEDED(hr)) hr = IGradientStop_get_Color(stop, &colors[i].color);
        if (stop) { IGradientStop_Release(stop); stop = NULL; }
        if (item) { IInspectable_Release(item); item = NULL; }
        if (FAILED(hr)) goto done;
    }
    if (!read_scale(relative, &relative_scale) || !read_scale(transform, &absolute_scale)) goto done;
    dx = end.X - start.X; dy = end.Y - start.Y; length = dx * dx + dy * dy;
    info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = width; info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    if (!(source = CreateCompatibleDC(dc)) || !(bitmap = CreateDIBSection(source, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0))) goto done;
    for (py = 0; py < height; ++py) for (px = 0; px < width; ++px)
    {
        XamlColor color;
        x = ((DOUBLE)px + 0.5) / width; y = ((DOUBLE)py + 0.5) / height;
        inverse_scale(&relative_scale, &x, &y);
        if (!mapping) { x *= width; y *= height; }
        inverse_scale(&absolute_scale, &x, &y);
        t = length ? ((x - start.X) * dx + (y - start.Y) * dy) / length : 0;
        left = right = 0;
        for (i = 1; i < count; ++i)
        {
            if ((colors[i].offset <= t && (colors[left].offset > t || colors[i].offset >= colors[left].offset)) ||
                (colors[left].offset > t && colors[i].offset < colors[left].offset)) left = i;
            if ((colors[i].offset >= t && (colors[right].offset < t || colors[i].offset < colors[right].offset)) ||
                (colors[right].offset < t && colors[i].offset > colors[right].offset)) right = i;
        }
        position = colors[right].offset > colors[left].offset ? (t - colors[left].offset) / (colors[right].offset - colors[left].offset) : 0;
        position = max(0.0, min(1.0, position));
        color.a = interpolate_channel(colors[left].color.a, colors[right].color.a, position, FALSE);
        color.r = interpolate_channel(colors[left].color.r, colors[right].color.r, position, !interpolation);
        color.g = interpolate_channel(colors[left].color.g, colors[right].color.g, position, !interpolation);
        color.b = interpolate_channel(colors[left].color.b, colors[right].color.b, position, !interpolation);
        alpha = color.a * opacity;
        pixels[(SIZE_T)py * width + px] = ((DWORD)(alpha + 0.5) << 24) |
                ((DWORD)(color.r * alpha / 255.0 + 0.5) << 16) |
                ((DWORD)(color.g * alpha / 255.0 + 0.5) << 8) | (DWORD)(color.b * alpha / 255.0 + 0.5);
    }
    previous = SelectObject(source, bitmap);
    GdiAlphaBlend(dc, bounds->left, bounds->top, width, height, source, 0, 0, width, height, blend);
    SelectObject(source, previous); result = TRUE;
done:
    if (bitmap) DeleteObject(bitmap);
    if (source) DeleteDC(source);
    free(colors);
    if (relative) IInspectable_Release(relative);
    if (transform) IInspectable_Release(transform);
    if (vector) IGradientStopVector_Release(vector);
    if (stops) IInspectable_Release(stops);
    if (brush) IBrush_Release(brush);
    if (gradient) IGradientBrush_Release(gradient);
    if (linear) ILinearGradientBrush_Release(linear);
    return result;
}

struct composite_transform { ICompositeTransform iface; ITransform transform; LONG ref; DOUBLE cx, cy, sx, sy, skewx, skewy, rotation, tx, ty; };
static struct composite_transform *from_composite(ICompositeTransform *iface) { return CONTAINING_RECORD(iface, struct composite_transform, iface); }
static HRESULT WINAPI composite_query(ICompositeTransform *iface, REFIID iid, void **out)
{ struct composite_transform *t = from_composite(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ICompositeTransform)) *out = iface; else if (IsEqualGUID(iid, &IID_ITransform)) *out = &t->transform; else return E_NOINTERFACE; ICompositeTransform_AddRef(iface); return S_OK; }
static ULONG WINAPI composite_addref(ICompositeTransform *iface) { return InterlockedIncrement(&from_composite(iface)->ref); }
static ULONG WINAPI composite_release(ICompositeTransform *iface) { struct composite_transform *t = from_composite(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) free(t); return ref; }
static HRESULT WINAPI composite_iids(ICompositeTransform *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI composite_name(ICompositeTransform *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.CompositeTransform"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI composite_trust(ICompositeTransform *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define COMPOSITE_PROP(name) static HRESULT WINAPI composite_get_##name(ICompositeTransform *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_composite(iface)->name; return S_OK; } static HRESULT WINAPI composite_set_##name(ICompositeTransform *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_composite(iface)->name = value; return S_OK; }
COMPOSITE_PROP(cx) COMPOSITE_PROP(cy) COMPOSITE_PROP(sx) COMPOSITE_PROP(sy) COMPOSITE_PROP(skewx) COMPOSITE_PROP(skewy) COMPOSITE_PROP(rotation) COMPOSITE_PROP(tx) COMPOSITE_PROP(ty)
#undef COMPOSITE_PROP
static const ICompositeTransformVtbl composite_vtbl = {composite_query, composite_addref, composite_release, composite_iids, composite_name, composite_trust,
    composite_get_cx, composite_set_cx, composite_get_cy, composite_set_cy, composite_get_sx, composite_set_sx, composite_get_sy, composite_set_sy,
    composite_get_skewx, composite_set_skewx, composite_get_skewy, composite_set_skewy, composite_get_rotation, composite_set_rotation, composite_get_tx, composite_set_tx, composite_get_ty, composite_set_ty};
DEFINE_IINSPECTABLE_(composite_transform, ITransform, struct composite_transform, from_composite_transform, transform, &impl->iface)
static const ITransformVtbl composite_transform_vtbl = {composite_transform_QueryInterface, composite_transform_AddRef, composite_transform_Release,
    composite_transform_GetIids, composite_transform_GetRuntimeClassName, composite_transform_GetTrustLevel};
static HRESULT WINAPI composite_factory_name(IActivationFactory *iface, HSTRING *out) { return composite_name(NULL, out); }
static HRESULT WINAPI composite_factory_activate(IActivationFactory *iface, IInspectable **out)
{ struct composite_transform *t; if (!out) return E_POINTER; *out = NULL; if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl = &composite_vtbl; t->transform.lpVtbl = &composite_transform_vtbl; t->ref = 1; t->sx = t->sy = 1; *out = (IInspectable *)&t->iface; return S_OK; }
static const IActivationFactoryVtbl composite_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, composite_factory_name, factory_trust, composite_factory_activate};
static IActivationFactory composite_factory = {&composite_factory_vtbl};
IActivationFactory *xaml_composite_transform_factory = &composite_factory;
