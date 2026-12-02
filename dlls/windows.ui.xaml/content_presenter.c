/* Windows.UI.Xaml.Controls.ContentPresenter. */
#include "private.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
#include "weakref.h"
#include <math.h>
#include <stdlib.h>

struct presenter
{
    IContentPresenter iface;
    IContentPresenter4 presenter4;
    IContentPresenter5 presenter5;
    struct weak_reference_source weak;
    struct xaml_element element;
    IInspectable *inner, *framework, *dependency, *content, *content_ui, *background, *foreground, *border_brush, *background_transition, *font_family;
    IWeakReference *background_owner;
    __x_ABI_CWine_CXaml_CXamlThickness padding, border;
    __x_ABI_CWine_CXaml_CXamlCornerRadius corner;
    INT32 horizontal, vertical, background_sizing;
    BOOL bind_background, bind_foreground, bind_sizing, bind_border_brush, bind_border, bind_corner, bind_padding, bind_horizontal, bind_vertical, bind_content, bind_content_template, bind_content_selector, bind_content_transitions;
    BOOL bind_font_size, bind_font_family, bind_font_weight;
    DOUBLE font_size;
    __x_ABI_CWine_CXaml_CXamlFontWeight font_weight;
};
static struct presenter *from_presenter(IContentPresenter *iface) { return CONTAINING_RECORD(iface, struct presenter, iface); }
static HRESULT WINAPI presenter_query(IContentPresenter *iface, REFIID iid, void **out)
{
    struct presenter *p = from_presenter(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IContentPresenter)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IContentPresenter4)) *out = &p->presenter4;
    else if (IsEqualGUID(iid, &IID_IContentPresenter5)) *out = &p->presenter5;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &p->weak.IWeakReferenceSource_iface;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(p->inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = p->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(p->inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = p->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &p->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &p->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &p->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &p->element.ui7;
    else return E_NOINTERFACE;
    IContentPresenter_AddRef(iface); return S_OK;
}
static ULONG WINAPI presenter_addref(IContentPresenter *iface) { return weak_reference_strong_add_ref(&from_presenter(iface)->weak); }
static ULONG WINAPI presenter_release(IContentPresenter *iface)
{
    struct presenter *p = from_presenter(iface);
    ULONG ref = weak_reference_strong_release(&p->weak);
    if (!ref)
    {
        if (p->content_ui)
        {
            struct xaml_element *child = xaml_element_from_interface(p->content_ui);
            if (child && child->parent == &p->element) child->parent = NULL;
            IInspectable_Release(p->content_ui);
        }
        if (p->content) IInspectable_Release(p->content);
        if (p->background) IInspectable_Release(p->background);
        if (p->foreground) IInspectable_Release(p->foreground);
        if (p->border_brush) IInspectable_Release(p->border_brush);
        if (p->background_transition) IInspectable_Release(p->background_transition);
        if (p->font_family) IInspectable_Release(p->font_family);
        if (p->background_owner) IWeakReference_Release(p->background_owner);
        if (p->inner) IInspectable_Release(p->inner);
        xaml_element_cleanup(&p->element); free(p);
    }
    return ref;
}
static HRESULT WINAPI presenter_iids(IContentPresenter *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI presenter_name(IContentPresenter *iface, HSTRING *out)
{ static const WCHAR value[] = L"Windows.UI.Xaml.Controls.ContentPresenter"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value) - 1, out); }
static HRESULT WINAPI presenter_trust(IContentPresenter *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI get_content(IContentPresenter *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_presenter(iface)->content; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI set_content(IContentPresenter *iface, IInspectable *value)
{
    struct presenter *p = from_presenter(iface);
    IInspectable *old = p->content, *ui = NULL, *old_ui = p->content_ui;
    struct xaml_element *child = NULL, *old_child, *ancestor, *top;
    IPropertyValue *property = NULL;
    PropertyType type;
    HRESULT hr;
    if (value == old) return S_OK;
    if (value && SUCCEEDED(IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&ui)))
    {
        child = xaml_element_from_interface(ui);
        if (!child) { IInspectable_Release(ui); return E_NOINTERFACE; }
        for (ancestor = &p->element; ancestor && ancestor != child; ancestor = ancestor->parent) ;
        if (ancestor || child->parent || child->hwnd) { IInspectable_Release(ui); return E_INVALIDARG; }
    }
    else if (value)
    {
        if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property)))
        { TRACE("content %p does not expose IPropertyValue: %#lx\n", value, hr); return E_NOTIMPL; }
        hr = IPropertyValue_get_Type(property, &type);
        IPropertyValue_Release(property);
        if (FAILED(hr)) return hr;
        if (type != PropertyType_String && type != PropertyType_Char16)
        { TRACE("unsupported content property type %u\n", type); return E_NOTIMPL; }
    }
    if (value) IInspectable_AddRef(value);
    if (old_ui)
    {
        old_child = xaml_element_from_interface(old_ui);
        if (old_child && old_child->parent == &p->element) old_child->parent = NULL;
    }
    if (child) child->parent = &p->element;
    p->content = value; p->content_ui = ui;
    for (top = &p->element; top->parent; top = top->parent) ;
    if (child && top->hwnd) xaml_element_loaded(child);
    if (old_ui) IInspectable_Release(old_ui);
    if (old) IInspectable_Release(old);
    xaml_element_invalidate(&p->element); return S_OK;
}
#define STUB(type, name) \
static HRESULT WINAPI get_##name(IContentPresenter *iface, type *out) { return E_NOTIMPL; } \
static HRESULT WINAPI set_##name(IContentPresenter *iface, type value) { return E_NOTIMPL; }
STUB(IInspectable *, object)
STUB(INT32, integer)
#undef STUB
static HRESULT WINAPI get_empty(IContentPresenter *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI set_empty(IContentPresenter *iface, IInspectable *value) { return value ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI get_size(IContentPresenter *iface, DOUBLE *out)
{ if (!out) return E_POINTER; *out = from_presenter(iface)->font_size; return S_OK; }
static HRESULT WINAPI set_size(IContentPresenter *iface, DOUBLE value)
{ if (!isfinite(value) || value <= 0) return E_INVALIDARG; from_presenter(iface)->font_size = value; xaml_element_invalidate(&from_presenter(iface)->element); return S_OK; }
static HRESULT WINAPI get_family(IContentPresenter *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_presenter(iface)->font_family; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI set_family(IContentPresenter *iface, IInspectable *value)
{ struct presenter *p=from_presenter(iface); IFontFamily *font; IInspectable *old=p->font_family; HRESULT hr; if (value && FAILED(hr=IInspectable_QueryInterface(value,&IID_IFontFamily,(void **)&font))) return hr; if (value) { IFontFamily_Release(font); IInspectable_AddRef(value); } p->font_family=value; if (old) IInspectable_Release(old); xaml_element_invalidate(&p->element); return S_OK; }
static HRESULT WINAPI get_weight(IContentPresenter *iface, __x_ABI_CWine_CXaml_CXamlFontWeight *out)
{ if (!out) return E_POINTER; *out = from_presenter(iface)->font_weight; return S_OK; }
static HRESULT WINAPI set_weight(IContentPresenter *iface, __x_ABI_CWine_CXaml_CXamlFontWeight value)
{ if (value.weight > 999) return E_INVALIDARG; from_presenter(iface)->font_weight = value; xaml_element_invalidate(&from_presenter(iface)->element); return S_OK; }
static const IContentPresenterVtbl presenter_vtbl = {presenter_query, presenter_addref, presenter_release, presenter_iids, presenter_name, presenter_trust,
    get_content, set_content, get_empty, set_empty, get_empty, set_empty, get_empty, set_empty,
    get_size, set_size, get_family, set_family, get_weight, set_weight, get_integer, set_integer,
    get_integer, set_integer, get_integer, set_integer, get_object, set_object};
DEFINE_IINSPECTABLE_(presenter4, IContentPresenter4, struct presenter, from_presenter4, presenter4, &impl->iface)
#define STUB4(type, name) \
static HRESULT WINAPI get4_##name(IContentPresenter4 *iface, type *out) { return E_NOTIMPL; } \
static HRESULT WINAPI set4_##name(IContentPresenter4 *iface, type value) { return E_NOTIMPL; }
STUB4(INT32, integer)
STUB4(DOUBLE, dbl)
#undef STUB4
static HRESULT get_brush(IInspectable *brush, IInspectable **out)
{ if (!out) return E_POINTER; *out = brush; if (brush) IInspectable_AddRef(brush); return S_OK; }
static HRESULT set_brush(struct presenter *p, IInspectable **slot, IInspectable *value)
{
    IInspectable *old = *slot;
    IBrush *brush;
    HRESULT hr;
    if (value == old) return S_OK;
    if (value)
    {
        if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr;
        IBrush_Release(brush); IInspectable_AddRef(value);
    }
    *slot = value; if (old) IInspectable_Release(old); xaml_element_invalidate(&p->element); return S_OK;
}
static HRESULT WINAPI get4_background(IContentPresenter4 *iface, IInspectable **out)
{ return get_brush(from_presenter4(iface)->background, out); }
static HRESULT WINAPI set4_background(IContentPresenter4 *iface, IInspectable *value)
{ struct presenter *p = from_presenter4(iface); return set_brush(p, &p->background, value); }
static HRESULT WINAPI get4_border_brush(IContentPresenter4 *iface, IInspectable **out)
{ return get_brush(from_presenter4(iface)->border_brush, out); }
static HRESULT WINAPI set4_border_brush(IContentPresenter4 *iface, IInspectable *value)
{ struct presenter *p = from_presenter4(iface); return set_brush(p, &p->border_brush, value); }
typedef __x_ABI_CWine_CXaml_CXamlThickness Thickness;
typedef __x_ABI_CWine_CXaml_CXamlCornerRadius CornerRadius;
static BOOL valid_thickness(Thickness v)
{ return isfinite(v.left) && isfinite(v.top) && isfinite(v.right) && isfinite(v.bottom) && v.left >= 0 && v.top >= 0 && v.right >= 0 && v.bottom >= 0; }
static HRESULT WINAPI get4_padding(IContentPresenter4 *iface, Thickness *out)
{ if (!out) return E_POINTER; *out = from_presenter4(iface)->padding; return S_OK; }
static HRESULT WINAPI set4_padding(IContentPresenter4 *iface, Thickness value)
{ struct presenter *p = from_presenter4(iface); if (!isfinite(value.left) || !isfinite(value.top) || !isfinite(value.right) || !isfinite(value.bottom)) return E_INVALIDARG; p->padding = value; xaml_element_invalidate(&p->element); return S_OK; }
static HRESULT WINAPI get4_border(IContentPresenter4 *iface, Thickness *out)
{ if (!out) return E_POINTER; *out = from_presenter4(iface)->border; return S_OK; }
static HRESULT WINAPI set4_border(IContentPresenter4 *iface, Thickness value)
{ struct presenter *p = from_presenter4(iface); if (!valid_thickness(value)) return E_INVALIDARG; p->border = value; xaml_element_invalidate(&p->element); return S_OK; }
static HRESULT WINAPI get4_corner(IContentPresenter4 *iface, CornerRadius *out)
{ if (!out) return E_POINTER; *out = from_presenter4(iface)->corner; return S_OK; }
static HRESULT WINAPI set4_corner(IContentPresenter4 *iface, CornerRadius value)
{
    struct presenter *p = from_presenter4(iface);
    if (!isfinite(value.top_left) || !isfinite(value.top_right) || !isfinite(value.bottom_right) || !isfinite(value.bottom_left) ||
        value.top_left < 0 || value.top_right < 0 || value.bottom_right < 0 || value.bottom_left < 0) return E_INVALIDARG;
    if (memcmp(&p->corner, &value, sizeof(value))) { p->corner = value; xaml_element_invalidate(&p->element); }
    return S_OK;
}
static HRESULT WINAPI get4_horizontal(IContentPresenter4 *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_presenter4(iface)->horizontal; return S_OK; }
static HRESULT WINAPI set4_horizontal(IContentPresenter4 *iface, INT32 value)
{ struct presenter *p = from_presenter4(iface); if (value < 0 || value > 3) return E_INVALIDARG; p->horizontal = value; xaml_element_invalidate(&p->element); return S_OK; }
static HRESULT WINAPI get4_vertical(IContentPresenter4 *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_presenter4(iface)->vertical; return S_OK; }
static HRESULT WINAPI set4_vertical(IContentPresenter4 *iface, INT32 value)
{ struct presenter *p = from_presenter4(iface); if (value < 0 || value > 3) return E_INVALIDARG; p->vertical = value; xaml_element_invalidate(&p->element); return S_OK; }
static const IContentPresenter4Vtbl presenter4_vtbl = {presenter4_QueryInterface, presenter4_AddRef, presenter4_Release,
    presenter4_GetIids, presenter4_GetRuntimeClassName, presenter4_GetTrustLevel,
    get4_integer, set4_integer, get4_integer, set4_integer, get4_integer, set4_integer, get4_dbl, set4_dbl,
    get4_border_brush, set4_border_brush, get4_border, set4_border, get4_corner, set4_corner,
    get4_padding, set4_padding, get4_background, set4_background, get4_horizontal, set4_horizontal, get4_vertical, set4_vertical};
DEFINE_IINSPECTABLE_(presenter5, IContentPresenter5, struct presenter, from_presenter5, presenter5, &impl->iface)
static HRESULT WINAPI get5_transition(IContentPresenter5 *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_presenter5(iface)->background_transition; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI set5_transition(IContentPresenter5 *iface, IInspectable *value) { struct presenter *p = from_presenter5(iface); IInspectable *old = p->background_transition; if (value) IInspectable_AddRef(value); p->background_transition = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI get5_sizing(IContentPresenter5 *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_presenter5(iface)->background_sizing; return S_OK; }
static HRESULT WINAPI set5_sizing(IContentPresenter5 *iface, INT32 value)
{
    struct presenter *p = from_presenter5(iface);
    if (value < 0 || value > 1) return E_INVALIDARG;
    if (p->background_sizing != value) { p->background_sizing = value; xaml_element_invalidate(&p->element); }
    return S_OK;
}
static const IContentPresenter5Vtbl presenter5_vtbl = {presenter5_QueryInterface, presenter5_AddRef, presenter5_Release,
    presenter5_GetIids, presenter5_GetRuntimeClassName, presenter5_GetTrustLevel,
    get5_transition, set5_transition, get5_sizing, set5_sizing};
static HRESULT update_background_binding(struct presenter *p)
{
    IInspectable *owner = NULL, *brush = NULL;
    IControl *control = NULL;
    IControl7 *control7 = NULL;
    IContentControl *content_control = NULL;
    IInspectable *content = NULL;
    INT32 sizing = 0, horizontal = 0, vertical = 0;
    Thickness border = {0}, padding = {0};
    CornerRadius corner = {0};
    DOUBLE font_size;
    __x_ABI_CWine_CXaml_CXamlFontWeight font_weight;
    HRESULT hr;
    if (!p->background_owner) return S_OK;
    hr = IWeakReference_Resolve(p->background_owner, &IID_IInspectable, &owner);
    if (SUCCEEDED(hr) && owner && (p->bind_background || p->bind_foreground)) hr = IInspectable_QueryInterface(owner, &IID_IControl, (void **)&control);
    if (SUCCEEDED(hr) && control && p->bind_background) hr = IControl_get_Background(control, &brush);
    if (SUCCEEDED(hr) && p->bind_background) hr = set_brush(p, &p->background, brush);
    if (brush) { IInspectable_Release(brush); brush = NULL; }
    if (SUCCEEDED(hr) && control && p->bind_foreground) hr = IControl_get_Foreground(control, &brush);
    if (SUCCEEDED(hr) && p->bind_foreground) hr = set_brush(p, &p->foreground, brush);
    if (SUCCEEDED(hr) && owner && p->bind_sizing) hr = IInspectable_QueryInterface(owner, &IID_IControl7, (void **)&control7);
    if (SUCCEEDED(hr) && control7) hr = IControl7_get_BackgroundSizing(control7, &sizing);
    if (SUCCEEDED(hr) && p->bind_sizing) hr = set5_sizing(&p->presenter5, sizing);
    if (SUCCEEDED(hr) && owner && !control && (p->bind_border_brush || p->bind_border || p->bind_padding || p->bind_horizontal || p->bind_vertical || p->bind_font_size || p->bind_font_family || p->bind_font_weight))
        hr = IInspectable_QueryInterface(owner, &IID_IControl, (void **)&control);
    if (brush) { IInspectable_Release(brush); brush = NULL; }
    if (SUCCEEDED(hr) && control && p->bind_border_brush) hr = IControl_get_BorderBrush(control, &brush);
    if (SUCCEEDED(hr) && p->bind_border_brush) hr = set_brush(p, &p->border_brush, brush);
    if (SUCCEEDED(hr) && control && p->bind_border) hr = IControl_get_BorderThickness(control, &border);
    if (SUCCEEDED(hr) && p->bind_border && memcmp(&p->border, &border, sizeof(border))) hr = set4_border(&p->presenter4, border);
    if (SUCCEEDED(hr) && owner && !control7 && p->bind_corner) hr = IInspectable_QueryInterface(owner, &IID_IControl7, (void **)&control7);
    if (SUCCEEDED(hr) && control7 && p->bind_corner) hr = IControl7_get_CornerRadius(control7, &corner);
    if (SUCCEEDED(hr) && p->bind_corner) hr = set4_corner(&p->presenter4, corner);
    if (SUCCEEDED(hr) && control && p->bind_padding) hr = IControl_get_Padding(control, &padding);
    if (SUCCEEDED(hr) && p->bind_padding && memcmp(&p->padding, &padding, sizeof(padding))) hr = set4_padding(&p->presenter4, padding);
    if (SUCCEEDED(hr) && control && p->bind_horizontal) hr = IControl_get_HorizontalContentAlignment(control, &horizontal);
    if (SUCCEEDED(hr) && p->bind_horizontal && p->horizontal != horizontal) hr = set4_horizontal(&p->presenter4, horizontal);
    if (SUCCEEDED(hr) && control && p->bind_vertical) hr = IControl_get_VerticalContentAlignment(control, &vertical);
    if (SUCCEEDED(hr) && p->bind_vertical && p->vertical != vertical) hr = set4_vertical(&p->presenter4, vertical);
    if (SUCCEEDED(hr) && control && p->bind_font_size) hr = IControl_get_FontSize(control, &font_size);
    if (SUCCEEDED(hr) && p->bind_font_size && p->font_size != font_size) hr = set_size(&p->iface, font_size);
    if (SUCCEEDED(hr) && control && p->bind_font_family) hr = IControl_get_FontFamily(control, &content);
    if (SUCCEEDED(hr) && p->bind_font_family && p->font_family != content) hr = set_family(&p->iface, content);
    if (content) { IInspectable_Release(content); content = NULL; }
    if (SUCCEEDED(hr) && control && p->bind_font_weight) hr = IControl_get_FontWeight(control, &font_weight);
    if (SUCCEEDED(hr) && p->bind_font_weight && p->font_weight.weight != font_weight.weight) hr = set_weight(&p->iface, font_weight);
    if (SUCCEEDED(hr) && owner && p->bind_content) hr = IInspectable_QueryInterface(owner, &IID_IContentControl, (void **)&content_control);
    if (SUCCEEDED(hr) && content_control) hr = IContentControl_get_Content(content_control, &content);
    if (SUCCEEDED(hr) && p->bind_content) hr = set_content(&p->iface, content);
    if (content) { IInspectable_Release(content); content = NULL; }
    if (SUCCEEDED(hr) && owner && !content_control && (p->bind_content_template || p->bind_content_selector || p->bind_content_transitions))
        hr = IInspectable_QueryInterface(owner, &IID_IContentControl, (void **)&content_control);
    if (SUCCEEDED(hr) && content_control && p->bind_content_template) hr = IContentControl_get_ContentTemplate(content_control, &content);
    if (SUCCEEDED(hr) && p->bind_content_template) hr = set_empty(&p->iface, content);
    if (content) { IInspectable_Release(content); content = NULL; }
    if (SUCCEEDED(hr) && content_control && p->bind_content_selector) hr = IContentControl_get_ContentTemplateSelector(content_control, &content);
    if (SUCCEEDED(hr) && p->bind_content_selector) hr = set_empty(&p->iface, content);
    if (content) { IInspectable_Release(content); content = NULL; }
    if (SUCCEEDED(hr) && content_control && p->bind_content_transitions) hr = IContentControl_get_ContentTransitions(content_control, &content);
    if (SUCCEEDED(hr) && p->bind_content_transitions) hr = set_empty(&p->iface, content);
    if (content) IInspectable_Release(content);
    if (content_control) IContentControl_Release(content_control);
    if (control7) IControl7_Release(control7);
    if (brush) IInspectable_Release(brush);
    if (control) IControl_Release(control);
    if (owner) IInspectable_Release(owner);
    return hr;
}
HRESULT xaml_content_presenter_bind(IInspectable *target, IInspectable *owner, HSTRING target_name, HSTRING source_name)
{
    IContentPresenter *iface;
    IWeakReferenceSource *source;
    IWeakReference *weak = NULL, *old;
    struct presenter *p;
    BOOL background, foreground, sizing, border_brush, border, corner, padding, horizontal, vertical, content, content_template, content_selector, content_transitions, font_size, font_family, font_weight;
    BOOL old_background, old_foreground, old_sizing, old_border_brush, old_border, old_corner, old_padding, old_horizontal, old_vertical, old_content, old_content_template, old_content_selector, old_content_transitions, old_font_size, old_font_family, old_font_weight;
    HRESULT hr;
    if (!target || !owner) return E_INVALIDARG;
    if (wcscmp(WindowsGetStringRawBuffer(target_name, NULL), WindowsGetStringRawBuffer(source_name, NULL))) return E_NOTIMPL;
    background = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Background");
    foreground = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Foreground");
    sizing = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"BackgroundSizing");
    border_brush = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"BorderBrush");
    border = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"BorderThickness");
    corner = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"CornerRadius");
    padding = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Padding");
    horizontal = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"HorizontalContentAlignment");
    vertical = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalContentAlignment");
    content = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Content");
    content_template = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"ContentTemplate");
    content_selector = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"ContentTemplateSelector");
    content_transitions = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"ContentTransitions");
    font_size = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"FontSize");
    font_family = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"FontFamily");
    font_weight = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"FontWeight");
    if (!background && !foreground && !sizing && !border_brush && !border && !corner && !padding && !horizontal && !vertical && !content && !content_template && !content_selector && !content_transitions && !font_size && !font_family && !font_weight) return E_NOTIMPL;
    if (FAILED(hr = IInspectable_QueryInterface(target, &IID_IContentPresenter, (void **)&iface))) return hr;
    if (iface->lpVtbl != &presenter_vtbl) { IContentPresenter_Release(iface); return E_NOTIMPL; }
    p = from_presenter(iface);
    if (p->background_owner)
    {
        IInspectable *previous_owner = NULL;
        IUnknown *previous_identity = NULL, *identity = NULL;
        hr = IWeakReference_Resolve(p->background_owner, &IID_IInspectable, &previous_owner);
        if (SUCCEEDED(hr) && previous_owner) hr = IInspectable_QueryInterface(previous_owner, &IID_IUnknown, (void **)&previous_identity);
        if (SUCCEEDED(hr) && previous_owner) hr = IInspectable_QueryInterface(owner, &IID_IUnknown, (void **)&identity);
        if (SUCCEEDED(hr) && previous_owner && previous_identity != identity) hr = E_INVALIDARG;
        if (identity) IUnknown_Release(identity);
        if (previous_identity) IUnknown_Release(previous_identity);
        if (previous_owner) IInspectable_Release(previous_owner);
        if (FAILED(hr)) { IContentPresenter_Release(iface); return hr; }
    }
    hr = IInspectable_QueryInterface(owner, &IID_IWeakReferenceSource, (void **)&source);
    if (SUCCEEDED(hr)) { hr = IWeakReferenceSource_GetWeakReference(source, &weak); IWeakReferenceSource_Release(source); }
    if (SUCCEEDED(hr))
    {
        old = p->background_owner; old_background = p->bind_background; old_foreground = p->bind_foreground; old_sizing = p->bind_sizing;
        old_border_brush = p->bind_border_brush; old_border = p->bind_border; old_corner = p->bind_corner; old_padding = p->bind_padding; old_horizontal = p->bind_horizontal; old_vertical = p->bind_vertical; old_content = p->bind_content;
        old_content_template = p->bind_content_template; old_content_selector = p->bind_content_selector; old_content_transitions = p->bind_content_transitions;
        old_font_size = p->bind_font_size; old_font_family = p->bind_font_family; old_font_weight = p->bind_font_weight;
        p->background_owner = weak;
        if (background) p->bind_background = TRUE;
        if (foreground) p->bind_foreground = TRUE;
        if (sizing) p->bind_sizing = TRUE;
        if (border_brush) p->bind_border_brush = TRUE;
        if (border) p->bind_border = TRUE;
        if (corner) p->bind_corner = TRUE;
        if (padding) p->bind_padding = TRUE;
        if (horizontal) p->bind_horizontal = TRUE;
        if (vertical) p->bind_vertical = TRUE;
        if (content) p->bind_content = TRUE;
        if (content_template) p->bind_content_template = TRUE;
        if (content_selector) p->bind_content_selector = TRUE;
        if (content_transitions) p->bind_content_transitions = TRUE;
        if (font_size) p->bind_font_size = TRUE;
        if (font_family) p->bind_font_family = TRUE;
        if (font_weight) p->bind_font_weight = TRUE;
        hr = update_background_binding(p);
        if (FAILED(hr)) { p->background_owner = old; p->bind_background = old_background; p->bind_foreground = old_foreground; p->bind_sizing = old_sizing;
            p->bind_border_brush = old_border_brush; p->bind_border = old_border; p->bind_corner = old_corner; p->bind_padding = old_padding; p->bind_horizontal = old_horizontal; p->bind_vertical = old_vertical; p->bind_content = old_content;
            p->bind_content_template = old_content_template; p->bind_content_selector = old_content_selector;
            p->bind_content_transitions = old_content_transitions; p->bind_font_size = old_font_size; p->bind_font_family = old_font_family; p->bind_font_weight = old_font_weight; IWeakReference_Release(weak); }
        else if (old) IWeakReference_Release(old);
    }
    IContentPresenter_Release(iface);
    return hr;
}
static HSTRING presenter_font_name(struct presenter *p)
{
    IInspectable *owner = NULL, *family_object = NULL;
    IControl *control = NULL;
    IFontFamily *family = NULL;
    HSTRING name = NULL;
    if (p->font_family) { family_object=p->font_family; IInspectable_AddRef(family_object); }
    else if (p->background_owner && SUCCEEDED(IWeakReference_Resolve(p->background_owner,&IID_IInspectable,&owner)) && owner &&
             SUCCEEDED(IInspectable_QueryInterface(owner,&IID_IControl,(void **)&control)))
        IControl_get_FontFamily(control,&family_object);
    if (family_object && SUCCEEDED(IInspectable_QueryInterface(family_object,&IID_IFontFamily,(void **)&family)))
    { xaml_font_family_get_face(family,&name); IFontFamily_Release(family); }
    if (family_object) IInspectable_Release(family_object);
    if (control) IControl_Release(control);
    if (owner) IInspectable_Release(owner);
    return name;
}
static LONG measure(struct xaml_element *element, HDC dc, LONG width)
{
    struct presenter *p = from_presenter((IContentPresenter *)element->owner);
    HSTRING family = presenter_font_name(p);
    HFONT font = CreateFontW(-(INT)floor(p->font_size + 0.5), 0, 0, 0, p->font_weight.weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, family ? WindowsGetStringRawBuffer(family,NULL) : L"Segoe UI");
    HFONT previous = font ? SelectObject(dc, font) : NULL;
    TEXTMETRICW metrics;
    LONG height = p->content_ui ? xaml_element_measure(xaml_element_from_interface(p->content_ui), dc, width) :
                  GetTextMetricsW(dc, &metrics) ? metrics.tmHeight : 0;
    if (previous) SelectObject(dc, previous);
    if (font) DeleteObject(font);
    WindowsDeleteString(family);
    return height + p->padding.top + p->padding.bottom + p->border.top + p->border.bottom;
}
static void draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct presenter *p = from_presenter((IContentPresenter *)element->owner);
    IPropertyValue *property;
    HSTRING text = NULL;
    RECT rect = *bounds, inner, edge;
    HFONT font, previous;
    HRGN outside = NULL, inside = NULL, ring = NULL;
    int saved = 0, clip = 0;
    BOOL rounded;
    UINT flags = DT_SINGLELINE | DT_NOPREFIX;
    update_background_binding(p);
    rounded = (p->corner.top_left || p->corner.top_right || p->corner.bottom_right || p->corner.bottom_left) &&
            xaml_border_regions(dc, bounds, p->corner, p->border, &inner, &outside, &inside, &ring);
    if (rounded)
    {
        if ((saved = SaveDC(dc)))
        { ExtSelectClipRgn(dc, p->background_sizing ? outside : inside, RGN_AND); xaml_brush_fill(p->background, dc, bounds); RestoreDC(dc, saved); }
        if ((saved = SaveDC(dc)))
        { ExtSelectClipRgn(dc, ring, RGN_AND); xaml_brush_fill(p->border_brush, dc, bounds); RestoreDC(dc, saved); }
        if ((clip = SaveDC(dc))) ExtSelectClipRgn(dc, inside, RGN_AND);
    }
    else
    {
        inner = rect; xaml_inset_rect(&inner, p->border);
        xaml_brush_fill(p->background, dc, p->background_sizing ? &rect : &inner);
        edge = (RECT){rect.left, rect.top, rect.right, inner.top}; xaml_brush_fill(p->border_brush, dc, &edge);
        edge = (RECT){rect.left, inner.bottom, rect.right, rect.bottom}; xaml_brush_fill(p->border_brush, dc, &edge);
        edge = (RECT){rect.left, inner.top, inner.left, inner.bottom}; xaml_brush_fill(p->border_brush, dc, &edge);
        edge = (RECT){inner.right, inner.top, rect.right, inner.bottom}; xaml_brush_fill(p->border_brush, dc, &edge);
    }
    rect = inner; xaml_inset_rect(&rect, p->padding);
    flags |= p->horizontal == 2 ? DT_RIGHT : p->horizontal == 1 || p->horizontal == 3 ? DT_CENTER : DT_LEFT;
    flags |= p->vertical == 2 ? DT_BOTTOM : p->vertical == 1 || p->vertical == 3 ? DT_VCENTER : DT_TOP;
    if (p->content_ui) xaml_element_draw(xaml_element_from_interface(p->content_ui), dc, &rect);
    if (!p->content_ui && p->content && SUCCEEDED(IInspectable_QueryInterface(p->content, &IID_IPropertyValue, (void **)&property)))
    {
        PropertyType type;
        WCHAR character;
        if (SUCCEEDED(IPropertyValue_get_Type(property, &type)))
        {
            if (type == PropertyType_String) IPropertyValue_GetString(property, &text);
            else if (type == PropertyType_Char16 && SUCCEEDED(IPropertyValue_GetChar16(property, &character)))
            { TRACE("drawing character %#x in %s\n", character, wine_dbgstr_rect(&rect)); WindowsCreateString(&character, 1, &text); }
        }
        IPropertyValue_Release(property);
    }
    if (text)
    {
        ISolidColorBrush *solid = NULL;
        HSTRING family = presenter_font_name(p);
        __x_ABI_CWine_CXaml_CXamlColor color;
        COLORREF old_color = GetTextColor(dc);
        font = CreateFontW(-(INT)floor(p->font_size + 0.5), 0, 0, 0, p->font_weight.weight, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, family ? WindowsGetStringRawBuffer(family,NULL) : L"Segoe UI");
        previous = font ? SelectObject(dc, font) : NULL;
        SetBkMode(dc, TRANSPARENT);
        if (p->foreground && SUCCEEDED(IInspectable_QueryInterface(p->foreground, &IID_ISolidColorBrush, (void **)&solid)))
        { if (SUCCEEDED(ISolidColorBrush_get_Color(solid, &color))) SetTextColor(dc, RGB(color.r, color.g, color.b)); ISolidColorBrush_Release(solid); }
        DrawTextW(dc, WindowsGetStringRawBuffer(text, NULL), -1, &rect, flags);
        SetTextColor(dc, old_color);
        if (previous) SelectObject(dc, previous);
        if (font) DeleteObject(font);
        WindowsDeleteString(family);
        WindowsDeleteString(text);
    }
    if (clip) RestoreDC(dc, clip);
    if (outside) DeleteObject(outside);
    if (inside) DeleteObject(inside);
    if (ring) DeleteObject(ring);
}
static struct xaml_element *hit(struct xaml_element *element, POINT point)
{
    struct presenter *p = from_presenter((IContentPresenter *)element->owner);
    struct xaml_element *found = p->content_ui ? xaml_element_hit_test(xaml_element_from_interface(p->content_ui), point) : NULL;
    return found ? found : p->background ? element : NULL;
}
static void loaded(struct xaml_element *element)
{
    struct presenter *p = from_presenter((IContentPresenter *)element->owner);
    if (p->content_ui) xaml_element_loaded(xaml_element_from_interface(p->content_ui));
}
static const struct xaml_element_ops ops = {measure, draw, hit, loaded};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return presenter_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return presenter_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return presenter_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct presenter *p; HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY;
    p->iface.lpVtbl = &presenter_vtbl; p->presenter4.lpVtbl = &presenter4_vtbl; p->presenter5.lpVtbl = &presenter5_vtbl; p->font_size = 14; p->font_weight.weight = 400;
    if (FAILED(hr = weak_reference_source_init(&p->weak, (IUnknown *)&p->iface))) { free(p); return hr; }
    xaml_element_init(&p->element, (IInspectable *)&p->iface, &ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&p->iface, &p->element, &p->inner, &p->framework, &p->dependency)))
    { weak_reference_strong_release(&p->weak); free(p); return hr; }
    *out = (IInspectable *)&p->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_content_presenter_factory = &factory;
