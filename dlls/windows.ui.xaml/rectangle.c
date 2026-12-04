/* Windows.UI.Xaml.Shapes.Rectangle. */
#include "private.h"
#include "weakref.h"
#include <math.h>
#include <stdlib.h>

struct rectangle
{
    IRectangle iface;
    IShape shape;
    struct xaml_element element;
    struct weak_reference_source weak;
    IInspectable *framework_inner, *framework, *dependency, *fill, *stroke;
    DOUBLE radius_x, radius_y, thickness;
};
static struct rectangle *from_rect(IRectangle *iface) { return CONTAINING_RECORD(iface, struct rectangle, iface); }
static HRESULT WINAPI rect_query(IRectangle *iface, REFIID iid, void **out)
{
    struct rectangle *rect = from_rect(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IRectangle)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IShape)) *out = &rect->shape;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &rect->weak.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = rect->framework;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3)) || IsEqualGUID(iid, &xaml_iid_dependency_object2))
        return IInspectable_QueryInterface(rect->framework_inner, iid, out);
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = rect->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &rect->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &rect->element.ui4;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &rect->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &rect->element.ui7;
    else return E_NOINTERFACE;
    IRectangle_AddRef(iface); return S_OK;
}
static ULONG WINAPI rect_addref(IRectangle *iface) { return weak_reference_strong_add_ref(&from_rect(iface)->weak); }
static ULONG WINAPI rect_release(IRectangle *iface)
{
    struct rectangle *rect = from_rect(iface);
    ULONG ref = weak_reference_strong_release(&rect->weak);
    if (!ref)
    {
        if (rect->fill) IInspectable_Release(rect->fill);
        if (rect->stroke) IInspectable_Release(rect->stroke);
        if (rect->framework_inner) IInspectable_Release(rect->framework_inner);
        xaml_element_cleanup(&rect->element);
        free(rect);
    }
    return ref;
}
static HRESULT WINAPI rect_iids(IRectangle *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI rect_name(IRectangle *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Shapes.Rectangle"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI rect_trust(IRectangle *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI get_rx(IRectangle *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_rect(iface)->radius_x; return S_OK; }
static HRESULT WINAPI set_rx(IRectangle *iface, DOUBLE value) { if (!isfinite(value) || value < 0) return E_INVALIDARG; from_rect(iface)->radius_x = value; xaml_element_invalidate(&from_rect(iface)->element); return S_OK; }
static HRESULT WINAPI get_ry(IRectangle *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_rect(iface)->radius_y; return S_OK; }
static HRESULT WINAPI set_ry(IRectangle *iface, DOUBLE value) { if (!isfinite(value) || value < 0) return E_INVALIDARG; from_rect(iface)->radius_y = value; xaml_element_invalidate(&from_rect(iface)->element); return S_OK; }
static const IRectangleVtbl rect_vtbl = {rect_query, rect_addref, rect_release, rect_iids, rect_name, rect_trust, get_rx, set_rx, get_ry, set_ry};
DEFINE_IINSPECTABLE_(shape, IShape, struct rectangle, from_shape, shape, &impl->iface)
static HRESULT get_brush(IInspectable *brush, IInspectable **out) { if (!out) return E_POINTER; *out = brush; if (brush) IInspectable_AddRef(brush); return S_OK; }
static HRESULT set_brush(struct rectangle *rect, IInspectable **slot, IInspectable *value)
{
    IBrush *brush;
    HRESULT hr;
    if (value) { if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr; IBrush_Release(brush); IInspectable_AddRef(value); }
    if (*slot) IInspectable_Release(*slot);
    *slot = value; xaml_element_invalidate(&rect->element); return S_OK;
}
static HRESULT WINAPI get_fill(IShape *iface, IInspectable **out) { return get_brush(from_shape(iface)->fill, out); }
static HRESULT WINAPI set_fill(IShape *iface, IInspectable *value) { struct rectangle *rect = from_shape(iface); return set_brush(rect, &rect->fill, value); }
static HRESULT WINAPI get_stroke(IShape *iface, IInspectable **out) { return get_brush(from_shape(iface)->stroke, out); }
static HRESULT WINAPI set_stroke(IShape *iface, IInspectable *value) { struct rectangle *rect = from_shape(iface); return set_brush(rect, &rect->stroke, value); }
static HRESULT WINAPI get_thickness(IShape *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_shape(iface)->thickness; return S_OK; }
static HRESULT WINAPI set_thickness(IShape *iface, DOUBLE value) { if (!isfinite(value) || value < 0) return E_INVALIDARG; from_shape(iface)->thickness = value; xaml_element_invalidate(&from_shape(iface)->element); return S_OK; }
static HRESULT WINAPI stub_get_double(IShape *iface, DOUBLE *out) { return E_NOTIMPL; }
static HRESULT WINAPI stub_put_double(IShape *iface, DOUBLE value) { return E_NOTIMPL; }
static HRESULT WINAPI stub_get_int(IShape *iface, INT32 *out) { return E_NOTIMPL; }
static HRESULT WINAPI stub_put_int(IShape *iface, INT32 value) { return E_NOTIMPL; }
static HRESULT WINAPI stub_get_object(IShape *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI stub_put_object(IShape *iface, IInspectable *value) { return E_NOTIMPL; }
static const IShapeVtbl shape_vtbl = {shape_QueryInterface, shape_AddRef, shape_Release, shape_GetIids, shape_GetRuntimeClassName, shape_GetTrustLevel,
    get_fill, set_fill, get_stroke, set_stroke, stub_get_double, stub_put_double, get_thickness, set_thickness,
    stub_get_int, stub_put_int, stub_get_int, stub_put_int, stub_get_int, stub_put_int,
    stub_get_double, stub_put_double, stub_get_int, stub_put_int, stub_get_object, stub_put_object,
    stub_get_int, stub_put_int, stub_get_object};
static LONG measure(struct xaml_element *element, HDC dc, LONG width) { return 0; }
static void draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct rectangle *rect = from_rect((IRectangle *)element->owner);
    RECT inner = *bounds;
    int saved = SaveDC(dc), width = (int)ceil(rect->thickness);
    HRGN region = CreateRoundRectRgn(bounds->left, bounds->top, bounds->right + 1, bounds->bottom + 1,
            (int)(2 * rect->radius_x), (int)(2 * rect->radius_y));
    if (region) { ExtSelectClipRgn(dc, region, RGN_AND); DeleteObject(region); }
    if (rect->stroke && width > 0) xaml_brush_fill(rect->stroke, dc, bounds);
    if (rect->stroke) InflateRect(&inner, -width, -width);
    if (rect->fill && inner.right > inner.left && inner.bottom > inner.top) xaml_brush_fill(rect->fill, dc, &inner);
    if (saved) RestoreDC(dc, saved);
}
static const struct xaml_element_ops ops = {measure, draw, NULL, NULL};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return rect_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return rect_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return rect_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct rectangle *rect;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(rect = calloc(1, sizeof(*rect)))) return E_OUTOFMEMORY;
    rect->iface.lpVtbl = &rect_vtbl; rect->shape.lpVtbl = &shape_vtbl; rect->thickness = 1;
    if (FAILED(hr = weak_reference_source_init(&rect->weak, (IUnknown *)&rect->iface))) { free(rect); return hr; }
    xaml_element_init(&rect->element, (IInspectable *)&rect->iface, &ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&rect->iface, &rect->element,
            &rect->framework_inner, &rect->framework, &rect->dependency)))
    { weak_reference_strong_release(&rect->weak); free(rect); return hr; }
    *out = (IInspectable *)&rect->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_rectangle_factory = &factory;
