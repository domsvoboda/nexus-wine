/* XAML Frame and application metadata-based page activation. */
#include "private.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct frame
{
    IFrame iface;
    INavigate navigate;
    IFrameworkElement framework;
    IContentControl content_control;
    struct xaml_element element;
    LONG ref;
    IInspectable *content, *framework_inner, *framework_base, *dependency;
    TypeName source;
    INT32 flow_direction, cache_size;
};
static struct frame *from_frame(IFrame *iface) { return CONTAINING_RECORD(iface, struct frame, iface); }
static struct xaml_element *content_element(IInspectable *content)
{
    IInspectable *ui;
    struct xaml_element *element;
    if (!content || FAILED(IInspectable_QueryInterface(content, &xaml_iid_ui_element, (void **)&ui))) return NULL;
    element = xaml_element_from_interface(ui);
    IInspectable_Release(ui);
    return element;
}
static HRESULT WINAPI frame_query(IFrame *iface, REFIID iid, void **out)
{
    struct frame *frame = from_frame(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IFrame)) *out = iface;
    else if (IsEqualGUID(iid, &IID_INavigate)) *out = &frame->navigate;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = frame->framework_base;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = frame->dependency;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3)) || IsEqualGUID(iid, &xaml_iid_dependency_object2))
        return IInspectable_QueryInterface(frame->framework_inner, iid, out);
    else if (IsEqualGUID(iid, &IID_IContentControl)) *out = &frame->content_control;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &frame->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &frame->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &frame->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &frame->element.ui7;
    else return E_NOINTERFACE;
    IFrame_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI frame_addref(IFrame *iface) { return InterlockedIncrement(&from_frame(iface)->ref); }
static ULONG WINAPI frame_release(IFrame *iface)
{
    struct frame *frame = from_frame(iface);
    ULONG ref = InterlockedDecrement(&frame->ref);
    if (!ref)
    {
        struct xaml_element *child = content_element(frame->content);
        if (child && child->parent == &frame->element) child->parent = NULL;
        if (frame->content) IInspectable_Release(frame->content);
        if (frame->framework_inner) IInspectable_Release(frame->framework_inner);
        WindowsDeleteString(frame->source.Name);
        xaml_element_cleanup(&frame->element);
        free(frame);
    }
    return ref;
}
static HRESULT WINAPI frame_iids(IFrame *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI frame_name(IFrame *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Frame"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI frame_trust(IFrame *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI frame_get_cache(IFrame *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_frame(iface)->cache_size; return S_OK; }
static HRESULT WINAPI frame_set_cache(IFrame *iface, INT32 value)
{ if (value < 0) return E_INVALIDARG; from_frame(iface)->cache_size = value; return S_OK; }
static HRESULT WINAPI frame_bool(IFrame *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI frame_get_type(IFrame *iface, TypeName *out)
{ if (!out) return E_POINTER; out->Kind = from_frame(iface)->source.Kind; return WindowsDuplicateString(from_frame(iface)->source.Name, &out->Name); }
static HRESULT WINAPI frame_set_type(IFrame *iface, TypeName type) { return E_NOTIMPL; }
static HRESULT WINAPI frame_depth(IFrame *iface, INT32 *out) { if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI frame_add_event(IFrame *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI frame_remove_event(IFrame *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI frame_move(IFrame *iface) { return E_NOTIMPL; }
static HRESULT set_content(struct frame *frame, IInspectable *value)
{
    struct xaml_element *old = content_element(frame->content), *child = content_element(value);
    if (child && (child->parent || child->hwnd) && child != old) return E_INVALIDARG;
    if (value) IInspectable_AddRef(value);
    if (old && old->parent == &frame->element) old->parent = NULL;
    if (frame->content) IInspectable_Release(frame->content);
    frame->content = value;
    if (child) child->parent = &frame->element;
    xaml_element_invalidate(&frame->element);
    return S_OK;
}
static HRESULT WINAPI frame_navigate(IFrame *iface, TypeName type, IInspectable *parameter, boolean *success)
{
    struct frame *frame = from_frame(iface);
    IXamlMetadataProvider *provider = NULL;
    IXamlType *xaml_type = NULL;
    IInspectable *application = NULL, *page = NULL;
    HRESULT hr;
    if (!success) return E_POINTER;
    *success = FALSE;
    if (!type.Name) return E_INVALIDARG;
    TRACE("navigate to %s\n", debugstr_hstring(type.Name));
    if (FAILED(hr = xaml_lifecycle_get_application(&application)) || !application) return FAILED(hr) ? hr : E_UNEXPECTED;
    hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&provider);
    IInspectable_Release(application);
    if (FAILED(hr)) return hr;
    hr = IXamlMetadataProvider_GetXamlType(provider, type, &xaml_type);
    IXamlMetadataProvider_Release(provider);
    if (FAILED(hr)) return hr;
    if (!xaml_type) return S_OK;
    hr = IXamlType_ActivateInstance(xaml_type, &page);
    TRACE("page activation returned %#lx, page %p\n", hr, page);
    IXamlType_Release(xaml_type);
    if (FAILED(hr)) return hr;
    if (!page) return E_FAIL;
    hr = set_content(frame, page);
    if (SUCCEEDED(hr)) hr = xaml_page_navigated_to(page, type, parameter);
    TRACE("page navigation returned %#lx\n", hr);
    IInspectable_Release(page);
    if (SUCCEEDED(hr))
    {
        WindowsDeleteString(frame->source.Name);
        frame->source.Name = NULL;
        hr = WindowsDuplicateString(type.Name, &frame->source.Name);
        frame->source.Kind = type.Kind;
        if (SUCCEEDED(hr)) *success = TRUE;
    }
    return hr;
}
DEFINE_IINSPECTABLE_(navigate, INavigate, struct frame, from_navigate, navigate, &impl->iface)
static HRESULT WINAPI navigate_to(INavigate *iface, TypeName type, boolean *success)
{
    return frame_navigate(&from_navigate(iface)->iface, type, NULL, success);
}
static const INavigateVtbl navigate_vtbl = {navigate_QueryInterface, navigate_AddRef, navigate_Release,
    navigate_GetIids, navigate_GetRuntimeClassName, navigate_GetTrustLevel, navigate_to};

static HRESULT WINAPI frame_get_state(IFrame *iface, HSTRING *out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI frame_set_state(IFrame *iface, HSTRING value) { return E_NOTIMPL; }
static const IFrameVtbl frame_vtbl = {frame_query, frame_addref, frame_release, frame_iids, frame_name, frame_trust,
    frame_get_cache, frame_set_cache, frame_bool, frame_bool, frame_get_type, frame_get_type, frame_set_type,
    frame_depth, frame_add_event, frame_remove_event, frame_add_event, frame_remove_event, frame_add_event,
    frame_remove_event, frame_add_event, frame_remove_event, frame_move, frame_move, frame_navigate, frame_get_state, frame_set_state};

DEFINE_IINSPECTABLE_(framework, IFrameworkElement, struct frame, from_framework, framework, &impl->iface)
static HRESULT WINAPI framework_get_object(IFrameworkElement *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI framework_set_object(IFrameworkElement *iface, IInspectable *value) { return E_NOTIMPL; }
static HRESULT WINAPI framework_get_string(IFrameworkElement *iface, HSTRING *out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI framework_set_string(IFrameworkElement *iface, HSTRING value) { return E_NOTIMPL; }
static HRESULT WINAPI framework_get_double(IFrameworkElement *iface, DOUBLE *out) { return E_NOTIMPL; }
static HRESULT WINAPI framework_set_double(IFrameworkElement *iface, DOUBLE value) { return E_NOTIMPL; }
static HRESULT WINAPI framework_get_int(IFrameworkElement *iface, INT32 *out) { return E_NOTIMPL; }
static HRESULT WINAPI framework_set_int(IFrameworkElement *iface, INT32 value) { return E_NOTIMPL; }
static HRESULT WINAPI framework_get_margin(IFrameworkElement *iface, __x_ABI_CWine_CXaml_CXamlThickness *out) { return E_NOTIMPL; }
static HRESULT WINAPI framework_set_margin(IFrameworkElement *iface, __x_ABI_CWine_CXaml_CXamlThickness value) { return E_NOTIMPL; }
static HRESULT WINAPI framework_get_flow(IFrameworkElement *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_framework(iface)->flow_direction; return S_OK; }
static HRESULT WINAPI framework_set_flow(IFrameworkElement *iface, INT32 value)
{ if (value < 0 || value > 1) return E_INVALIDARG; from_framework(iface)->flow_direction = value; return S_OK; }
static HRESULT WINAPI framework_add(IFrameworkElement *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI framework_remove(IFrameworkElement *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI framework_find(IFrameworkElement *iface, HSTRING name, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI framework_bind(IFrameworkElement *iface, IInspectable *property, IInspectable *binding) { return E_NOTIMPL; }
static const IFrameworkElementVtbl framework_vtbl = {framework_QueryInterface, framework_AddRef, framework_Release,
    framework_GetIids, framework_GetRuntimeClassName, framework_GetTrustLevel,
    framework_get_object, framework_get_object, framework_set_object, framework_get_object, framework_set_object,
    framework_get_string, framework_set_string, framework_get_double, framework_get_double,
    framework_get_double, framework_set_double, framework_get_double, framework_set_double,
    framework_get_double, framework_set_double, framework_get_double, framework_set_double,
    framework_get_double, framework_set_double, framework_get_double, framework_set_double,
    framework_get_int, framework_set_int, framework_get_int, framework_set_int, framework_get_margin, framework_set_margin,
    framework_get_string, framework_set_string, framework_get_object, framework_get_object, framework_set_object,
    framework_get_object, framework_set_object, framework_get_object, framework_get_flow, framework_set_flow,
    framework_add, framework_remove, framework_add, framework_remove, framework_add, framework_remove,
    framework_add, framework_remove, framework_find, framework_bind};

DEFINE_IINSPECTABLE_(content, IContentControl, struct frame, from_content, content_control, &impl->iface)
static HRESULT WINAPI content_get(IContentControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_content(iface)->content; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI content_set(IContentControl *iface, IInspectable *value) { return set_content(from_content(iface), value); }
static HRESULT WINAPI content_get_stub(IContentControl *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI content_set_stub(IContentControl *iface, IInspectable *value) { return E_NOTIMPL; }
static const IContentControlVtbl content_vtbl = {content_QueryInterface, content_AddRef, content_Release,
    content_GetIids, content_GetRuntimeClassName, content_GetTrustLevel, content_get, content_set,
    content_get_stub, content_set_stub, content_get_stub, content_set_stub, content_get_stub, content_set_stub};
static LONG frame_measure(struct xaml_element *element, HDC dc, LONG width)
{ struct xaml_element *child = content_element(from_frame((IFrame *)element->owner)->content); return child ? xaml_element_measure(child, dc, width) : 0; }
static void frame_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{ struct xaml_element *child = content_element(from_frame((IFrame *)element->owner)->content); if (child) xaml_element_draw(child, dc, bounds); }
static struct xaml_element *frame_hit(struct xaml_element *element, POINT point)
{ struct xaml_element *child = content_element(from_frame((IFrame *)element->owner)->content); return child ? xaml_element_hit_test(child, point) : NULL; }
static void frame_loaded(struct xaml_element *element)
{ struct xaml_element *child = content_element(from_frame((IFrame *)element->owner)->content); if (child) xaml_element_loaded(child); }
static const struct xaml_element_ops frame_ops = {frame_measure, frame_draw, frame_hit, frame_loaded};
static HRESULT create_frame(IInspectable **out)
{
    struct frame *frame;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(frame = calloc(1, sizeof(*frame)))) return E_OUTOFMEMORY;
    frame->iface.lpVtbl = &frame_vtbl; frame->navigate.lpVtbl = &navigate_vtbl;
    frame->framework.lpVtbl = &framework_vtbl;
    frame->content_control.lpVtbl = &content_vtbl; frame->ref = 1;
    xaml_element_init(&frame->element, (IInspectable *)&frame->iface, &frame_ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&frame->iface, &frame->element,
            &frame->framework_inner, &frame->framework_base, &frame->dependency)))
    { xaml_element_cleanup(&frame->element); free(frame); return hr; }
    *out = (IInspectable *)&frame->iface;
    return S_OK;
}
struct frame_factory { IActivationFactory activation; IFrameFactory composable; LONG ref; };
static struct frame_factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct frame_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct frame_factory *factory = from_factory(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IFrameFactory)) *out = &factory->composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return frame_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return frame_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return create_frame(out); }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IFrameFactory, struct frame_factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_create(IFrameFactory *iface, IInspectable *outer, IInspectable **inner, IInspectable **out)
{
    HRESULT hr;
    if (!out || (outer && !inner)) return E_POINTER;
    *out = NULL;
    if (inner) *inner = NULL;
    if (outer) return E_NOTIMPL;
    if (SUCCEEDED(hr = create_frame(out)) && inner) { *inner = *out; IInspectable_AddRef(*inner); }
    return hr;
}
static const IFrameFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release,
    composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct frame_factory factory = {{&activation_vtbl}, {&composable_vtbl}, 1};
IActivationFactory *xaml_frame_factory = &factory.activation;
