/* Windows.UI.Xaml.Controls.Border. */
#include "private.h"
#include "weakref.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

typedef __x_ABI_CWine_CXaml_CXamlThickness Thickness;
typedef __x_ABI_CWine_CXaml_CXamlCornerRadius CornerRadius;
struct border
{
    IBorder iface;
    struct xaml_element element;
    struct weak_reference_source weak_source;
    IInspectable *framework_inner, *framework, *dependency;
    IInspectable *child, *background, *border_brush;
    Thickness padding, thickness;
    CornerRadius corner;
};
static struct border *from_border(IBorder *iface) { return CONTAINING_RECORD(iface, struct border, iface); }
static HRESULT WINAPI border_query(IBorder *iface, REFIID iid, void **out)
{
    struct border *border = from_border(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IBorder)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &border->weak_source.IWeakReferenceSource_iface;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(border->framework_inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = border->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(border->framework_inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = border->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &border->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &border->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &border->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &border->element.ui7;
    else return E_NOINTERFACE;
    IBorder_AddRef(iface); return S_OK;
}
static ULONG WINAPI border_addref(IBorder *iface) { return weak_reference_strong_add_ref(&from_border(iface)->weak_source); }
static ULONG WINAPI border_release(IBorder *iface)
{
    struct border *border = from_border(iface);
    ULONG ref = weak_reference_strong_release(&border->weak_source);
    if (!ref)
    {
        if (border->child)
        {
            struct xaml_element *child = xaml_element_from_interface(border->child);
            if (child && child->parent == &border->element) child->parent = NULL;
            IInspectable_Release(border->child);
        }
        if (border->background) IInspectable_Release(border->background);
        if (border->border_brush) IInspectable_Release(border->border_brush);
        if (border->framework_inner) IInspectable_Release(border->framework_inner);
        xaml_element_cleanup(&border->element); free(border);
    }
    return ref;
}
static HRESULT WINAPI border_iids(IBorder *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI border_name(IBorder *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Border"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI border_trust(IBorder *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT get_brush(IInspectable *brush, IInspectable **out)
{ if (!out) return E_POINTER; *out = brush; if (brush) IInspectable_AddRef(brush); return S_OK; }
static HRESULT set_brush(struct border *border, IInspectable **slot, IInspectable *value)
{
    IInspectable *old = *slot;
    IBrush *brush;
    HRESULT hr;
    if (value)
    {
        if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr;
        IBrush_Release(brush);
        IInspectable_AddRef(value);
    }
    *slot = value; xaml_element_invalidate(&border->element); if (old) IInspectable_Release(old); return S_OK;
}
static HRESULT WINAPI get_border_brush(IBorder *iface, IInspectable **out) { return get_brush(from_border(iface)->border_brush, out); }
static HRESULT WINAPI set_border_brush(IBorder *iface, IInspectable *value)
{ struct border *border = from_border(iface); return set_brush(border, &border->border_brush, value); }
static HRESULT WINAPI get_background(IBorder *iface, IInspectable **out) { return get_brush(from_border(iface)->background, out); }
static HRESULT WINAPI set_background(IBorder *iface, IInspectable *value)
{ struct border *border = from_border(iface); return set_brush(border, &border->background, value); }
static BOOL valid_thickness(Thickness value)
{ return isfinite(value.left) && isfinite(value.top) && isfinite(value.right) && isfinite(value.bottom) && value.left >= 0 && value.top >= 0 && value.right >= 0 && value.bottom >= 0; }
static HRESULT WINAPI get_thickness(IBorder *iface, Thickness *out)
{ if (!out) return E_POINTER; *out = from_border(iface)->thickness; return S_OK; }
static HRESULT WINAPI set_thickness(IBorder *iface, Thickness value)
{ struct border *border = from_border(iface); if (!valid_thickness(value)) return E_INVALIDARG; border->thickness = value; xaml_element_invalidate(&border->element); return S_OK; }
static HRESULT WINAPI get_padding(IBorder *iface, Thickness *out)
{ if (!out) return E_POINTER; *out = from_border(iface)->padding; return S_OK; }
static HRESULT WINAPI set_padding(IBorder *iface, Thickness value)
{ struct border *border = from_border(iface); if (!valid_thickness(value)) return E_INVALIDARG; border->padding = value; xaml_element_invalidate(&border->element); return S_OK; }
static HRESULT WINAPI get_corner(IBorder *iface, CornerRadius *out)
{ if (!out) return E_POINTER; *out = from_border(iface)->corner; return S_OK; }
static HRESULT WINAPI set_corner(IBorder *iface, CornerRadius value)
{
    struct border *border = from_border(iface);
    if (!isfinite(value.top_left) || !isfinite(value.top_right) || !isfinite(value.bottom_right) || !isfinite(value.bottom_left) ||
        value.top_left < 0 || value.top_right < 0 || value.bottom_right < 0 || value.bottom_left < 0) return E_INVALIDARG;
    border->corner = value; xaml_element_invalidate(&border->element); return S_OK;
}
static HRESULT WINAPI get_child(IBorder *iface, IInspectable **out) { return get_brush(from_border(iface)->child, out); }
static HRESULT WINAPI set_child(IBorder *iface, IInspectable *value)
{
    struct border *border = from_border(iface);
    struct xaml_element *child = NULL, *old, *ancestor, *top;
    IInspectable *ui = NULL, *previous;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&ui))) return hr;
    if (ui && !(child = xaml_element_from_interface(ui))) { IInspectable_Release(ui); return E_NOINTERFACE; }
    if (ui == border->child) { if (ui) IInspectable_Release(ui); return S_OK; }
    if (child)
    {
        for (ancestor = &border->element; ancestor && ancestor != child; ancestor = ancestor->parent) ;
        if (ancestor || child->parent || child->hwnd) { IInspectable_Release(ui); return E_INVALIDARG; }
    }
    previous = border->child;
    old = previous ? xaml_element_from_interface(previous) : NULL;
    if (old && old->parent == &border->element) old->parent = NULL;
    border->child = ui;
    if (child) child->parent = &border->element;
    xaml_element_invalidate(&border->element);
    for (top = &border->element; top->parent; top = top->parent) ;
    if (child && top->hwnd) xaml_element_loaded(child);
    if (previous) IInspectable_Release(previous);
    return S_OK;
}
static HRESULT WINAPI get_transitions(IBorder *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI set_transitions(IBorder *iface, IInspectable *value) { return E_NOTIMPL; }
static const IBorderVtbl border_vtbl = {border_query, border_addref, border_release, border_iids, border_name, border_trust,
    get_border_brush, set_border_brush, get_thickness, set_thickness, get_background, set_background,
    get_corner, set_corner, get_padding, set_padding, get_child, set_child, get_transitions, set_transitions};
static Thickness insets(struct border *border)
{
    Thickness value = {border->padding.left + border->thickness.left, border->padding.top + border->thickness.top,
        border->padding.right + border->thickness.right, border->padding.bottom + border->thickness.bottom};
    return value;
}
static LONG measure(struct xaml_element *element, HDC dc, LONG width)
{
    struct border *border = from_border((IBorder *)element->owner);
    struct xaml_element *child = border->child ? xaml_element_from_interface(border->child) : NULL;
    Thickness padding = insets(border);
    LONG inner_width = max(0, width - (LONG)min(padding.left + padding.right, INT_MAX));
    DOUBLE height = (child ? xaml_element_measure(child, dc, inner_width) : 0) + padding.top + padding.bottom;
    return (LONG)min(height, INT_MAX);
}
struct corner_size { DOUBLE x, y; };
static HRGN rounded_region(HDC dc, const RECT *rect, struct corner_size corners[4])
{
    DOUBLE width = max(0, rect->right - rect->left), height = max(0, rect->bottom - rect->top), scale = 1.0, sum;
    DOUBLE l = rect->left, t = rect->top, r = rect->right, b = rect->bottom, k = 0.5522847498307936;
    POINT points[3];
    unsigned int i;
    HRGN result;
    if ((sum = corners[0].x + corners[1].x) > width && sum) scale = min(scale, width / sum);
    if ((sum = corners[3].x + corners[2].x) > width && sum) scale = min(scale, width / sum);
    if ((sum = corners[0].y + corners[3].y) > height && sum) scale = min(scale, height / sum);
    if ((sum = corners[1].y + corners[2].y) > height && sum) scale = min(scale, height / sum);
    for (i = 0; i < 4; ++i) { corners[i].x *= scale; corners[i].y *= scale; }
    if (!BeginPath(dc)) return NULL;
    MoveToEx(dc, lround(l + corners[0].x), lround(t), NULL);
    LineTo(dc, lround(r - corners[1].x), lround(t));
    points[0] = (POINT){lround(r - corners[1].x * (1 - k)), lround(t)};
    points[1] = (POINT){lround(r), lround(t + corners[1].y * (1 - k))};
    points[2] = (POINT){lround(r), lround(t + corners[1].y)}; PolyBezierTo(dc, points, 3);
    LineTo(dc, lround(r), lround(b - corners[2].y));
    points[0] = (POINT){lround(r), lround(b - corners[2].y * (1 - k))};
    points[1] = (POINT){lround(r - corners[2].x * (1 - k)), lround(b)};
    points[2] = (POINT){lround(r - corners[2].x), lround(b)}; PolyBezierTo(dc, points, 3);
    LineTo(dc, lround(l + corners[3].x), lround(b));
    points[0] = (POINT){lround(l + corners[3].x * (1 - k)), lround(b)};
    points[1] = (POINT){lround(l), lround(b - corners[3].y * (1 - k))};
    points[2] = (POINT){lround(l), lround(b - corners[3].y)}; PolyBezierTo(dc, points, 3);
    LineTo(dc, lround(l), lround(t + corners[0].y));
    points[0] = (POINT){lround(l), lround(t + corners[0].y * (1 - k))};
    points[1] = (POINT){lround(l + corners[0].x * (1 - k)), lround(t)};
    points[2] = (POINT){lround(l + corners[0].x), lround(t)}; PolyBezierTo(dc, points, 3);
    CloseFigure(dc);
    if (!EndPath(dc)) { AbortPath(dc); return NULL; }
    result = PathToRegion(dc);
    return result;
}
BOOL xaml_border_regions(HDC dc, const RECT *bounds, CornerRadius radius, Thickness thickness,
                         RECT *inner, HRGN *outside, HRGN *inside, HRGN *ring)
{
    struct corner_size outer[4] = {{radius.top_left, radius.top_left}, {radius.top_right, radius.top_right},
        {radius.bottom_right, radius.bottom_right}, {radius.bottom_left, radius.bottom_left}};
    struct corner_size inset[4];
    *outside = rounded_region(dc, bounds, outer);
    *inner = *bounds; xaml_inset_rect(inner, thickness);
    inset[0] = (struct corner_size){max(0, outer[0].x - thickness.left), max(0, outer[0].y - thickness.top)};
    inset[1] = (struct corner_size){max(0, outer[1].x - thickness.right), max(0, outer[1].y - thickness.top)};
    inset[2] = (struct corner_size){max(0, outer[2].x - thickness.right), max(0, outer[2].y - thickness.bottom)};
    inset[3] = (struct corner_size){max(0, outer[3].x - thickness.left), max(0, outer[3].y - thickness.bottom)};
    *inside = rounded_region(dc, inner, inset);
    *ring = CreateRectRgn(0, 0, 0, 0);
    if (*outside && *inside && *ring && CombineRgn(*ring, *outside, *inside, RGN_DIFF) != ERROR) return TRUE;
    if (*outside) DeleteObject(*outside);
    if (*inside) DeleteObject(*inside);
    if (*ring) DeleteObject(*ring);
    *outside = *inside = *ring = NULL;
    return FALSE;
}
static void draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct border *border = from_border((IBorder *)element->owner);
    struct xaml_element *child = border->child ? xaml_element_from_interface(border->child) : NULL;
    RECT inner = *bounds, edge;
    if (border->corner.top_left || border->corner.top_right || border->corner.bottom_right || border->corner.bottom_left)
    {
        CornerRadius radius = border->corner;
        Thickness thickness = border->thickness;
        struct corner_size outer[4] = {{radius.top_left, radius.top_left}, {radius.top_right, radius.top_right},
            {radius.bottom_right, radius.bottom_right}, {radius.bottom_left, radius.bottom_left}};
        struct corner_size inset[4];
        HRGN outside, inside, ring;
        int saved;
        outside = rounded_region(dc, bounds, outer);
        xaml_inset_rect(&inner, thickness);
        inset[0] = (struct corner_size){max(0, outer[0].x - thickness.left), max(0, outer[0].y - thickness.top)};
        inset[1] = (struct corner_size){max(0, outer[1].x - thickness.right), max(0, outer[1].y - thickness.top)};
        inset[2] = (struct corner_size){max(0, outer[2].x - thickness.right), max(0, outer[2].y - thickness.bottom)};
        inset[3] = (struct corner_size){max(0, outer[3].x - thickness.left), max(0, outer[3].y - thickness.bottom)};
        inside = rounded_region(dc, &inner, inset);
        ring = CreateRectRgn(0, 0, 0, 0);
        if (outside && inside && ring && CombineRgn(ring, outside, inside, RGN_DIFF) != ERROR)
        {
            if ((saved = SaveDC(dc)))
            { ExtSelectClipRgn(dc, outside, RGN_AND); xaml_brush_fill(border->background, dc, bounds); RestoreDC(dc, saved); }
            if ((saved = SaveDC(dc)))
            { ExtSelectClipRgn(dc, ring, RGN_AND); xaml_brush_fill(border->border_brush, dc, bounds); RestoreDC(dc, saved); }
            if (child && (saved = SaveDC(dc)))
            { ExtSelectClipRgn(dc, inside, RGN_AND); xaml_inset_rect(&inner, border->padding); xaml_element_draw(child, dc, &inner); RestoreDC(dc, saved); }
        }
        if (ring) DeleteObject(ring);
        if (inside) DeleteObject(inside);
        if (outside) DeleteObject(outside);
        return;
    }
    xaml_brush_fill(border->background, dc, bounds);
    xaml_inset_rect(&inner, border->thickness);
    edge = (RECT){bounds->left, bounds->top, bounds->right, inner.top}; xaml_brush_fill(border->border_brush, dc, &edge);
    edge = (RECT){bounds->left, inner.bottom, bounds->right, bounds->bottom}; xaml_brush_fill(border->border_brush, dc, &edge);
    edge = (RECT){bounds->left, inner.top, inner.left, inner.bottom}; xaml_brush_fill(border->border_brush, dc, &edge);
    edge = (RECT){inner.right, inner.top, bounds->right, inner.bottom}; xaml_brush_fill(border->border_brush, dc, &edge);
    xaml_inset_rect(&inner, border->padding);
    if (child) xaml_element_draw(child, dc, &inner);
}
static struct xaml_element *hit(struct xaml_element *element, POINT point)
{
    struct border *border = from_border((IBorder *)element->owner);
    struct xaml_element *child = border->child ? xaml_element_from_interface(border->child) : NULL, *hit;
    if (child && (hit = xaml_element_hit_test(child, point))) return hit;
    return border->background ? element : NULL;
}
static void loaded(struct xaml_element *element)
{
    struct border *border = from_border((IBorder *)element->owner);
    if (border->child) xaml_element_loaded(xaml_element_from_interface(border->child));
}
static const struct xaml_element_ops ops = {measure, draw, hit, loaded};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return border_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return border_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return border_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct border *border;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(border = calloc(1, sizeof(*border)))) return E_OUTOFMEMORY;
    border->iface.lpVtbl = &border_vtbl;
    if (FAILED(hr = weak_reference_source_init(&border->weak_source, (IUnknown *)&border->iface))) { free(border); return hr; }
    xaml_element_init(&border->element, (IInspectable *)&border->iface, &ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&border->iface, &border->element,
            &border->framework_inner, &border->framework, &border->dependency)))
    { weak_reference_strong_release(&border->weak_source); free(border); return hr; }
    *out = (IInspectable *)&border->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_border_factory = &factory;
