/* Composable XAML Page. */
#include "private.h"
#include "weakref.h"
#include <limits.h>
#include <math.h>
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
const GUID xaml_iid_dependency_object = {0x5c526665,0xf60e,0x4912,{0xaf,0x59,0x5f,0xe0,0x68,0x0f,0x08,0x9d}};
const GUID xaml_iid_dependency_object2 = {0x29fed85d,0x3d22,0x43a1,{0xad,0xd0,0x17,0x02,0x7c,0x08,0xb2,0x12}};
struct property_entry { struct property_entry *next; IDependencyProperty *property; IInspectable *value; };
struct page_event { struct page_event *next; IUnknown *handler; INT64 token; unsigned int kind; };
struct page_binding { struct page_binding *next; IDependencyProperty *property; IXamlBinding *binding; };
struct dependency_callback { struct dependency_callback *next; IDependencyProperty *property; IDependencyPropertyChangedCallback *handler; INT64 token; };
HRESULT xaml_property_metadata_notify(IPropertyMetadata *, IDependencyObject *, IDependencyPropertyChangedEventArgs *);
struct page
{
    IInspectable inner;
    IPage iface;
    IToolTip tool_tip;
    IPivotItem pivot_item;
    IMenuFlyoutItem menu_item;
    IMenuFlyoutItem2 menu_item2;
    IUserControl user_control;
    IContentControl content_control;
    IControl control;
    IControl2 control2;
    IControl3 control3;
    IControl7 control7;
    IControlProtected control_protected;
    IFrameworkElement framework;
    IFrameworkElement2 framework2;
    IFrameworkElement3 framework3;
    IInspectable framework7;
    IDependencyObject dependency;
    IDependencyObject2 dependency2;
    struct xaml_element element;
    struct xaml_element *host_element;
    IInspectable *outer, *content, *resources, *background, *border_brush, *foreground, *font_family, *default_style_key, *pivot_header, *menu_command, *menu_parameter, *menu_icon, *template_root, *tooltip_target, *tag;
    IStyle *style;
    IControlTemplate *control_template;
    HSTRING name, menu_text, language;
    struct weak_reference_source weak_source;
    IWeakReferenceSource captured_weak_source;
    IWeakReference *outer_weak;
    INT32 cache_mode, flow_direction, horizontal_content_alignment, vertical_content_alignment, tab_index, background_sizing;
    __x_ABI_CWine_CXaml_CXamlThickness padding, border_thickness;
    __x_ABI_CWine_CXaml_CXamlCornerRadius corner_radius;
    __x_ABI_CWine_CXaml_CXamlFontWeight font_weight;
    DOUBLE font_size, tooltip_horizontal, tooltip_vertical;
    INT32 tooltip_placement;
    struct property_entry *properties;
    struct page_event *events;
    struct page_binding *bindings;
    struct dependency_callback *callbacks;
    INT64 next_event;
    BOOL generic, user, content_only, control_only, is_pivot_item, is_menu_item, is_tool_tip, template_building;
    boolean system_focus_visuals, tab_stop, enabled, text_scale_enabled;
    unsigned int local_control_properties;
};
static struct page *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct page, inner); }
static struct page *from_page(IPage *iface) { return CONTAINING_RECORD(iface, struct page, iface); }
static struct xaml_element *page_element(struct page *page) { return page->host_element ? page->host_element : &page->element; }
static void clear_template_root(struct page *page);
static struct page *from_captured_source(IWeakReferenceSource *iface) { return CONTAINING_RECORD(iface, struct page, captured_weak_source); }
static HRESULT WINAPI captured_source_query(IWeakReferenceSource *iface, REFIID iid, void **out)
{ return IInspectable_QueryInterface(from_captured_source(iface)->outer, iid, out); }
static ULONG WINAPI captured_source_addref(IWeakReferenceSource *iface)
{ return IInspectable_AddRef(from_captured_source(iface)->outer); }
static ULONG WINAPI captured_source_release(IWeakReferenceSource *iface)
{ return IInspectable_Release(from_captured_source(iface)->outer); }
static HRESULT WINAPI captured_source_get(IWeakReferenceSource *iface, IWeakReference **out)
{
    struct page *page = from_captured_source(iface);
    if (!out) return E_POINTER;
    *out = page->outer_weak;
    if (!*out) return E_NOINTERFACE;
    IWeakReference_AddRef(*out);
    return S_OK;
}
static const IWeakReferenceSourceVtbl captured_source_vtbl = {captured_source_query, captured_source_addref, captured_source_release, captured_source_get};
struct weak_query_guard { struct weak_query_guard *previous; struct page *page; };
static INIT_ONCE weak_query_once = INIT_ONCE_STATIC_INIT;
static DWORD weak_query_tls = TLS_OUT_OF_INDEXES;
static BOOL CALLBACK init_weak_query_tls(INIT_ONCE *once, void *parameter, void **context)
{ weak_query_tls = TlsAlloc(); return weak_query_tls != TLS_OUT_OF_INDEXES; }
static HRESULT query_outer_weak(struct page *page, void **out)
{
    struct weak_query_guard guard, *entry;
    HRESULT hr;
    if (!InitOnceExecuteOnce(&weak_query_once, init_weak_query_tls, NULL, NULL)) return E_OUTOFMEMORY;
    guard.previous = TlsGetValue(weak_query_tls);
    for (entry = guard.previous; entry; entry = entry->previous)
        if (entry->page == page) return E_NOINTERFACE;
    guard.page = page;
    if (!TlsSetValue(weak_query_tls, &guard)) return E_OUTOFMEMORY;
    hr = IInspectable_QueryInterface(page->outer, &IID_IWeakReferenceSource, out);
    TlsSetValue(weak_query_tls, guard.previous);
    if (SUCCEEDED(hr) && !*out) return E_NOINTERFACE;
    return hr;
}
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out)
{
    struct page *page = from_inner(iface);
    TRACE("page inner %p outer %p iid %s\n", page, page->outer, debugstr_guid(iid));
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = &page->inner;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        if (page->outer_weak)
        {
            *out = &page->captured_weak_source;
            IWeakReferenceSource_AddRef(&page->captured_weak_source);
            return S_OK;
        }
        if (page->outer) return query_outer_weak(page, out);
        *out = &page->weak_source.IWeakReferenceSource_iface;
    }
    else if (IsEqualGUID(iid, &IID_IDependencyObject)) *out = &page->dependency;
    else if (IsEqualGUID(iid, &IID_IDependencyObject2)) *out = &page->dependency2;
    else if (page->generic) return E_NOINTERFACE;
    else if (page->is_tool_tip && IsEqualGUID(iid, &IID_IToolTip)) *out = &page->tool_tip;
    else if (page->is_menu_item && (IsEqualGUID(iid, &IID_IMenuFlyoutItem) || IsEqualGUID(iid, &IID_IMenuFlyoutItemBase))) *out = &page->menu_item;
    else if (page->is_menu_item && IsEqualGUID(iid, &IID_IMenuFlyoutItem2)) *out = &page->menu_item2;
    else if (page->is_pivot_item && IsEqualGUID(iid, &IID_IPivotItem)) *out = &page->pivot_item;
    else if (page->user && IsEqualGUID(iid, &IID_IUserControl)) *out = &page->user_control;
    else if (!page->user && !page->content_only && !page->control_only && IsEqualGUID(iid, &IID_IPage)) *out = &page->iface;
    else if (!page->user && !page->control_only && IsEqualGUID(iid, &IID_IContentControl)) *out = &page->content_control;
    else if (IsEqualGUID(iid, &IID_IControl)) *out = &page->control;
    else if (IsEqualGUID(iid, &IID_IControl2)) *out = &page->control2;
    else if (IsEqualGUID(iid, &IID_IControl3)) *out = &page->control3;
    else if (IsEqualGUID(iid, &IID_IControl7)) *out = &page->control7;
    else if (IsEqualGUID(iid, &IID_IControlProtected)) *out = &page->control_protected;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = &page->framework;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement2)) *out = &page->framework2;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement3)) *out = &page->framework3;
    else if (IsEqualGUID(iid, &xaml_iid_framework_element7)) *out = &page->framework7;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &page->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &page_element(page)->ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &page_element(page)->ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &page_element(page)->ui7;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out); return S_OK;
}
static ULONG WINAPI inner_addref(IInspectable *iface) { return weak_reference_strong_add_ref(&from_inner(iface)->weak_source); }
static ULONG WINAPI inner_release(IInspectable *iface)
{
    struct page *page = from_inner(iface);
    ULONG ref = weak_reference_strong_release(&page->weak_source);
    if (!ref)
    {
        struct property_entry *entry, *next;
        struct page_event *event, *next_event;
        struct page_binding *binding, *next_binding;
        struct dependency_callback *callback, *next_callback;
        clear_template_root(page);
        for (entry = page->properties; entry; entry = next)
        {
            next = entry->next;
            IDependencyProperty_Release(entry->property);
            if (entry->value) IInspectable_Release(entry->value);
            free(entry);
        }
        for (binding = page->bindings; binding; binding = next_binding)
        { next_binding = binding->next; IDependencyProperty_Release(binding->property); IXamlBinding_Release(binding->binding); free(binding); }
        for (callback = page->callbacks; callback; callback = next_callback)
        { next_callback = callback->next; IDependencyProperty_Release(callback->property); IDependencyPropertyChangedCallback_Release(callback->handler); free(callback); }
        for (event = page->events; event; event = next_event)
        {
            next_event = event->next;
            IUnknown_Release(event->handler);
            free(event);
        }
        if (page->content)
        {
            IInspectable *ui;
            if (SUCCEEDED(IInspectable_QueryInterface(page->content, &xaml_iid_ui_element, (void **)&ui)))
            {
                struct xaml_element *child = xaml_element_from_interface(ui);
                if (child && child->parent == page_element(page)) child->parent = NULL;
                IInspectable_Release(ui);
            }
            IInspectable_Release(page->content);
        }
        if (page->resources) IInspectable_Release(page->resources);
        if (page->background) IInspectable_Release(page->background);
        if (page->border_brush) IInspectable_Release(page->border_brush);
        if (page->foreground) IInspectable_Release(page->foreground);
        if (page->font_family) IInspectable_Release(page->font_family);
        if (page->style) IStyle_Release(page->style);
        if (page->control_template) IControlTemplate_Release(page->control_template);
        if (page->outer_weak) IWeakReference_Release(page->outer_weak);
        if (page->default_style_key) IInspectable_Release(page->default_style_key);
        if (page->tooltip_target) IInspectable_Release(page->tooltip_target);
        if (page->tag) IInspectable_Release(page->tag);
        WindowsDeleteString(page->name);
        WindowsDeleteString(page->language);
        xaml_element_cleanup(&page->element);
        free(page);
    }
    return ref;
}
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out)
{ const WCHAR *name = iface && from_inner(iface)->is_tool_tip ? L"Windows.UI.Xaml.Controls.ToolTip" : iface && from_inner(iface)->is_menu_item ? L"Windows.UI.Xaml.Controls.MenuFlyoutItem" : iface && from_inner(iface)->is_pivot_item ? L"Windows.UI.Xaml.Controls.PivotItem" : iface && from_inner(iface)->control_only ? L"Windows.UI.Xaml.Controls.Control" : iface && from_inner(iface)->generic ? L"Windows.UI.Xaml.DependencyObject" : iface && from_inner(iface)->user ? L"Windows.UI.Xaml.Controls.UserControl" : iface && from_inner(iface)->content_only ? L"Windows.UI.Xaml.Controls.ContentControl" : L"Windows.UI.Xaml.Controls.Page"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
DEFINE_IINSPECTABLE_(page, IPage, struct page, from_page_iface, iface, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI page_frame(IPage *iface, IInspectable **out)
{
    struct xaml_element *parent = from_page(iface)->element.parent;
    if (!out) return E_POINTER;
    *out = parent ? parent->owner : NULL;
    if (*out) IInspectable_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI page_get_cache(IPage *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_page(iface)->cache_mode; return S_OK; }
static HRESULT WINAPI page_set_cache(IPage *iface, INT32 value) { if (value < 0 || value > 2) return E_INVALIDARG; from_page(iface)->cache_mode = value; return S_OK; }
static HRESULT WINAPI page_get_bar(IPage *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI page_set_bar(IPage *iface, IInspectable *value) { return E_NOTIMPL; }
static const IPageVtbl page_vtbl = {page_QueryInterface, page_AddRef, page_Release, page_GetIids, page_GetRuntimeClassName,
    page_GetTrustLevel, page_frame, page_get_cache, page_set_cache, page_get_bar, page_set_bar, page_get_bar, page_set_bar};
DEFINE_IINSPECTABLE_(content, IContentControl, struct page, from_content, content_control, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI content_get(IContentControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_content(iface)->content; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI content_set(IContentControl *iface, IInspectable *value)
{
    struct page *page = from_content(iface);
    struct xaml_element *child = NULL, *old = NULL;
    IInspectable *child_ui = NULL, *old_ui = NULL;
    if (page->content == value) return S_OK;
    if (value && SUCCEEDED(IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&child_ui)))
        child = xaml_element_from_interface(child_ui);
    if (page->content && SUCCEEDED(IInspectable_QueryInterface(page->content, &xaml_iid_ui_element, (void **)&old_ui)))
        old = xaml_element_from_interface(old_ui);
    if (child && (child->parent || child->hwnd))
    {
        if (child_ui) IInspectable_Release(child_ui);
        if (old_ui) IInspectable_Release(old_ui);
        return E_INVALIDARG;
    }
    if (value) IInspectable_AddRef(value);
    if (old && old->parent == page_element(page)) old->parent = NULL;
    if (child) child->parent = page_element(page);
    if (page->content) IInspectable_Release(page->content);
    page->content = value;
    if (child_ui) IInspectable_Release(child_ui);
    if (old_ui) IInspectable_Release(old_ui);
    xaml_element_invalidate(page_element(page)); return S_OK;
}
static HRESULT WINAPI content_get_stub(IContentControl *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI content_set_stub(IContentControl *iface, IInspectable *value) { return E_NOTIMPL; }
static const IContentControlVtbl content_vtbl = {content_QueryInterface, content_AddRef, content_Release, content_GetIids,
    content_GetRuntimeClassName, content_GetTrustLevel, content_get, content_set, content_get_stub, content_set_stub,
    content_get_stub, content_set_stub, content_get_stub, content_set_stub};
DEFINE_IINSPECTABLE_(user_control, IUserControl, struct page, from_user_control, user_control, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI user_get_content(IUserControl *iface, IInspectable **out)
{ return content_get(&from_user_control(iface)->content_control, out); }
static HRESULT WINAPI user_set_content(IUserControl *iface, IInspectable *value)
{ return content_set(&from_user_control(iface)->content_control, value); }
static const IUserControlVtbl user_control_vtbl = {user_control_QueryInterface, user_control_AddRef, user_control_Release,
    user_control_GetIids, user_control_GetRuntimeClassName, user_control_GetTrustLevel, user_get_content, user_set_content};
DEFINE_IINSPECTABLE_(control, IControl, struct page, from_control, control, impl->outer ? impl->outer : &impl->inner)
DEFINE_IINSPECTABLE_(control7, IControl7, struct page, from_control7, control7, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI control7_get_sizing(IControl7 *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_control7(iface)->background_sizing; return S_OK; }
static HRESULT WINAPI control7_set_sizing(IControl7 *iface, INT32 value)
{ struct page *page = from_control7(iface); if (value < 0 || value > 1) return E_INVALIDARG; page->background_sizing = value; page->local_control_properties |= 1024; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control7_get_corner(IControl7 *iface, __x_ABI_CWine_CXaml_CXamlCornerRadius *out)
{ if (!out) return E_POINTER; *out = from_control7(iface)->corner_radius; return S_OK; }
static HRESULT WINAPI control7_set_corner(IControl7 *iface, __x_ABI_CWine_CXaml_CXamlCornerRadius value)
{
    struct page *page = from_control7(iface);
    if (!isfinite(value.top_left) || !isfinite(value.top_right) || !isfinite(value.bottom_right) || !isfinite(value.bottom_left) ||
        value.top_left < 0 || value.top_right < 0 || value.bottom_right < 0 || value.bottom_left < 0) return E_INVALIDARG;
    page->corner_radius = value; page->local_control_properties |= 4096; xaml_element_invalidate(page_element(page)); return S_OK;
}
static const IControl7Vtbl control7_vtbl = {control7_QueryInterface, control7_AddRef, control7_Release,
    control7_GetIids, control7_GetRuntimeClassName, control7_GetTrustLevel, control7_get_sizing, control7_set_sizing,
    control7_get_corner, control7_set_corner};
DEFINE_IINSPECTABLE_(control2, IControl2, struct page, from_control2, control2, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI control2_get_text_scale(IControl2 *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_control2(iface)->text_scale_enabled; return S_OK; }
static HRESULT WINAPI control2_set_text_scale(IControl2 *iface, boolean value)
{ from_control2(iface)->text_scale_enabled = !!value; from_control2(iface)->local_control_properties |= 16384; return S_OK; }
static const IControl2Vtbl control2_vtbl = {control2_QueryInterface, control2_AddRef, control2_Release,
    control2_GetIids, control2_GetRuntimeClassName, control2_GetTrustLevel, control2_get_text_scale, control2_set_text_scale};
DEFINE_IINSPECTABLE_(menu_item, IMenuFlyoutItem, struct page, from_menu_item, menu_item, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI menu_item_get_text(IMenuFlyoutItem *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(from_menu_item(iface)->menu_text, out); }
static HRESULT WINAPI menu_item_set_text(IMenuFlyoutItem *iface, HSTRING value)
{ struct page *page = from_menu_item(iface); HSTRING copy; HRESULT hr = WindowsDuplicateString(value, &copy); if (FAILED(hr)) return hr; WindowsDeleteString(page->menu_text); page->menu_text = copy; return S_OK; }
#define MENU_OBJECT(name, field) static HRESULT WINAPI menu_item_get_##name(IMenuFlyoutItem *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_menu_item(iface)->field; if (*out) IInspectable_AddRef(*out); return S_OK; } static HRESULT WINAPI menu_item_set_##name(IMenuFlyoutItem *iface, IInspectable *value) { struct page *page = from_menu_item(iface); IInspectable *old = page->field; if (value) IInspectable_AddRef(value); page->field = value; if (old) IInspectable_Release(old); return S_OK; }
MENU_OBJECT(command, menu_command) MENU_OBJECT(parameter, menu_parameter)
#undef MENU_OBJECT
static HRESULT WINAPI menu_item_add_click(IMenuFlyoutItem *iface, IUnknown *handler, EventRegistrationToken *token)
{ struct page *page = from_menu_item(iface); struct page_event *event; if (!handler || !token) return E_POINTER; if (!(event = malloc(sizeof(*event)))) return E_OUTOFMEMORY; event->handler = handler; IUnknown_AddRef(handler); event->token = ++page->next_event; event->kind = 4; event->next = page->events; page->events = event; token->value = event->token; return S_OK; }
static HRESULT WINAPI menu_item_remove_click(IMenuFlyoutItem *iface, EventRegistrationToken token)
{ struct page_event **cursor, *event; for (cursor = &from_menu_item(iface)->events; (event = *cursor); cursor = &event->next) if (event->kind == 4 && event->token == token.value) { *cursor = event->next; IUnknown_Release(event->handler); free(event); break; } return S_OK; }
static const IMenuFlyoutItemVtbl menu_item_vtbl = {menu_item_QueryInterface, menu_item_AddRef, menu_item_Release, menu_item_GetIids, menu_item_GetRuntimeClassName, menu_item_GetTrustLevel, menu_item_get_text, menu_item_set_text, menu_item_get_command, menu_item_set_command, menu_item_get_parameter, menu_item_set_parameter, menu_item_add_click, menu_item_remove_click};
DEFINE_IINSPECTABLE_(menu_item2, IMenuFlyoutItem2, struct page, from_menu_item2, menu_item2, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI menu_item2_get_icon(IMenuFlyoutItem2 *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_menu_item2(iface)->menu_icon; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI menu_item2_set_icon(IMenuFlyoutItem2 *iface, IInspectable *value)
{ struct page *page = from_menu_item2(iface); IInspectable *old = page->menu_icon; if (value) IInspectable_AddRef(value); page->menu_icon = value; if (old) IInspectable_Release(old); return S_OK; }
static const IMenuFlyoutItem2Vtbl menu_item2_vtbl = {menu_item2_QueryInterface, menu_item2_AddRef, menu_item2_Release, menu_item2_GetIids, menu_item2_GetRuntimeClassName, menu_item2_GetTrustLevel, menu_item2_get_icon, menu_item2_set_icon};
DEFINE_IINSPECTABLE_(pivot_item, IPivotItem, struct page, from_pivot_item, pivot_item, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI pivot_item_get_header(IPivotItem *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_pivot_item(iface)->pivot_header; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI pivot_item_set_header(IPivotItem *iface, IInspectable *value)
{ struct page *page = from_pivot_item(iface); IInspectable *old = page->pivot_header; if (value) IInspectable_AddRef(value); page->pivot_header = value; if (old) IInspectable_Release(old); return S_OK; }
static const IPivotItemVtbl pivot_item_vtbl = {pivot_item_QueryInterface, pivot_item_AddRef, pivot_item_Release, pivot_item_GetIids, pivot_item_GetRuntimeClassName, pivot_item_GetTrustLevel, pivot_item_get_header, pivot_item_set_header};
DEFINE_IINSPECTABLE_(control3, IControl3, struct page, from_control3, control3, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI control3_get_focus_visuals(IControl3 *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_control3(iface)->system_focus_visuals; return S_OK; }
static HRESULT WINAPI control3_set_focus_visuals(IControl3 *iface, boolean value)
{ from_control3(iface)->system_focus_visuals = !!value; from_control3(iface)->local_control_properties |= 2048; return S_OK; }
static const IControl3Vtbl control3_vtbl = {control3_QueryInterface, control3_AddRef, control3_Release,
    control3_GetIids, control3_GetRuntimeClassName, control3_GetTrustLevel, control3_get_focus_visuals, control3_set_focus_visuals};
DEFINE_IINSPECTABLE_(control_protected, IControlProtected, struct page, from_control_protected, control_protected, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI control_protected_get_style(IControlProtected *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_control_protected(iface)->default_style_key; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI control_protected_set_style(IControlProtected *iface, IInspectable *value)
{ struct page *page = from_control_protected(iface); IPropertyValue *boxed=NULL; HSTRING key=NULL; if (value && SUCCEEDED(IInspectable_QueryInterface(value,&IID_IPropertyValue,(void **)&boxed))) { if (SUCCEEDED(IPropertyValue_GetString(boxed,&key))) TRACE("default style key %s\n",debugstr_hstring(key)); WindowsDeleteString(key); IPropertyValue_Release(boxed); } if (value) IInspectable_AddRef(value); if (page->default_style_key) IInspectable_Release(page->default_style_key); page->default_style_key = value; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control_protected_child(IControlProtected *iface, HSTRING name, IInspectable **out)
{
    struct page *page = from_control_protected(iface);
    struct xaml_element *root;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!page->template_root || !(root = xaml_element_from_interface(page->template_root))) return S_OK;
    hr = xaml_find_name(root, name, out);
    TRACE("template child %s result %#lx object %p\n", debugstr_hstring(name), hr, *out);
    return hr;
}
static const IControlProtectedVtbl control_protected_vtbl = {control_protected_QueryInterface, control_protected_AddRef, control_protected_Release, control_protected_GetIids, control_protected_GetRuntimeClassName, control_protected_GetTrustLevel, control_protected_get_style, control_protected_set_style, control_protected_child};
#define CONTROL_STUB(type, name) \
static HRESULT WINAPI control_get_##name(IControl *iface, type *out) { TRACE("unsupported control getter " #name "\n"); return E_NOTIMPL; } \
static HRESULT WINAPI control_set_##name(IControl *iface, type value) { TRACE("unsupported control setter " #name "\n"); return E_NOTIMPL; }
CONTROL_STUB(INT32, int)
#undef CONTROL_STUB
static HRESULT WINAPI control_get_tab_stop(IControl *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->tab_stop; return S_OK; }
static HRESULT WINAPI control_set_tab_stop(IControl *iface, boolean value)
{ from_control(iface)->tab_stop = !!value; return S_OK; }
static HRESULT WINAPI control_get_enabled(IControl *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->enabled; return S_OK; }
static HRESULT WINAPI control_set_enabled(IControl *iface, boolean value)
{ from_control(iface)->enabled = !!value; xaml_element_invalidate(page_element(from_control(iface))); return S_OK; }
static HRESULT WINAPI control_get_font_size(IControl *iface, DOUBLE *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->font_size; return S_OK; }
static HRESULT WINAPI control_set_font_size(IControl *iface, DOUBLE value)
{ struct page *page = from_control(iface); struct xaml_element *element=page_element(page); if (!isfinite(value) || value <= 0) return E_INVALIDARG; if (element->state_font_size_saved && !element->state_text_applying) element->state_font_size_base=value; else page->font_size=value; if (!element->state_text_applying) page->local_control_properties |= 8; xaml_element_invalidate(element); return S_OK; }
static HRESULT WINAPI control_get_font_weight(IControl *iface, __x_ABI_CWine_CXaml_CXamlFontWeight *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->font_weight; return S_OK; }
static HRESULT WINAPI control_set_font_weight(IControl *iface, __x_ABI_CWine_CXaml_CXamlFontWeight value)
{ struct page *page = from_control(iface); if (value.weight > 999) return E_INVALIDARG; page->font_weight = value; page->local_control_properties |= 16; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control_get_font_family(IControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_control(iface)->font_family; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI control_set_font_family(IControl *iface, IInspectable *value)
{
    struct page *page = from_control(iface); IInspectable *old = page->font_family; IFontFamily *family; HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IFontFamily, (void **)&family))) return hr;
    if (value) { IFontFamily_Release(family); IInspectable_AddRef(value); }
    page->font_family = value; page->local_control_properties |= 32; if (old) IInspectable_Release(old); xaml_element_invalidate(page_element(page)); return S_OK;
}
static HRESULT WINAPI control_get_foreground(IControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_control(iface)->foreground; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI control_set_foreground(IControl *iface, IInspectable *value)
{
    struct page *page = from_control(iface); IInspectable *old = page->foreground; IBrush *brush; HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr;
    if (value) { IBrush_Release(brush); IInspectable_AddRef(value); }
    page->foreground = value; page->local_control_properties |= 64; if (old) IInspectable_Release(old); xaml_element_invalidate(page_element(page)); return S_OK;
}
static HRESULT WINAPI control_get_background(IControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_control(iface)->background; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI control_set_background(IControl *iface, IInspectable *value)
{ struct page *page = from_control(iface); if (value) IInspectable_AddRef(value); if (page->background) IInspectable_Release(page->background); page->background = value; page->local_control_properties |= 128; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control_get_template(IControl *iface, IInspectable **out)
{
    struct page *page = from_control(iface);
    if (!out) return E_POINTER;
    *out = (IInspectable *)page->control_template;
    if (*out) IInspectable_AddRef(*out);
    return S_OK;
}
static void clear_template_root(struct page *page)
{
    struct xaml_element *root;
    if (!page->template_root) return;
    root = xaml_element_from_interface(page->template_root);
    if (root && root->parent == page_element(page)) { root->parent = NULL; root->is_template_root = FALSE; }
    IInspectable_Release(page->template_root);
    page->template_root = NULL;
}
static HRESULT WINAPI control_set_template(IControl *iface, IInspectable *value)
{
    struct page *page = from_control(iface);
    IControlTemplate *template = NULL, *old;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IControlTemplate, (void **)&template))) return hr;
    old = page->control_template;
    if (old != template) clear_template_root(page);
    page->control_template = template; page->local_control_properties |= 8192;
    if (old) IControlTemplate_Release(old);
    xaml_element_invalidate(page_element(page));
    return S_OK;
}
static HRESULT WINAPI control_get_border_brush(IControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_control(iface)->border_brush; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI control_set_border_brush(IControl *iface, IInspectable *value)
{
    struct page *page = from_control(iface);
    IInspectable *old = page->border_brush;
    IBrush *brush;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr;
    if (value) { IBrush_Release(brush); IInspectable_AddRef(value); }
    page->border_brush = value; page->local_control_properties |= 256; if (old) IInspectable_Release(old); xaml_element_invalidate(page_element(page)); return S_OK;
}
static HRESULT WINAPI control_get_border_thickness(IControl *iface, __x_ABI_CWine_CXaml_CXamlThickness *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->border_thickness; return S_OK; }
static HRESULT WINAPI control_set_border_thickness(IControl *iface, __x_ABI_CWine_CXaml_CXamlThickness value)
{
    struct page *page = from_control(iface);
    if (!isfinite(value.left) || !isfinite(value.top) || !isfinite(value.right) || !isfinite(value.bottom) ||
        value.left < 0 || value.top < 0 || value.right < 0 || value.bottom < 0) return E_INVALIDARG;
    page->border_thickness = value; page->local_control_properties |= 512; xaml_element_invalidate(page_element(page)); return S_OK;
}
static HRESULT WINAPI control_get_padding(IControl *iface, __x_ABI_CWine_CXaml_CXamlThickness *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->padding; return S_OK; }
static HRESULT WINAPI control_set_padding(IControl *iface, __x_ABI_CWine_CXaml_CXamlThickness value)
{
    struct page *page = from_control(iface);
    TRACE("padding %.2f %.2f %.2f %.2f\n", value.left, value.top, value.right, value.bottom);
    if (!isfinite(value.left) || !isfinite(value.top) || !isfinite(value.right) || !isfinite(value.bottom)) return E_INVALIDARG;
    if (page_element(page)->state_padding_saved && !page_element(page)->state_text_applying) page_element(page)->state_padding_base = value;
    else page->padding = value;
    if (!page_element(page)->state_text_applying) page->local_control_properties |= 1;
    xaml_element_invalidate(page_element(page));
    return S_OK;
}
static HRESULT WINAPI control_get_horizontal(IControl *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->horizontal_content_alignment; return S_OK; }
static HRESULT WINAPI control_set_horizontal(IControl *iface, INT32 value)
{ struct page *page = from_control(iface); if (value < 0 || value > 3) return E_INVALIDARG; page->horizontal_content_alignment = value; page->local_control_properties |= 2; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control_get_vertical(IControl *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->vertical_content_alignment; return S_OK; }
static HRESULT WINAPI control_set_vertical(IControl *iface, INT32 value)
{ struct page *page = from_control(iface); if (value < 0 || value > 3) return E_INVALIDARG; page->vertical_content_alignment = value; page->local_control_properties |= 4; xaml_element_invalidate(page_element(page)); return S_OK; }
static HRESULT WINAPI control_get_tab_index(IControl *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_control(iface)->tab_index; return S_OK; }
static HRESULT WINAPI control_set_tab_index(IControl *iface, INT32 value)
{ from_control(iface)->tab_index = value; return S_OK; }
static HRESULT WINAPI control_add_enabled(IControl *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI control_remove_enabled(IControl *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI control_apply(IControl *iface, boolean *out)
{
    struct page *page = from_control(iface);
    struct xaml_element *root, *host = page_element(page);
    IFrameworkElementOverrides *overrides = NULL;
    IInspectable *object = NULL, *ui = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = FALSE;
    if (!page->control_template || page->template_root) return S_OK;
    if (page->template_building) return E_ILLEGAL_METHOD_CALL;
    page->template_building = TRUE;
    hr = xaml_control_template_instantiate(page->control_template, page->outer ? page->outer : host->owner, &object);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui);
    if (SUCCEEDED(hr))
    {
        root = xaml_element_from_interface(ui);
        if (!root || root->parent || root->hwnd) hr = E_INVALIDARG;
        else { root->parent = host; root->is_template_root = TRUE; page->template_root = ui; ui = NULL; *out = TRUE; }
    }
    if (SUCCEEDED(hr) && page->outer && SUCCEEDED(IInspectable_QueryInterface(page->outer, &IID_IFrameworkElementOverrides, (void **)&overrides)))
        hr = IFrameworkElementOverrides_OnApplyTemplate(overrides);
    if (overrides) IFrameworkElementOverrides_Release(overrides);
    if (FAILED(hr) && *out) { clear_template_root(page); *out = FALSE; }
    if (ui) IInspectable_Release(ui);
    if (object) IInspectable_Release(object);
    page->template_building = FALSE;
    return hr;
}
static HRESULT WINAPI control_focus(IControl *iface, INT32 value, boolean *out)
{
    struct page *page = from_control(iface);
    if (!out) return E_POINTER;
    *out = FALSE;
    if (value < 1 || value > 3) return E_INVALIDARG;
    if (!page->enabled) return S_OK;
    return xaml_window_focus_element(page_element(page), out);
}
static const IControlVtbl control_vtbl = {control_QueryInterface, control_AddRef, control_Release, control_GetIids,
    control_GetRuntimeClassName, control_GetTrustLevel,
    control_get_font_size, control_set_font_size, control_get_font_family, control_set_font_family,
    control_get_font_weight, control_set_font_weight, control_get_int, control_set_int, control_get_int, control_set_int,
    control_get_int, control_set_int, control_get_foreground, control_set_foreground, control_get_tab_stop, control_set_tab_stop,
    control_get_enabled, control_set_enabled, control_get_tab_index, control_set_tab_index, control_get_int, control_set_int,
    control_get_template, control_set_template, control_get_padding, control_set_padding,
    control_get_horizontal, control_set_horizontal, control_get_vertical, control_set_vertical, control_get_background, control_set_background,
    control_get_border_thickness, control_set_border_thickness, control_get_border_brush, control_set_border_brush, control_get_int,
    control_add_enabled, control_remove_enabled, control_apply, control_focus};

static struct xaml_element *page_child(struct page *page)
{
    IInspectable *ui;
    struct xaml_element *child;
    if (page->template_root) return xaml_element_from_interface(page->template_root);
    if (!page->content || FAILED(IInspectable_QueryInterface(page->content, &xaml_iid_ui_element, (void **)&ui))) return NULL;
    child = xaml_element_from_interface(ui); IInspectable_Release(ui); return child;
}
DEFINE_IINSPECTABLE_(framework, IFrameworkElement, struct page, from_framework, framework, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI framework_get_object(IFrameworkElement *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI framework_get_resources(IFrameworkElement *iface, IInspectable **out)
{
    struct page *page = from_framework(iface);
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!page->resources && FAILED(hr = xaml_create_resource_dictionary(FALSE, &page->resources))) return hr;
    *out = page->resources;
    IInspectable_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI framework_set_resources(IFrameworkElement *iface, IInspectable *value)
{
    struct page *page = from_framework(iface);
    IResourceDictionary *dictionary = NULL;
    IInspectable *old;
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(value, &IID_IResourceDictionary, (void **)&dictionary))) return hr;
    IResourceDictionary_Release(dictionary);
    IInspectable_AddRef(value);
    old = page->resources; page->resources = value;
    if (old) IInspectable_Release(old);
    return S_OK;
}
static HRESULT WINAPI framework_get_tag(IFrameworkElement *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_framework(iface)->tag; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI framework_set_tag(IFrameworkElement *iface, IInspectable *value)
{ struct page *page = from_framework(iface); if (value) IInspectable_AddRef(value); if (page->tag) IInspectable_Release(page->tag); page->tag = value; return S_OK; }
static HRESULT WINAPI framework_get_style(IFrameworkElement *iface, IInspectable **out)
{
    struct page *page = from_framework(iface);
    if (!out) return E_POINTER;
    *out = (IInspectable *)page->style;
    if (*out) IInspectable_AddRef(*out);
    return S_OK;
}
struct control_style_values
{
    IInspectable *target, *font_family, *foreground, *background, *border_brush;
    IControlTemplate *control_template;
    __x_ABI_CWine_CXaml_CXamlThickness padding, margin, border, focus_margin;
    __x_ABI_CWine_CXaml_CXamlCornerRadius corner;
    DOUBLE font_size, width, height, min_width, max_width, min_height, max_height;
    UINT16 font_weight;
    boolean system_focus_visuals, text_scale_enabled;
    INT32 horizontal, vertical, content_horizontal, content_vertical, background_sizing;
};
static HRESULT visit_control_style(void *context, HSTRING owner, HSTRING name, IInspectable *raw, UINT32 kind)
{
    struct control_style_values *values = context;
    const WCHAR *owner_name = WindowsGetStringRawBuffer(owner, NULL), *property = WindowsGetStringRawBuffer(name, NULL);
    IInspectable *value = raw, *resolved = NULL;
    IThicknessReference *thickness = NULL;
    IPropertyValue *boxed = NULL;
    IBrush *brush = NULL;
    IFontFamily *family = NULL;
    IInspectable **slot;
    HSTRING text = NULL;
    FLOAT single;
    INT32 number;
    HRESULT hr;
    if (kind == 1 || kind == 2)
    {
        if (FAILED(hr = xaml_style_resolve_resource(values->target, raw, &resolved))) return hr;
        value = resolved;
    }
    if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") &&
        (!wcscmp(property, L"Background") || !wcscmp(property, L"Foreground") || !wcscmp(property, L"BorderBrush")))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush) : E_INVALIDARG;
        if (FAILED(hr) && value)
        {
            IColorReference *color_ref = NULL;
            __x_ABI_CWine_CXaml_CXamlColor color;
            IInspectable *converted = NULL;
            hr = IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&color_ref);
            if (SUCCEEDED(hr)) hr = IColorReference_get_Value(color_ref, &color);
            if (SUCCEEDED(hr)) hr = xaml_create_solid_color_brush(color, &converted);
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(converted, &IID_IBrush, (void **)&brush);
            if (color_ref) IColorReference_Release(color_ref);
            if (converted) { if (SUCCEEDED(hr)) value = converted; else IInspectable_Release(converted); }
        }
        if (SUCCEEDED(hr))
        {
            slot = !wcscmp(property, L"Background") ? &values->background :
                   !wcscmp(property, L"Foreground") ? &values->foreground : &values->border_brush;
            if (*slot) IInspectable_Release(*slot);
            *slot = value; IInspectable_AddRef(value);
        }
        if (brush) IBrush_Release(brush);
        if (value != raw && value != resolved) IInspectable_Release(value);
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"FontFamily"))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IFontFamily, (void **)&family) : E_INVALIDARG;
        if (FAILED(hr) && value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed)))
        {
            hr = IPropertyValue_GetString(boxed, &text);
            if (SUCCEEDED(hr)) hr = xaml_create_xaml_font_family(text, (IInspectable **)&family);
            WindowsDeleteString(text); IPropertyValue_Release(boxed); boxed = NULL;
        }
        if (SUCCEEDED(hr)) { if (values->font_family) IInspectable_Release(values->font_family); values->font_family = (IInspectable *)family; }
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") &&
             (!wcscmp(property, L"FontSize") || !wcscmp(property, L"FontWeight")))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr) && !wcscmp(property, L"FontSize"))
        {
            hr = IPropertyValue_GetDouble(boxed, &values->font_size);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) values->font_size = single;
            if (SUCCEEDED(hr) && (!isfinite(values->font_size) || values->font_size <= 0)) hr = E_INVALIDARG;
        }
        else if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetString(boxed, &text);
            if (SUCCEEDED(hr)) hr = xaml_parse_font_weight(text, &values->font_weight);
            WindowsDeleteString(text);
        }
        if (boxed) IPropertyValue_Release(boxed);
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"Template"))
    {
        IControlTemplate *template = NULL;
        hr = value ? IInspectable_QueryInterface(value, &IID_IControlTemplate, (void **)&template) : E_INVALIDARG;
        if (SUCCEEDED(hr)) { if (values->control_template) IControlTemplate_Release(values->control_template); values->control_template = template; }
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"CornerRadius"))
    {
        ICornerRadiusReference *radius = NULL;
        hr = value ? IInspectable_QueryInterface(value, &IID_ICornerRadiusReference, (void **)&radius) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = ICornerRadiusReference_get_Value(radius, &values->corner);
        if (radius) ICornerRadiusReference_Release(radius);
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.FrameworkElement") &&
             (!wcscmp(property, L"Width") || !wcscmp(property, L"Height") || !wcscmp(property, L"MinWidth") || !wcscmp(property, L"MinHeight") || !wcscmp(property, L"MaxWidth") || !wcscmp(property, L"MaxHeight")))
    {
        DOUBLE dimension;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(boxed, &dimension);
        if (FAILED(hr) && boxed && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) dimension = single;
        if (SUCCEEDED(hr) && (!isfinite(dimension) || dimension < 0)) hr = E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(property, L"Width")) values->width = dimension;
            else if (!wcscmp(property, L"Height")) values->height = dimension;
            else if (!wcscmp(property, L"MinWidth")) values->min_width = dimension;
            else if (!wcscmp(property, L"MinHeight")) values->min_height = dimension;
            else if (!wcscmp(property, L"MaxWidth")) values->max_width = dimension;
            else values->max_height = dimension;
        }
        if (boxed) IPropertyValue_Release(boxed);
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"IsTextScaleFactorEnabled"))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(boxed, &values->text_scale_enabled);
        if (boxed) IPropertyValue_Release(boxed);
    }
    else if (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"UseSystemFocusVisuals"))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(boxed, &values->system_focus_visuals);
        if (boxed) IPropertyValue_Release(boxed);
    }
    else if ((!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"BorderThickness")) ||
             (!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") && !wcscmp(property, L"Padding")) ||
        (!wcscmp(owner_name, L"Windows.UI.Xaml.FrameworkElement") &&
              (!wcscmp(property, L"Margin") || !wcscmp(property, L"FocusVisualMargin"))))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&thickness) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(thickness,
                !wcscmp(property, L"Padding") ? &values->padding : !wcscmp(property, L"BorderThickness") ? &values->border :
                !wcscmp(property, L"FocusVisualMargin") ? &values->focus_margin : &values->margin);
        if (thickness) IThicknessReference_Release(thickness);
    }
    else if ((!wcscmp(owner_name, L"Windows.UI.Xaml.Controls.Control") &&
            (!wcscmp(property, L"HorizontalContentAlignment") || !wcscmp(property, L"VerticalContentAlignment") || !wcscmp(property, L"BackgroundSizing"))) ||
        (!wcscmp(owner_name, L"Windows.UI.Xaml.FrameworkElement") &&
            (!wcscmp(property, L"HorizontalAlignment") || !wcscmp(property, L"VerticalAlignment"))))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &number);
        if (SUCCEEDED(hr) && (number < 0 || number > (!wcscmp(property, L"BackgroundSizing") ? 1 : 3))) hr = E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(property, L"BackgroundSizing")) values->background_sizing = number;
            else if (!wcscmp(property, L"HorizontalContentAlignment")) values->content_horizontal = number;
            else if (!wcscmp(property, L"VerticalContentAlignment")) values->content_vertical = number;
            else if (!wcscmp(property, L"HorizontalAlignment")) values->horizontal = number;
            else values->vertical = number;
        }
        if (boxed) IPropertyValue_Release(boxed);
    }
    else hr = xaml_set_metadata_property(owner, name, values->target, value);
    TRACE("control style %s.%s kind %u result %#lx\n", debugstr_hstring(owner), debugstr_hstring(name), kind, hr);
    if (resolved) IInspectable_Release(resolved);
    return hr;
}
static HRESULT apply_control_style(struct page *page, IStyle *style)
{
    struct xaml_element *element = page_element(page);
    struct control_style_values values = {0};
    IControl *control;
    HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control))) return E_NOTIMPL;
    IControl_Release(control);
    values.target = element->owner;
    values.horizontal = values.vertical = 3;
    values.content_horizontal = values.content_vertical = 1;
    values.text_scale_enabled = TRUE;
    values.font_size = 14.0; values.font_weight = 400; values.width = values.height = NAN; values.max_width = values.max_height = INFINITY;
    hr = style ? xaml_style_visit(style, visit_control_style, &values) : S_OK;
    if (FAILED(hr)) goto done;
    if (!(page->local_control_properties & 1)) { if (element->state_padding_saved) element->state_padding_base = values.padding; else page->padding = values.padding; }
    if (!(page->local_control_properties & 2)) page->horizontal_content_alignment = values.content_horizontal;
    if (!(page->local_control_properties & 4)) page->vertical_content_alignment = values.content_vertical;
    if (!(page->local_control_properties & 8)) { if (element->state_font_size_saved) element->state_font_size_base=values.font_size; else page->font_size=values.font_size; }
    if (!(page->local_control_properties & 16)) page->font_weight.weight = values.font_weight;
#define UPDATE_STYLE_OBJECT(bit, member) do { if (!(page->local_control_properties & (bit))) { if (page->member) IInspectable_Release(page->member); page->member = values.member; values.member = NULL; } } while (0)
    UPDATE_STYLE_OBJECT(32, font_family);
    UPDATE_STYLE_OBJECT(64, foreground);
    UPDATE_STYLE_OBJECT(128, background);
    UPDATE_STYLE_OBJECT(256, border_brush);
#undef UPDATE_STYLE_OBJECT
    if (!(page->local_control_properties & 512)) page->border_thickness = values.border;
    if (!(page->local_control_properties & 1024)) page->background_sizing = values.background_sizing;
    if (!(page->local_control_properties & 2048)) page->system_focus_visuals = values.system_focus_visuals;
    if (!(page->local_control_properties & 16384)) page->text_scale_enabled = values.text_scale_enabled;
    if (!element->has_local_focus_visual_margin) element->focus_visual_margin = values.focus_margin;
    if (!(page->local_control_properties & 4096)) page->corner_radius = values.corner;
    if (!(page->local_control_properties & 8192))
    {
        if (page->control_template != values.control_template) clear_template_root(page);
        if (page->control_template) IControlTemplate_Release(page->control_template);
        page->control_template = values.control_template; values.control_template = NULL;
    }
    if (!element->has_local_width) element->width = values.width;
    if (!element->has_local_height) element->height = values.height;
    if (!element->has_local_min_width) element->min_width = values.min_width;
    if (!element->has_local_max_width) element->max_width = values.max_width;
    if (!element->has_local_min_height) element->min_height = values.min_height;
    if (!element->has_local_max_height) element->max_height = values.max_height;
    xaml_element_set_style_margin(element, values.margin);
    xaml_element_set_style_alignment(element, values.horizontal, values.vertical);
    xaml_element_invalidate(element);
done:
    if (values.font_family) IInspectable_Release(values.font_family);
    if (values.foreground) IInspectable_Release(values.foreground);
    if (values.background) IInspectable_Release(values.background);
    if (values.border_brush) IInspectable_Release(values.border_brush);
    if (values.control_template) IControlTemplate_Release(values.control_template);
    return hr;
}
static HRESULT WINAPI framework_set_style(IFrameworkElement *iface, IInspectable *value)
{
    struct page *page = from_framework(iface);
    struct xaml_element *element = page_element(page);
    IStyle *style = NULL, *old;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IStyle, (void **)&style))) return hr;
    hr = xaml_text_apply_style(element->owner, style);
    if (hr == E_NOINTERFACE) hr = apply_control_style(page, style);
    if (SUCCEEDED(hr))
    {
        old = page->style; page->style = style; style = NULL;
        if (old) IStyle_Release(old);
    }
    if (style) IStyle_Release(style);
    return hr;
}
static HRESULT WINAPI framework_get_language(IFrameworkElement *iface, HSTRING *out)
{
    if (!out) return E_POINTER;
    return WindowsDuplicateString(from_framework(iface)->language, out);
}
static HRESULT WINAPI framework_set_language(IFrameworkElement *iface, HSTRING value)
{
    struct page *page = from_framework(iface);
    HSTRING language;
    HRESULT hr = WindowsDuplicateString(value, &language);
    if (FAILED(hr)) return hr;
    WindowsDeleteString(page->language);
    page->language = language;
    return S_OK;
}
static HRESULT WINAPI framework_get_name(IFrameworkElement *iface, HSTRING *out)
{
    if (!out) return E_POINTER;
    return WindowsDuplicateString(from_framework(iface)->name, out);
}
static HRESULT WINAPI framework_set_name(IFrameworkElement *iface, HSTRING value)
{
    struct page *page = from_framework(iface);
    HSTRING name;
    HRESULT hr = WindowsDuplicateString(value, &name);
    if (FAILED(hr)) return hr;
    WindowsDeleteString(page->name);
    page->name = name;
    return S_OK;
}
static HRESULT WINAPI framework_actual_width(IFrameworkElement *iface, DOUBLE *out) { struct xaml_element *e = page_element(from_framework(iface)); if (!out) return E_POINTER; *out = e->bounds.right - e->bounds.left; return S_OK; }
static HRESULT WINAPI framework_actual_height(IFrameworkElement *iface, DOUBLE *out) { struct xaml_element *e = page_element(from_framework(iface)); if (!out) return E_POINTER; *out = e->bounds.bottom - e->bounds.top; return S_OK; }
static HRESULT WINAPI framework_get_width(IFrameworkElement *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = page_element(from_framework(iface))->width; return S_OK; }
static HRESULT WINAPI framework_set_width(IFrameworkElement *iface, DOUBLE value) { struct xaml_element *e = page_element(from_framework(iface)); if (value < 0 || isinf(value)) return E_INVALIDARG; e->width = value; e->has_local_width = TRUE; xaml_element_invalidate(e); return S_OK; }
#define FRAMEWORK_CONSTRAINT(name, member, local, allow_infinity) \
static HRESULT WINAPI framework_get_##name(IFrameworkElement *iface, DOUBLE *out) \
{ if (!out) return E_POINTER; *out = page_element(from_framework(iface))->member; return S_OK; } \
static HRESULT WINAPI framework_set_##name(IFrameworkElement *iface, DOUBLE value) \
{ struct xaml_element *e = page_element(from_framework(iface)); if (isnan(value) || value < 0 || (!allow_infinity && isinf(value))) return E_INVALIDARG; e->member = value; e->local = TRUE; xaml_element_invalidate(e); return S_OK; }
FRAMEWORK_CONSTRAINT(min_width, min_width, has_local_min_width, FALSE)
FRAMEWORK_CONSTRAINT(max_width, max_width, has_local_max_width, TRUE)
FRAMEWORK_CONSTRAINT(min_height, min_height, has_local_min_height, FALSE)
FRAMEWORK_CONSTRAINT(max_height, max_height, has_local_max_height, TRUE)
#undef FRAMEWORK_CONSTRAINT
static HRESULT WINAPI framework_get_height(IFrameworkElement *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = page_element(from_framework(iface))->height; return S_OK; }
static HRESULT dependency_notify_callbacks(struct page *page, IDependencyProperty *property);
static HRESULT WINAPI framework_set_height(IFrameworkElement *iface, DOUBLE value)
{
    struct page *page = from_framework(iface); struct xaml_element *e = page_element(page);
    IDependencyProperty *property; DOUBLE old = e->height; HRESULT hr = S_OK;
    if (value < 0 || isinf(value)) return E_INVALIDARG;
    e->height = value; e->has_local_height = TRUE; xaml_element_invalidate(e);
    if (old != value && SUCCEEDED(xaml_height_property((IInspectable **)&property)))
    { hr = dependency_notify_callbacks(page, property); IDependencyProperty_Release(property); }
    return hr;
}
static HRESULT WINAPI framework_get_halign(IFrameworkElement *iface, INT32 *out) { if (!out) return E_POINTER; *out = page_element(from_framework(iface))->horizontal_alignment; return S_OK; }
static HRESULT WINAPI framework_set_halign(IFrameworkElement *iface, INT32 value) { struct xaml_element *e = page_element(from_framework(iface)); if (value < 0 || value > 3) return E_INVALIDARG; e->horizontal_alignment = value; e->has_local_horizontal_alignment = TRUE; xaml_element_invalidate(e); return S_OK; }
static HRESULT WINAPI framework_get_valign(IFrameworkElement *iface, INT32 *out) { if (!out) return E_POINTER; *out = page_element(from_framework(iface))->vertical_alignment; return S_OK; }
static HRESULT WINAPI framework_set_valign(IFrameworkElement *iface, INT32 value) { struct xaml_element *e = page_element(from_framework(iface)); if (value < 0 || value > 3) return E_INVALIDARG; e->vertical_alignment = value; e->has_local_vertical_alignment = TRUE; xaml_element_invalidate(e); return S_OK; }
static HRESULT WINAPI framework_get_margin(IFrameworkElement *iface, __x_ABI_CWine_CXaml_CXamlThickness *out)
{ struct xaml_element *e = page_element(from_framework(iface)); if (!out) return E_POINTER; out->left = e->margin_left; out->top = e->margin_top; out->right = e->margin_right; out->bottom = e->margin_bottom; return S_OK; }
static HRESULT WINAPI framework_set_margin(IFrameworkElement *iface, __x_ABI_CWine_CXaml_CXamlThickness value)
{ xaml_element_set_local_margin(page_element(from_framework(iface)), value); return S_OK; }
static HRESULT WINAPI framework_get_flow(IFrameworkElement *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = from_framework(iface)->flow_direction; return S_OK; }
static HRESULT WINAPI framework_set_flow(IFrameworkElement *iface, INT32 value)
{ if (value < 0 || value > 1) return E_INVALIDARG; from_framework(iface)->flow_direction = value; return S_OK; }
static HRESULT framework_add_event(IFrameworkElement *iface, IUnknown *handler, EventRegistrationToken *token, unsigned int kind)
{
    struct page *page = from_framework(iface);
    struct page_event *event;
    if (!handler || !token) return E_POINTER;
    if (!(event = calloc(1, sizeof(*event)))) return E_OUTOFMEMORY;
    event->handler = handler; IUnknown_AddRef(handler); event->kind = kind;
    event->token = ++page->next_event; token->value = event->token;
    event->next = page->events; page->events = event;
    return S_OK;
}
static HRESULT framework_remove_event(IFrameworkElement *iface, EventRegistrationToken token, unsigned int kind)
{
    struct page_event **link, *event;
    for (link = &from_framework(iface)->events; (event = *link); link = &event->next)
        if (event->token == token.value && event->kind == kind)
        { *link = event->next; IUnknown_Release(event->handler); free(event); break; }
    return S_OK;
}
#define PAGE_EVENT(name, kind) \
static HRESULT WINAPI framework_add_##name(IFrameworkElement *iface, IUnknown *handler, EventRegistrationToken *token) \
{ return framework_add_event(iface, handler, token, kind); } \
static HRESULT WINAPI framework_remove_##name(IFrameworkElement *iface, EventRegistrationToken token) \
{ return framework_remove_event(iface, token, kind); }
PAGE_EVENT(loaded, 0)
PAGE_EVENT(unloaded, 1)
PAGE_EVENT(size, 2)
PAGE_EVENT(layout, 3)
#undef PAGE_EVENT
DEFINE_IINSPECTABLE_(framework2, IFrameworkElement2, struct page, from_framework2, framework2, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI framework2_get_theme(IFrameworkElement2 *iface, INT32 *out)
{ if (!out) return E_POINTER; return E_NOTIMPL; }
static HRESULT WINAPI framework2_set_theme(IFrameworkElement2 *iface, INT32 value)
{ if (value < 0 || value > 2) return E_INVALIDARG; return E_NOTIMPL; }
static HRESULT WINAPI framework2_add_context(IFrameworkElement2 *iface, IUnknown *handler, EventRegistrationToken *token)
{ return framework_add_event(&from_framework2(iface)->framework, handler, token, 6); }
static HRESULT WINAPI framework2_remove_context(IFrameworkElement2 *iface, EventRegistrationToken token)
{ return framework_remove_event(&from_framework2(iface)->framework, token, 6); }
static const IFrameworkElement2Vtbl framework2_vtbl = {framework2_QueryInterface, framework2_AddRef, framework2_Release,
    framework2_GetIids, framework2_GetRuntimeClassName, framework2_GetTrustLevel, framework2_get_theme, framework2_set_theme,
    framework2_add_context, framework2_remove_context};
DEFINE_IINSPECTABLE_(framework3, IFrameworkElement3, struct page, from_framework3, framework3, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI framework3_add_loading(IFrameworkElement3 *iface, IUnknown *handler, EventRegistrationToken *token)
{ return framework_add_event(&from_framework3(iface)->framework, handler, token, 5); }
static HRESULT WINAPI framework3_remove_loading(IFrameworkElement3 *iface, EventRegistrationToken token)
{ return framework_remove_event(&from_framework3(iface)->framework, token, 5); }
static const IFrameworkElement3Vtbl framework3_vtbl = {framework3_QueryInterface, framework3_AddRef, framework3_Release, framework3_GetIids, framework3_GetRuntimeClassName, framework3_GetTrustLevel, framework3_add_loading, framework3_remove_loading};
DEFINE_IINSPECTABLE_(framework7, IInspectable, struct page, from_framework7, framework7, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI framework7_loaded(IInspectable *iface, boolean *loaded)
{ if (!loaded) return E_POINTER; *loaded = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI framework7_add_viewport(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ if (!handler || !token) return E_POINTER; token->value = 0; return E_NOTIMPL; }
static HRESULT WINAPI framework7_remove_viewport(IInspectable *iface, EventRegistrationToken token)
{ return E_NOTIMPL; }
static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *loaded)(IInspectable *, boolean *);
    HRESULT (WINAPI *add_viewport)(IInspectable *, IUnknown *, EventRegistrationToken *);
    HRESULT (WINAPI *remove_viewport)(IInspectable *, EventRegistrationToken);
} framework7_vtbl = {{framework7_QueryInterface, framework7_AddRef, framework7_Release,
    framework7_GetIids, framework7_GetRuntimeClassName, framework7_GetTrustLevel},
    framework7_loaded, framework7_add_viewport, framework7_remove_viewport};
static HRESULT WINAPI framework_find(IFrameworkElement *iface, HSTRING name, IInspectable **out)
{ return xaml_find_name(page_element(from_framework(iface)), name, out); }
static HRESULT WINAPI framework_get_data_context(IFrameworkElement *iface, IInspectable **out)
{
    struct xaml_element *element;
    if (!out) return E_POINTER;
    *out = NULL;
    for (element = page_element(from_framework(iface)); element; element = element->parent)
        if (element->has_data_context)
        { *out = element->data_context; if (*out) IInspectable_AddRef(*out); break; }
    return S_OK;
}
static HRESULT dependency_notify_callbacks(struct page *page, IDependencyProperty *property);
struct data_context_args { IDataContextChangedEventArgs iface; LONG ref; IInspectable *value; boolean handled; };
static struct data_context_args *from_context_args(IDataContextChangedEventArgs *iface)
{ return CONTAINING_RECORD(iface, struct data_context_args, iface); }
static HRESULT WINAPI context_args_query(IDataContextChangedEventArgs *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IDataContextChangedEventArgs)) return E_NOINTERFACE; *out = iface; IDataContextChangedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI context_args_addref(IDataContextChangedEventArgs *iface) { return InterlockedIncrement(&from_context_args(iface)->ref); }
static ULONG WINAPI context_args_release(IDataContextChangedEventArgs *iface)
{ struct data_context_args *args = from_context_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) { if (args->value) IInspectable_Release(args->value); free(args); } return ref; }
static HRESULT WINAPI context_args_iids(IDataContextChangedEventArgs *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI context_args_name(IDataContextChangedEventArgs *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.DataContextChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI context_args_trust(IDataContextChangedEventArgs *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI context_args_value(IDataContextChangedEventArgs *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_context_args(iface)->value; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI context_args_get_handled(IDataContextChangedEventArgs *iface, boolean *out)
{ if (!out) return E_POINTER; *out = from_context_args(iface)->handled; return S_OK; }
static HRESULT WINAPI context_args_set_handled(IDataContextChangedEventArgs *iface, boolean value)
{ from_context_args(iface)->handled = !!value; return S_OK; }
static const IDataContextChangedEventArgsVtbl context_args_vtbl = {context_args_query, context_args_addref, context_args_release,
    context_args_iids, context_args_name, context_args_trust, context_args_value, context_args_get_handled, context_args_set_handled};
struct context_handler_vtbl { IUnknownVtbl base; HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IDataContextChangedEventArgs *); };
static HRESULT notify_data_context(struct page *page, IInspectable *value)
{
    struct data_context_args *args; struct page_event *event; IUnknown **handlers; UINT32 count = 0, i = 0; HRESULT hr = S_OK;
    for (event = page->events; event; event = event->next) if (event->kind == 6) ++count;
    if (!count) return S_OK;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    if (!(handlers = calloc(count, sizeof(*handlers)))) { free(args); return E_OUTOFMEMORY; }
    args->iface.lpVtbl = &context_args_vtbl; args->ref = 1; args->value = value; if (value) IInspectable_AddRef(value);
    for (event = page->events; event; event = event->next) if (event->kind == 6) { handlers[i] = event->handler; IUnknown_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        HRESULT result = ((const struct context_handler_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i], (IInspectable *)&page->framework, &args->iface);
        if (FAILED(result) && SUCCEEDED(hr)) hr = result;
        IUnknown_Release(handlers[i]);
    }
    IDataContextChangedEventArgs_Release(&args->iface); free(handlers); return hr;
}
static HRESULT WINAPI framework_set_data_context(IFrameworkElement *iface, IInspectable *value)
{
    struct xaml_element *element = page_element(from_framework(iface));
    IInspectable *old = element->data_context;
    IDependencyProperty *property;
    HRESULT hr = S_OK;
    if (value) IInspectable_AddRef(value);
    element->data_context = value; element->has_data_context = TRUE;
    TRACE("set DataContext on %p to %p\n", element, value);
    if (old != value && SUCCEEDED(xaml_data_context_property((IInspectable **)&property)))
    { hr = dependency_notify_callbacks(from_framework(iface), property); IDependencyProperty_Release(property); }
    if (old != value && SUCCEEDED(hr)) hr = notify_data_context(from_framework(iface), value);
    if (old) IInspectable_Release(old);
    return hr;
}
static HRESULT WINAPI dependency_set(IDependencyObject *iface, IDependencyProperty *property, IInspectable *value);
static HRESULT WINAPI framework_bind(IFrameworkElement *iface, IInspectable *property, IInspectable *binding)
{
    struct page *page = from_framework(iface);
    struct xaml_element *element = page_element(page);
    struct page_binding *entry;
    IInspectable *command_property = NULL, *resolved = NULL;
    IDependencyProperty *dp = NULL;
    IXamlBinding *value = NULL;
    HRESULT hr;
    if (!property || !binding) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(binding, &IID_IXamlBinding, (void **)&value))) return hr;
    if (FAILED(hr = xaml_button_command_property(&command_property))) { IXamlBinding_Release(value); return hr; }
    if (property == command_property)
    {
        IInspectable_Release(command_property);
        if (element->command_binding) IXamlBinding_Release(element->command_binding);
        element->command_binding = value;
        return S_OK;
    }
    IInspectable_Release(command_property);
    if (SUCCEEDED(xaml_visibility_property(&command_property)))
    {
        BOOL is_visibility = property == command_property;
        IInspectable_Release(command_property);
        if (is_visibility)
        { if (element->visibility_binding) IXamlBinding_Release(element->visibility_binding); element->visibility_binding = value; return S_OK; }
    }
    hr = IInspectable_QueryInterface(property, &IID_IDependencyProperty, (void **)&dp);
    if (FAILED(hr)) { IXamlBinding_Release(value); return hr; }
    hr = xaml_binding_resolve(element, value, &resolved);
    TRACE("binding %s resolved %#lx value %p\n", debugstr_w(xaml_dependency_property_name(dp)), hr, resolved);
    if (SUCCEEDED(hr) && resolved) hr = dependency_set(&page->dependency, dp, resolved);
    if (resolved) IInspectable_Release(resolved);
    if (FAILED(hr)) { IDependencyProperty_Release(dp); IXamlBinding_Release(value); return hr; }
    for (entry = page->bindings; entry && entry->property != dp; entry = entry->next) ;
    if (entry) { IXamlBinding_Release(entry->binding); IDependencyProperty_Release(dp); }
    else
    {
        if (!(entry = calloc(1, sizeof(*entry)))) { IDependencyProperty_Release(dp); IXamlBinding_Release(value); return E_OUTOFMEMORY; }
        entry->property = dp; entry->next = page->bindings; page->bindings = entry;
    }
    entry->binding = value;
    return S_OK;
}

static const IFrameworkElementVtbl framework_vtbl = {framework_QueryInterface, framework_AddRef, framework_Release,
    framework_GetIids, framework_GetRuntimeClassName, framework_GetTrustLevel,
    framework_get_object, framework_get_resources, framework_set_resources, framework_get_tag, framework_set_tag,
    framework_get_language, framework_set_language, framework_actual_width, framework_actual_height,
    framework_get_width, framework_set_width, framework_get_height, framework_set_height,
    framework_get_min_width, framework_set_min_width, framework_get_max_width, framework_set_max_width,
    framework_get_min_height, framework_set_min_height, framework_get_max_height, framework_set_max_height,
    framework_get_halign, framework_set_halign, framework_get_valign, framework_set_valign, framework_get_margin, framework_set_margin,
    framework_get_name, framework_set_name, framework_get_object, framework_get_data_context, framework_set_data_context,
    framework_get_style, framework_set_style, framework_get_object, framework_get_flow, framework_set_flow,
    framework_add_loaded, framework_remove_loaded, framework_add_unloaded, framework_remove_unloaded,
    framework_add_size, framework_remove_size, framework_add_layout, framework_remove_layout, framework_find, framework_bind};

void xaml_framework_layout_updated(struct xaml_element *element)
{
    IFrameworkElement *framework = NULL;
    struct page *page;
    struct page_event *event;
    IRoutedEventHandler **handlers;
    UINT32 count = 0, i = 0;
    HRESULT hr;
    if (!element || FAILED(IInspectable_QueryInterface(element->owner, &IID_IFrameworkElement, (void **)&framework))) return;
    if (framework->lpVtbl != &framework_vtbl) { IFrameworkElement_Release(framework); return; }
    page = from_framework(framework);
    for (event = page->events; event; event = event->next) if (event->kind == 3) ++count;
    if (!(handlers = calloc(count, sizeof(*handlers))) && count) { IFrameworkElement_Release(framework); return; }
    for (event = page->events; event; event = event->next)
        if (event->kind == 3) { handlers[i] = (IRoutedEventHandler *)event->handler; IRoutedEventHandler_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        hr = IRoutedEventHandler_Invoke(handlers[i], element->owner, NULL);
        if (FAILED(hr)) WARN("LayoutUpdated handler failed %#lx\n", hr);
        IRoutedEventHandler_Release(handlers[i]);
    }
    free(handlers);
    IFrameworkElement_Release(framework);
}


struct changed_args { IDependencyPropertyChangedEventArgs iface; LONG ref; IDependencyProperty *property; IInspectable *old, *value; };
static struct changed_args *from_changed(IDependencyPropertyChangedEventArgs *iface) { return CONTAINING_RECORD(iface, struct changed_args, iface); }
static HRESULT WINAPI changed_query(IDependencyPropertyChangedEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IDependencyPropertyChangedEventArgs)) return E_NOINTERFACE;
    *out = iface; IDependencyPropertyChangedEventArgs_AddRef(iface); return S_OK;
}
static ULONG WINAPI changed_addref(IDependencyPropertyChangedEventArgs *iface) { return InterlockedIncrement(&from_changed(iface)->ref); }
static ULONG WINAPI changed_release(IDependencyPropertyChangedEventArgs *iface)
{
    struct changed_args *args = from_changed(iface); ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref) { IDependencyProperty_Release(args->property); if (args->old) IInspectable_Release(args->old); if (args->value) IInspectable_Release(args->value); free(args); } return ref;
}
static HRESULT WINAPI changed_iids(IDependencyPropertyChangedEventArgs *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI changed_name(IDependencyPropertyChangedEventArgs *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.DependencyPropertyChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI changed_trust(IDependencyPropertyChangedEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI changed_property(IDependencyPropertyChangedEventArgs *iface, IDependencyProperty **out)
{ if (!out) return E_POINTER; *out = from_changed(iface)->property; IDependencyProperty_AddRef(*out); return S_OK; }
static HRESULT WINAPI changed_old(IDependencyPropertyChangedEventArgs *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_changed(iface)->old; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI changed_value(IDependencyPropertyChangedEventArgs *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_changed(iface)->value; if (*out) IInspectable_AddRef(*out); return S_OK; }
static const IDependencyPropertyChangedEventArgsVtbl changed_vtbl = {changed_query, changed_addref, changed_release,
    changed_iids, changed_name, changed_trust, changed_property, changed_old, changed_value};
DEFINE_IINSPECTABLE_(dependency, IDependencyObject, struct page, from_dependency, dependency, impl->outer ? impl->outer : &impl->inner)
static HRESULT dependency_default(IDependencyProperty *property, IInspectable **out)
{
    IPropertyMetadata *metadata;
    ICreateDefaultValueCallback *callback = NULL;
    TypeName type = {0};
    HRESULT hr;
    *out = NULL;
    if (FAILED(hr = IDependencyProperty_GetMetadata(property, type, &metadata))) return hr;
    if (!metadata) return S_OK;
    hr = IPropertyMetadata_get_CreateDefaultValueCallback(metadata, &callback);
    if (SUCCEEDED(hr) && callback) { hr = ICreateDefaultValueCallback_Invoke(callback, out); ICreateDefaultValueCallback_Release(callback); }
    else if (SUCCEEDED(hr)) hr = IPropertyMetadata_get_DefaultValue(metadata, out);
    IPropertyMetadata_Release(metadata);
    return hr;
}
static HRESULT WINAPI dependency_get(IDependencyObject *iface, IDependencyProperty *property, IInspectable **out)
{
    struct property_entry *entry;
    TRACE("get dependency property %p %s\n", property, debugstr_w(xaml_dependency_property_name(property)));
    if (!property || !out) return E_POINTER;
    *out = NULL;
    for (entry = from_dependency(iface)->properties; entry; entry = entry->next)
        if (entry->property == property) { *out = entry->value; if (*out) IInspectable_AddRef(*out); return S_OK; }
    return dependency_default(property, out);
}
static HRESULT dependency_notify(IDependencyObject *iface, IDependencyProperty *property, IInspectable *old, IInspectable *value)
{
    struct changed_args *event;
    IPropertyMetadata *metadata;
    TypeName type = {0};
    HRESULT hr;
    if (FAILED(hr = IDependencyProperty_GetMetadata(property, type, &metadata))) return hr;
    if (!metadata) return S_OK;
    if (!(event = calloc(1, sizeof(*event)))) { IPropertyMetadata_Release(metadata); return E_OUTOFMEMORY; }
    event->iface.lpVtbl = &changed_vtbl; event->ref = 1; event->property = property; IDependencyProperty_AddRef(property);
    event->old = old; if (old) IInspectable_AddRef(old); event->value = value; if (value) IInspectable_AddRef(value);
    hr = xaml_property_metadata_notify(metadata, iface, &event->iface);
    IDependencyPropertyChangedEventArgs_Release(&event->iface);
    IPropertyMetadata_Release(metadata);
    return hr;
}
static BOOL property_values_equal(IInspectable *left, IInspectable *right)
{
    IPropertyValue *a = NULL, *b = NULL;
    PropertyType type_a, type_b;
    boolean bool_a, bool_b;
    INT32 int_a, int_b;
    UINT32 uint_a, uint_b;
    DOUBLE double_a, double_b;
    FLOAT float_a, float_b;
    HSTRING text_a = NULL, text_b = NULL;
    INT32 comparison;
    BOOL equal = FALSE;
    if (left == right) return TRUE;
    if (!left || !right) return FALSE;
    if (FAILED(IInspectable_QueryInterface(left, &IID_IPropertyValue, (void **)&a)) ||
        FAILED(IInspectable_QueryInterface(right, &IID_IPropertyValue, (void **)&b))) goto done;
    if (FAILED(IPropertyValue_get_Type(a, &type_a)) || FAILED(IPropertyValue_get_Type(b, &type_b)) || type_a != type_b) goto done;
    switch (type_a)
    {
        case PropertyType_Boolean:
            equal = SUCCEEDED(IPropertyValue_GetBoolean(a, &bool_a)) && SUCCEEDED(IPropertyValue_GetBoolean(b, &bool_b)) && bool_a == bool_b; break;
        case PropertyType_Int32:
            equal = SUCCEEDED(IPropertyValue_GetInt32(a, &int_a)) && SUCCEEDED(IPropertyValue_GetInt32(b, &int_b)) && int_a == int_b; break;
        case PropertyType_UInt32:
            equal = SUCCEEDED(IPropertyValue_GetUInt32(a, &uint_a)) && SUCCEEDED(IPropertyValue_GetUInt32(b, &uint_b)) && uint_a == uint_b; break;
        case PropertyType_Double:
            equal = SUCCEEDED(IPropertyValue_GetDouble(a, &double_a)) && SUCCEEDED(IPropertyValue_GetDouble(b, &double_b)) && double_a == double_b; break;
        case PropertyType_Single:
            equal = SUCCEEDED(IPropertyValue_GetSingle(a, &float_a)) && SUCCEEDED(IPropertyValue_GetSingle(b, &float_b)) && float_a == float_b; break;
        case PropertyType_String:
            equal = SUCCEEDED(IPropertyValue_GetString(a, &text_a)) && SUCCEEDED(IPropertyValue_GetString(b, &text_b)) &&
                    SUCCEEDED(WindowsCompareStringOrdinal(text_a, text_b, &comparison)) && !comparison; break;
        default: break;
    }
done:
    WindowsDeleteString(text_a); WindowsDeleteString(text_b);
    if (a) IPropertyValue_Release(a);
    if (b) IPropertyValue_Release(b);
    return equal;
}
static HRESULT dependency_notify_callbacks(struct page *page, IDependencyProperty *property)
{
    struct dependency_callback *entry;
    IDependencyPropertyChangedCallback **handlers;
    UINT32 count = 0, i = 0; HRESULT hr = S_OK;
    for (entry = page->callbacks; entry; entry = entry->next) if (entry->property == property) ++count;
    if (!(handlers = calloc(count, sizeof(*handlers))) && count) return E_OUTOFMEMORY;
    for (entry = page->callbacks; entry; entry = entry->next)
        if (entry->property == property) { handlers[i] = entry->handler; IDependencyPropertyChangedCallback_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        HRESULT result = IDependencyPropertyChangedCallback_Invoke(handlers[i], &page->dependency, property);
        if (FAILED(result) && SUCCEEDED(hr)) hr = result;
        IDependencyPropertyChangedCallback_Release(handlers[i]);
    }
    free(handlers); return hr;
}
static HRESULT WINAPI dependency_set(IDependencyObject *iface, IDependencyProperty *property, IInspectable *value)
{
    struct page *page = from_dependency(iface);
    struct property_entry *entry;
    IInspectable *old;
    HRESULT hr;
    TRACE("set dependency property %p %s value %p\n", property, debugstr_w(xaml_dependency_property_name(property)), value);
    if (!property) return E_POINTER;
    if (FAILED(hr = dependency_get(iface, property, &old))) return hr;
    for (entry = page->properties; entry; entry = entry->next) if (entry->property == property) break;
    if (!entry)
    {
        if (!(entry = calloc(1, sizeof(*entry)))) { if (old) IInspectable_Release(old); return E_OUTOFMEMORY; }
        entry->property = property; IDependencyProperty_AddRef(property); entry->next = page->properties; page->properties = entry;
    }
    if (value) IInspectable_AddRef(value);
    if (entry->value) IInspectable_Release(entry->value);
    entry->value = value;
    if (property_values_equal(old, value)) hr = S_OK;
    else
    {
        hr = dependency_notify(iface, property, old, value);
        if (SUCCEEDED(hr)) hr = dependency_notify_callbacks(page, property);
        xaml_element_invalidate(page_element(page));
    }
    TRACE("dependency notification result %#lx\n", hr);
    if (old) IInspectable_Release(old);
    return hr;
}
static HRESULT WINAPI dependency_clear(IDependencyObject *iface, IDependencyProperty *property)
{
    struct page *page = from_dependency(iface); struct property_entry **link, *entry;
    IInspectable *value = NULL; HRESULT hr;
    TRACE("clear dependency property %p\n", property);
    if (!property) return E_POINTER;
    for (link = &page->properties; (entry = *link); link = &entry->next) if (entry->property == property) break;
    if (!entry) return S_OK;
    if (FAILED(hr = dependency_default(property, &value))) return hr;
    *link = entry->next;
    hr = dependency_notify(iface, property, entry->value, value);
    if (!property_values_equal(entry->value, value))
    { if (SUCCEEDED(hr)) hr = dependency_notify_callbacks(page, property); xaml_element_invalidate(page_element(page)); }
    if (value) IInspectable_Release(value);
    if (entry->value) IInspectable_Release(entry->value);
    IDependencyProperty_Release(entry->property); free(entry); return hr;
}
static HRESULT WINAPI dependency_local(IDependencyObject *iface, IDependencyProperty *property, IInspectable **out)
{
    struct property_entry *entry;
    TRACE("read local dependency property %p\n", property);
    if (!property || !out) return E_POINTER;
    *out = NULL;
    for (entry = from_dependency(iface)->properties; entry; entry = entry->next)
        if (entry->property == property) { *out = entry->value; if (*out) IInspectable_AddRef(*out); return S_OK; }
    return E_NOTIMPL;
}
static HRESULT WINAPI dependency_dispatcher(IDependencyObject *iface, ICoreDispatcher **out)
{
    ICoreWindow *window; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (FAILED(hr = xaml_lifecycle_get_core_window(&window))) return hr;
    hr = ICoreWindow_get_Dispatcher(window, out); ICoreWindow_Release(window); return hr;
}
static const IDependencyObjectVtbl dependency_vtbl = {dependency_QueryInterface, dependency_AddRef, dependency_Release,
    dependency_GetIids, dependency_GetRuntimeClassName, dependency_GetTrustLevel, dependency_get, dependency_set,
    dependency_clear, dependency_local, dependency_get, dependency_dispatcher};
DEFINE_IINSPECTABLE_(dependency2, IDependencyObject2, struct page, from_dependency2, dependency2, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI dependency2_register(IDependencyObject2 *iface, IDependencyProperty *property, IDependencyPropertyChangedCallback *handler, INT64 *token)
{
    struct page *page = from_dependency2(iface); struct dependency_callback *entry;
    TRACE("register property callback %p property %p handler %p token %p\n", iface, property, handler, token);
    if (!property || !handler || !token) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->property = property; IDependencyProperty_AddRef(property); entry->handler = handler; IDependencyPropertyChangedCallback_AddRef(handler);
    entry->token = ++page->next_event; entry->next = page->callbacks; page->callbacks = entry; *token = entry->token; return S_OK;
}
static HRESULT WINAPI dependency2_unregister(IDependencyObject2 *iface, IDependencyProperty *property, INT64 token)
{
    struct dependency_callback **cursor, *entry;
    if (!property) return E_INVALIDARG;
    for (cursor = &from_dependency2(iface)->callbacks; (entry = *cursor); cursor = &entry->next)
        if (entry->property == property && entry->token == token) { *cursor = entry->next; IDependencyProperty_Release(entry->property); IDependencyPropertyChangedCallback_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static const IDependencyObject2Vtbl dependency2_vtbl = {dependency2_QueryInterface, dependency2_AddRef, dependency2_Release, dependency2_GetIids, dependency2_GetRuntimeClassName, dependency2_GetTrustLevel, dependency2_register, dependency2_unregister};
static LONG page_measure(struct xaml_element *element, HDC dc, LONG width)
{
    struct page *page = from_page((IPage *)element->owner);
    struct xaml_element *child = page_child(page);
    DOUBLE horizontal = page->padding.left + page->padding.right;
    DOUBLE height = page->padding.top + page->padding.bottom;
    LONG available = horizontal >= width ? 0 : width - (LONG)horizontal;
    if (child) height += xaml_element_measure(child, dc, available);
    return height >= INT_MAX ? INT_MAX : (LONG)(height + 0.5);
}
static void page_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct page *page = from_page((IPage *)element->owner);
    struct xaml_element *child = page_child(page);
    RECT content = *bounds;
    xaml_brush_fill(page->background, dc, bounds);
    xaml_inset_rect(&content, page->padding);
    if (child) xaml_element_draw(child, dc, &content);
}
static struct xaml_element *page_hit(struct xaml_element *element, POINT point)
{ struct xaml_element *child = page_child(from_page((IPage *)element->owner)); return child ? xaml_element_hit_test(child, point) : NULL; }
static void notify_page_loaded(struct page *page)
{
    struct page_event *event;
    IRoutedEventHandler **handlers;
    boolean applied;
    HRESULT hr;
    unsigned int count = 0, i = 0;
    IFrameworkElementLoadingHandler **loading;
    for (event = page->events; event; event = event->next) if (event->kind == 5) ++count;
    if (!(loading = calloc(count, sizeof(*loading))) && count) return;
    for (event = page->events; event; event = event->next)
        if (event->kind == 5) { loading[i] = (IFrameworkElementLoadingHandler *)event->handler; IFrameworkElementLoadingHandler_AddRef(loading[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        HSTRING runtime_name = NULL;
        IInspectable *sender = page->outer ? page->outer : (IInspectable *)&page->iface;
        if (SUCCEEDED(IInspectable_GetRuntimeClassName(sender, &runtime_name)))
        { TRACE("invoking Loading on %s (%p)\n", debugstr_hstring(runtime_name), sender); WindowsDeleteString(runtime_name); }
        hr = IFrameworkElementLoadingHandler_Invoke(loading[i], page->outer ? page->outer : (IInspectable *)&page->iface, NULL);
        if (FAILED(hr)) WARN("Loading handler failed %#lx\n", hr);
        IFrameworkElementLoadingHandler_Release(loading[i]);
    }
    free(loading); count = i = 0;
    if (!page->style && page->default_style_key)
    {
        IInspectable *style = NULL;
        hr = xaml_style_resolve_resource(page_element(page)->owner, page->default_style_key, &style);
        TRACE("default style lookup for %p result %#lx style %p\n", page_element(page)->owner, hr, style);
        if (SUCCEEDED(hr) && style)
        {
            hr = framework_set_style(&page->framework, style);
            if (FAILED(hr)) WARN("default style could not be applied: %#lx\n", hr);
            IInspectable_Release(style);
        }
    }
    if (page->control_template && FAILED(hr = control_apply(&page->control, &applied)))
        WARN("control template could not be applied: %#lx\n", hr);
    for (event = page->events; event; event = event->next) if (!event->kind) ++count;
    if (!(handlers = calloc(count, sizeof(*handlers))) && count) return;
    for (event = page->events; event; event = event->next)
        if (!event->kind) { handlers[i] = (IRoutedEventHandler *)event->handler; IRoutedEventHandler_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        TRACE("invoking Loaded on %p\n", page->outer ? page->outer : (IInspectable *)&page->iface);
        hr = IRoutedEventHandler_Invoke(handlers[i], page->outer ? page->outer : (IInspectable *)&page->iface, NULL);
        if (FAILED(hr)) WARN("Loaded handler failed %#lx\n", hr);
        IRoutedEventHandler_Release(handlers[i]);
    }
    free(handlers);
}
void xaml_framework_loaded(IInspectable *inner)
{
    if (inner && inner->lpVtbl == &inner_vtbl) notify_page_loaded(from_inner(inner));
}
struct xaml_element *xaml_framework_template_root(IInspectable *inner)
{
    struct page *page;
    if (!inner || inner->lpVtbl != &inner_vtbl) return NULL;
    page = from_inner(inner);
    return page->template_root ? xaml_element_from_interface(page->template_root) : NULL;
}
HRESULT xaml_control_template_root(IInspectable *target, IInspectable **out)
{
    IControl *control = NULL; struct page *page; HRESULT hr;
    if (!target || !out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control))) return hr;
    if (control->lpVtbl != &control_vtbl) hr = E_NOINTERFACE;
    else { page = from_control(control); if (page->template_root) { *out = page->template_root; IInspectable_AddRef(*out); } hr = S_OK; }
    IControl_Release(control); return hr;
}
static void page_loaded(struct xaml_element *element)
{
    struct page *page = from_page((IPage *)element->owner);
    notify_page_loaded(page);
    xaml_element_loaded(page_child(page));
}
DEFINE_IINSPECTABLE_(tool_tip, IToolTip, struct page, from_tool_tip, tool_tip, impl->outer ? impl->outer : &impl->inner)
static HRESULT WINAPI tip_get_horizontal(IToolTip *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_tool_tip(iface)->tooltip_horizontal; return S_OK; }
static HRESULT WINAPI tip_set_horizontal(IToolTip *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_tool_tip(iface)->tooltip_horizontal = value; return S_OK; }
static HRESULT WINAPI tip_get_vertical(IToolTip *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_tool_tip(iface)->tooltip_vertical; return S_OK; }
static HRESULT WINAPI tip_set_vertical(IToolTip *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_tool_tip(iface)->tooltip_vertical = value; return S_OK; }
static HRESULT WINAPI tip_get_open(IToolTip *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI tip_set_open(IToolTip *iface, boolean value) { return value ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI tip_get_placement(IToolTip *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_tool_tip(iface)->tooltip_placement; return S_OK; }
static HRESULT WINAPI tip_set_placement(IToolTip *iface, INT32 value) { from_tool_tip(iface)->tooltip_placement = value; return S_OK; }
static HRESULT WINAPI tip_get_target(IToolTip *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_tool_tip(iface)->tooltip_target; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI tip_set_target(IToolTip *iface, IInspectable *value) { struct page *page = from_tool_tip(iface); IInspectable *old = page->tooltip_target; if (value) IInspectable_AddRef(value); page->tooltip_target = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI tip_get_settings(IToolTip *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI tip_add_closed(IToolTip *iface, IUnknown *handler, EventRegistrationToken *token) { return framework_add_event(&from_tool_tip(iface)->framework, handler, token, 6); }
static HRESULT WINAPI tip_remove_closed(IToolTip *iface, EventRegistrationToken token) { return framework_remove_event(&from_tool_tip(iface)->framework, token, 6); }
static HRESULT WINAPI tip_add_opened(IToolTip *iface, IUnknown *handler, EventRegistrationToken *token) { return framework_add_event(&from_tool_tip(iface)->framework, handler, token, 7); }
static HRESULT WINAPI tip_remove_opened(IToolTip *iface, EventRegistrationToken token) { return framework_remove_event(&from_tool_tip(iface)->framework, token, 7); }
static const IToolTipVtbl tip_vtbl = {tool_tip_QueryInterface, tool_tip_AddRef, tool_tip_Release, tool_tip_GetIids, tool_tip_GetRuntimeClassName, tool_tip_GetTrustLevel,
    tip_get_horizontal, tip_set_horizontal, tip_get_open, tip_set_open, tip_get_placement, tip_set_placement, tip_get_target, tip_set_target,
    tip_get_vertical, tip_set_vertical, tip_get_settings, tip_add_closed, tip_remove_closed, tip_add_opened, tip_remove_opened};
static const struct xaml_element_ops page_ops = {page_measure, page_draw, page_hit, page_loaded};
static HRESULT create_page(IInspectable *outer, IInspectable **inner, IInspectable **out)
{
    struct page *page;
    IWeakReferenceSource *source = NULL;
    if (!inner || !out) return E_POINTER; *inner = *out = NULL;
    if (!(page = calloc(1, sizeof(*page)))) return E_OUTOFMEMORY;
    page->inner.lpVtbl = &inner_vtbl; page->iface.lpVtbl = &page_vtbl; page->tool_tip.lpVtbl = &tip_vtbl; page->pivot_item.lpVtbl = &pivot_item_vtbl; page->menu_item.lpVtbl = &menu_item_vtbl; page->menu_item2.lpVtbl = &menu_item2_vtbl; page->content_control.lpVtbl = &content_vtbl;
    page->dependency.lpVtbl = &dependency_vtbl; page->dependency2.lpVtbl = &dependency2_vtbl; page->framework.lpVtbl = &framework_vtbl; page->framework2.lpVtbl = &framework2_vtbl; page->framework3.lpVtbl = &framework3_vtbl; page->framework7.lpVtbl = &framework7_vtbl.inspectable; page->control.lpVtbl = &control_vtbl;
    page->control2.lpVtbl = &control2_vtbl;
    page->control3.lpVtbl = &control3_vtbl;
    page->control7.lpVtbl = &control7_vtbl;
    page->control_protected.lpVtbl = &control_protected_vtbl;
    page->captured_weak_source.lpVtbl = &captured_source_vtbl;
    page->user_control.lpVtbl = &user_control_vtbl;
    page->outer = outer; page->tab_stop = TRUE; page->enabled = TRUE; page->text_scale_enabled = TRUE; page->font_size = 14.0; page->font_weight.weight = 400; page->horizontal_content_alignment = page->vertical_content_alignment = 1; page->tab_index = INT_MAX;
    if (FAILED(weak_reference_source_init(&page->weak_source, (IUnknown *)&page->inner))) { free(page); return E_OUTOFMEMORY; }
    /* Some composable outers provide their own lifetime-aware weak source
     * until this factory returns, then delegate that query to the inner.
     * Retain only the weak reference to avoid an aggregation cycle. */
    if (outer && SUCCEEDED(query_outer_weak(page, (void **)&source)))
    {
        if (FAILED(IWeakReferenceSource_GetWeakReference(source, &page->outer_weak))) page->outer_weak = NULL;
        IWeakReferenceSource_Release(source);
    }
    xaml_element_init(&page->element, (IInspectable *)&page->iface, &page_ops);
    *inner = &page->inner; *out = (IInspectable *)&page->iface; IPage_AddRef(&page->iface); return S_OK;
}
HRESULT xaml_create_framework_base(IInspectable *outer, struct xaml_element *element, IInspectable **inner, IInspectable **framework, IInspectable **dependency)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!outer || !inner || !framework || !dependency) return E_POINTER;
    *inner = *framework = *dependency = NULL;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner);
    page->host_element = element;
    *framework = (IInspectable *)&page->framework;
    *dependency = (IInspectable *)&page->dependency;
    IInspectable_Release(page_iface);
    return S_OK;
}
struct factory { IActivationFactory activation; IPageFactory composable; LONG ref; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *factory = from_factory(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IPageFactory)) *out = &factory->composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = create_page(NULL, &inner, out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IPageFactory, struct factory, from_composable, composable, &impl->activation)
static HRESULT WINAPI composable_create(IPageFactory *iface, IInspectable *outer, IInspectable **inner, IInspectable **out)
{ return create_page(outer, inner, out); }
static const IPageFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release,
    composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct factory factory = {{&activation_vtbl}, {&composable_vtbl}, 1};
IActivationFactory *xaml_page_factory = &factory.activation;

struct dependency_factory { IActivationFactory activation; IDependencyObjectFactory composable; };
static struct dependency_factory dependency_factory;
static HRESULT WINAPI dependency_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IDependencyObjectFactory)) *out = &dependency_factory.composable;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static HRESULT WINAPI dependency_factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static ULONG WINAPI dependency_factory_ref(IActivationFactory *iface) { return 2; }
static const IActivationFactoryVtbl dependency_activation_vtbl = {dependency_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, dependency_factory_activate};
DEFINE_IINSPECTABLE_(dependency_composable, IDependencyObjectFactory, struct dependency_factory, from_dependency_factory, composable, &impl->activation)
static HRESULT WINAPI dependency_create(IDependencyObjectFactory *iface, IInspectable *outer, IInspectable **inner, IDependencyObject **out)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner);
    page->generic = TRUE;
    IInspectable_Release(page_iface);
    *out = &page->dependency;
    IDependencyObject_AddRef(*out);
    return S_OK;
}
HRESULT xaml_create_dependency_base(IInspectable *outer, IInspectable **inner, IInspectable **dependency)
{
    return dependency_create(NULL, outer, inner, (IDependencyObject **)dependency);
}
static const IDependencyObjectFactoryVtbl dependency_composable_vtbl = {dependency_composable_QueryInterface, dependency_composable_AddRef, dependency_composable_Release,
    dependency_composable_GetIids, dependency_composable_GetRuntimeClassName, dependency_composable_GetTrustLevel, dependency_create};
static struct dependency_factory dependency_factory = {{&dependency_activation_vtbl}, {&dependency_composable_vtbl}};
IActivationFactory *xaml_dependency_object_factory = &dependency_factory.activation;

struct user_factory { IActivationFactory activation; IUserControlFactory composable; };
static struct user_factory user_factory;
static HRESULT WINAPI user_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IUserControlFactory)) *out = &user_factory.composable;
    else return E_NOINTERFACE;
    return S_OK;
}
static HRESULT user_create(IInspectable *outer, IInspectable **inner, IUserControl **out)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner); page->user = TRUE;
    IInspectable_Release(page_iface);
    *out = &page->user_control; IUserControl_AddRef(*out); return S_OK;
}
static HRESULT WINAPI user_factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = user_create(NULL, &inner, (IUserControl **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl user_activation_vtbl = {user_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, user_factory_activate};
DEFINE_IINSPECTABLE_(user_composable, IUserControlFactory, struct user_factory, from_user_factory, composable, &impl->activation)
static HRESULT WINAPI user_factory_create(IUserControlFactory *iface, IInspectable *outer, IInspectable **inner, IUserControl **out)
{ return user_create(outer, inner, out); }
static const IUserControlFactoryVtbl user_composable_vtbl = {user_composable_QueryInterface, user_composable_AddRef, user_composable_Release,
    user_composable_GetIids, user_composable_GetRuntimeClassName, user_composable_GetTrustLevel, user_factory_create};
static struct user_factory user_factory = {{&user_activation_vtbl}, {&user_composable_vtbl}};
IActivationFactory *xaml_user_control_factory = &user_factory.activation;

struct content_factory { IActivationFactory activation; IContentControlFactory composable; };
static struct content_factory content_factory;
static HRESULT WINAPI content_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IContentControlFactory)) *out = &content_factory.composable;
    else return E_NOINTERFACE;
    return S_OK;
}
static HRESULT content_create(IInspectable *outer, IInspectable **inner, IInspectable **out)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner); page->content_only = TRUE;
    IInspectable_Release(page_iface);
    *out = (IInspectable *)&page->content_control; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI content_factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = content_create(NULL, &inner, out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl content_activation_vtbl = {content_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, content_factory_activate};
DEFINE_IINSPECTABLE_(content_composable, IContentControlFactory, struct content_factory, from_content_factory, composable, &impl->activation)
static HRESULT WINAPI content_factory_create(IContentControlFactory *iface, IInspectable *outer, IInspectable **inner, IInspectable **out)
{ return content_create(outer, inner, out); }
static const IContentControlFactoryVtbl content_composable_vtbl = {content_composable_QueryInterface, content_composable_AddRef, content_composable_Release,
    content_composable_GetIids, content_composable_GetRuntimeClassName, content_composable_GetTrustLevel, content_factory_create};
static struct content_factory content_factory = {{&content_activation_vtbl}, {&content_composable_vtbl}};
IActivationFactory *xaml_content_control_factory = &content_factory.activation;

struct tip_factory { IActivationFactory activation; IToolTipFactory composable; };
static struct tip_factory tip_factory;
static HRESULT WINAPI tip_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IToolTipFactory)) *out = &tip_factory.composable; else return E_NOINTERFACE; return S_OK; }
static HRESULT tip_create(IInspectable *outer, IInspectable **inner, IToolTip **out)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner); page->content_only = TRUE; page->is_tool_tip = TRUE;
    IInspectable_Release(page_iface);
    *out = &page->tool_tip; IToolTip_AddRef(*out); return S_OK;
}
static HRESULT WINAPI tip_factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = tip_create(NULL, &inner, (IToolTip **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static HRESULT WINAPI tip_factory_name(IActivationFactory *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.Controls.ToolTip"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static const IActivationFactoryVtbl tip_activation_vtbl = {tip_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, tip_factory_name, factory_trust, tip_factory_activate};
DEFINE_IINSPECTABLE_(tip_composable, IToolTipFactory, struct tip_factory, from_tip_factory, composable, &impl->activation)
static HRESULT WINAPI tip_factory_create(IToolTipFactory *iface, IInspectable *outer, IInspectable **inner, IToolTip **out) { return tip_create(outer, inner, out); }
static const IToolTipFactoryVtbl tip_composable_vtbl = {tip_composable_QueryInterface, tip_composable_AddRef, tip_composable_Release, tip_composable_GetIids, tip_composable_GetRuntimeClassName, tip_composable_GetTrustLevel, tip_factory_create};
static struct tip_factory tip_factory = {{&tip_activation_vtbl}, {&tip_composable_vtbl}};
IActivationFactory *xaml_tool_tip_factory = &tip_factory.activation;

struct base_control_factory { IActivationFactory activation; IControlFactory composable; };
static struct base_control_factory base_control_factory;
static HRESULT WINAPI base_control_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IControlFactory)) *out = &base_control_factory.composable;
    else return E_NOINTERFACE;
    return S_OK;
}
static HRESULT base_control_create(IInspectable *outer, IInspectable **inner, IInspectable **out)
{
    IInspectable *page_iface;
    struct page *page;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    if (FAILED(hr = create_page(outer, inner, &page_iface))) return hr;
    page = from_inner(*inner); page->control_only = TRUE;
    IInspectable_Release(page_iface);
    *out = (IInspectable *)&page->control; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI base_control_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = base_control_create(NULL, &inner, out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl base_control_activation_vtbl = {base_control_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, base_control_activate};
DEFINE_IINSPECTABLE_(base_control_composable, IControlFactory, struct base_control_factory, from_base_control_factory, composable, &impl->activation)
static HRESULT WINAPI base_control_factory_create(IControlFactory *iface, IInspectable *outer, IInspectable **inner, IInspectable **out)
{ return base_control_create(outer, inner, out); }
static const IControlFactoryVtbl base_control_composable_vtbl = {base_control_composable_QueryInterface, base_control_composable_AddRef, base_control_composable_Release,
    base_control_composable_GetIids, base_control_composable_GetRuntimeClassName, base_control_composable_GetTrustLevel, base_control_factory_create};
static struct base_control_factory base_control_factory = {{&base_control_activation_vtbl}, {&base_control_composable_vtbl}};
IActivationFactory *xaml_base_control_factory = &base_control_factory.activation;

static HRESULT WINAPI pivot_item_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    IInspectable *inner, *page_iface;
    struct page *page;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = create_page(NULL, &inner, &page_iface))) return hr;
    page = from_inner(inner); page->content_only = TRUE; page->is_pivot_item = TRUE;
    IInspectable_Release(page_iface);
    *out = (IInspectable *)&page->pivot_item; IPivotItem_AddRef(&page->pivot_item);
    IInspectable_Release(inner);
    return S_OK;
}
static HRESULT WINAPI pivot_item_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static const IActivationFactoryVtbl pivot_item_factory_vtbl = {pivot_item_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, pivot_item_factory_activate};
static IActivationFactory pivot_item_factory = {&pivot_item_factory_vtbl};
IActivationFactory *xaml_pivot_item_factory = &pivot_item_factory;

static HRESULT WINAPI menu_item_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    IInspectable *inner, *page_iface;
    struct page *page;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = create_page(NULL, &inner, &page_iface))) return hr;
    page = from_inner(inner); page->control_only = TRUE; page->is_menu_item = TRUE;
    IInspectable_Release(page_iface);
    *out = (IInspectable *)&page->menu_item; IMenuFlyoutItem_AddRef(&page->menu_item);
    IInspectable_Release(inner);
    return S_OK;
}
static const IActivationFactoryVtbl menu_item_factory_vtbl = {pivot_item_factory_query, dependency_factory_ref, dependency_factory_ref, factory_iids, factory_name, factory_trust, menu_item_factory_activate};
static IActivationFactory menu_item_factory = {&menu_item_factory_vtbl};
IActivationFactory *xaml_menu_flyout_item_factory = &menu_item_factory;
