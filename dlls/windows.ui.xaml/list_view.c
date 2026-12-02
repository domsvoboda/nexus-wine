/* ListView integration with XAML control composition. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct list_event { struct list_event *next; IUnknown *handler; INT64 token; };
struct list_row { struct list_row *next; IInspectable *item, *content; struct xaml_element *element; RECT bounds; };
struct list_view
{
    IListView iface;
    IItemsControl items;
    IListViewBase base;
    struct xaml_element element;
    struct weak_reference_source weak_source;
    IInspectable *inner, *framework, *dependency;
    IInspectable *item_vector, *source, *template, *template_selector, *panel, *style, *style_selector, *transitions;
    IXamlBinding *source_binding;
    IInspectable *header, *header_template, *header_transitions;
    HSTRING display_path;
    struct list_event *events;
    struct list_row *rows;
    INT64 next_token;
    INT32 selection_mode, incremental_trigger;
    DOUBLE fetch_size, loading_threshold;
    boolean swipe, drag, reorder, click;
    BOOL items_only;
};
static struct list_view *from_list(IListView *iface) { return CONTAINING_RECORD(iface, struct list_view, iface); }
static HRESULT WINAPI list_query(IListView *iface, REFIID iid, void **out)
{
    struct list_view *list = from_list(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || (!list->items_only && IsEqualGUID(iid, &IID_IListView))) *out = iface;
    else if (IsEqualGUID(iid, &IID_IItemsControl)) *out = &list->items;
    else if (!list->items_only && IsEqualGUID(iid, &IID_IListViewBase)) *out = &list->base;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &list->weak_source.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IControl) || IsEqualGUID(iid, &IID_IControl2) || IsEqualGUID(iid, &IID_IControl3) || IsEqualGUID(iid, &IID_IControl7) || IsEqualGUID(iid, &IID_IControlProtected)) return IInspectable_QueryInterface(list->inner, iid, out);
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(list->inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = list->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(list->inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = list->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &list->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &list->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &list->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &list->element.ui7;
    else return E_NOINTERFACE;
    IListView_AddRef(iface); return S_OK;
}
static ULONG WINAPI list_addref(IListView *iface) { return weak_reference_strong_add_ref(&from_list(iface)->weak_source); }
static ULONG WINAPI list_release(IListView *iface)
{
    struct list_view *list = from_list(iface); struct list_event *event; struct list_row *row;
    IInspectable **values[] = {&list->source, &list->template, &list->template_selector, &list->panel, &list->style, &list->style_selector, &list->transitions, &list->header, &list->header_template, &list->header_transitions};
    ULONG ref = weak_reference_strong_release(&list->weak_source); unsigned int i;
    if (!ref) { if (list->item_vector) { xaml_item_vector_set_changed(list->item_vector, NULL, NULL); IInspectable_Release(list->item_vector); } while ((event = list->events)) { list->events = event->next; IUnknown_Release(event->handler); free(event); } while ((row = list->rows)) { list->rows = row->next; if (row->element && row->element->parent == &list->element) row->element->parent = NULL; IInspectable_Release(row->item); IInspectable_Release(row->content); free(row); } for (i = 0; i < ARRAY_SIZE(values); ++i) if (*values[i]) IInspectable_Release(*values[i]); if (list->source_binding) IXamlBinding_Release(list->source_binding); WindowsDeleteString(list->display_path); if (list->inner) IInspectable_Release(list->inner); xaml_element_cleanup(&list->element); free(list); }
    return ref;
}
static HRESULT WINAPI list_iids(IListView *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI list_name(IListView *iface, HSTRING *out) { const WCHAR *name = iface && from_list(iface)->items_only ? L"Windows.UI.Xaml.Controls.ItemsControl" : L"Windows.UI.Xaml.Controls.ListView"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI list_trust(IListView *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IListViewVtbl list_vtbl = {list_query, list_addref, list_release, list_iids, list_name, list_trust};
DEFINE_IINSPECTABLE_(items, IItemsControl, struct list_view, from_items, items, &impl->iface)
DEFINE_IINSPECTABLE_(base, IListViewBase, struct list_view, from_base, base, &impl->iface)
#define OBJ(iface, from, prefix, name, field) \
static HRESULT WINAPI prefix##_get_##name(iface *self, IInspectable **out) { if (!out) return E_POINTER; *out = from(self)->field; if (*out) IInspectable_AddRef(*out); return S_OK; } \
static HRESULT WINAPI prefix##_set_##name(iface *self, IInspectable *value) { struct list_view *list = from(self); IInspectable *old = list->field; if (value) IInspectable_AddRef(value); list->field = value; if (old) IInspectable_Release(old); xaml_element_invalidate(&list->element); return S_OK; }
OBJ(IItemsControl, from_items, items, template_selector, template_selector)
OBJ(IItemsControl, from_items, items, panel, panel)
OBJ(IItemsControl, from_items, items, style, style)
OBJ(IItemsControl, from_items, items, style_selector, style_selector)
OBJ(IItemsControl, from_items, items, transitions, transitions)
OBJ(IListViewBase, from_base, base, header, header)
OBJ(IListViewBase, from_base, base, header_template, header_template)
OBJ(IListViewBase, from_base, base, header_transitions, header_transitions)
#undef OBJ
static HRESULT WINAPI items_get_source(IItemsControl *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_items(iface)->source; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI items_set_source(IItemsControl *iface, IInspectable *value)
{
    struct list_view *list = from_items(iface); IXamlBinding *binding = NULL;
    if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
    { if (list->source_binding) IXamlBinding_Release(list->source_binding); list->source_binding = binding; return S_OK; }
    if (list->source_binding) { IXamlBinding_Release(list->source_binding); list->source_binding = NULL; }
    if (value) IInspectable_AddRef(value); if (list->source) IInspectable_Release(list->source); list->source = value;
    xaml_element_invalidate(&list->element); return S_OK;
}
static void clear_rows(struct list_view *list);
static HRESULT WINAPI items_get_template(IItemsControl *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_items(iface)->template; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI items_set_template(IItemsControl *iface, IInspectable *value) { struct list_view *list = from_items(iface); IInspectable *old = list->template; if (value) IInspectable_AddRef(value); list->template = value; clear_rows(list); if (old) IInspectable_Release(old); xaml_element_invalidate(&list->element); return S_OK; }
static void items_changed(void *context) { struct list_view *list = context; xaml_element_invalidate(&list->element); }
static HRESULT WINAPI items_get_items(IItemsControl *iface, IInspectable **out)
{
    struct list_view *list = from_items(iface); HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!list->item_vector)
    {
        if (FAILED(hr = xaml_item_vector_create(&list->item_vector))) return hr;
        xaml_item_vector_set_changed(list->item_vector, items_changed, list);
    }
    *out = list->item_vector; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI items_get_path(IItemsControl *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_items(iface)->display_path, out); }
static HRESULT WINAPI items_set_path(IItemsControl *iface, HSTRING value) { HSTRING copy; HRESULT hr = WindowsDuplicateString(value, &copy); if (SUCCEEDED(hr)) { WindowsDeleteString(from_items(iface)->display_path); from_items(iface)->display_path = copy; } return hr; }
static HRESULT WINAPI items_get_stub(IItemsControl *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI items_set_stub(IItemsControl *iface, IInspectable *value) { return E_NOTIMPL; }
static HRESULT WINAPI items_grouping(IItemsControl *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static const IItemsControlVtbl items_vtbl = {items_QueryInterface, items_AddRef, items_Release, items_GetIids, items_GetRuntimeClassName, items_GetTrustLevel,
    items_get_source, items_set_source, items_get_items, items_get_template, items_set_template, items_get_template_selector, items_set_template_selector,
    items_get_panel, items_set_panel, items_get_path, items_set_path, items_get_style, items_set_style, items_get_style_selector, items_set_style_selector,
    items_get_stub, items_get_transitions, items_set_transitions, items_get_stub, items_get_stub, items_set_stub, items_grouping};
#define SCALAR(name, type, field) static HRESULT WINAPI base_get_##name(IListViewBase *iface, type *out) { if (!out) return E_POINTER; *out = from_base(iface)->field; return S_OK; } static HRESULT WINAPI base_set_##name(IListViewBase *iface, type value) { from_base(iface)->field = value; return S_OK; }
SCALAR(selection, INT32, selection_mode) SCALAR(swipe, boolean, swipe) SCALAR(drag, boolean, drag) SCALAR(reorder, boolean, reorder) SCALAR(click, boolean, click) SCALAR(fetch, DOUBLE, fetch_size) SCALAR(threshold, DOUBLE, loading_threshold) SCALAR(trigger, INT32, incremental_trigger)
#undef SCALAR
static HRESULT WINAPI base_get_selected(IListViewBase *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI base_add_click(IListViewBase *iface, IUnknown *handler, EventRegistrationToken *token) { struct list_view *list = from_base(iface); struct list_event *event; if (!handler || !token) return E_POINTER; if (!(event = calloc(1, sizeof(*event)))) return E_OUTOFMEMORY; event->handler = handler; IUnknown_AddRef(handler); event->token = ++list->next_token; event->next = list->events; list->events = event; token->value = event->token; return S_OK; }
static HRESULT WINAPI base_remove_click(IListViewBase *iface, EventRegistrationToken token) { struct list_event **cursor, *event; for (cursor = &from_base(iface)->events; (event = *cursor); cursor = &event->next) if (event->token == token.value) { *cursor = event->next; IUnknown_Release(event->handler); free(event); break; } return S_OK; }
static HRESULT WINAPI base_add_drag(IListViewBase *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI base_remove_drag(IListViewBase *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI base_scroll(IListViewBase *iface, IInspectable *item) { return E_NOTIMPL; }
static HRESULT WINAPI base_select_all(IListViewBase *iface) { return E_NOTIMPL; }
static HRESULT WINAPI base_load_more(IListViewBase *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI base_scroll_aligned(IListViewBase *iface, IInspectable *item, INT32 alignment) { return E_NOTIMPL; }
static const IListViewBaseVtbl base_vtbl = {base_QueryInterface, base_AddRef, base_Release, base_GetIids, base_GetRuntimeClassName, base_GetTrustLevel,
    base_get_selected, base_get_selection, base_set_selection, base_get_swipe, base_set_swipe, base_get_drag, base_set_drag, base_get_reorder, base_set_reorder,
    base_get_click, base_set_click, base_get_fetch, base_set_fetch, base_get_threshold, base_set_threshold, base_get_trigger, base_set_trigger,
    base_add_click, base_remove_click, base_add_drag, base_remove_drag, base_scroll, base_select_all, base_load_more, base_scroll_aligned,
    base_get_header, base_set_header, base_get_header_template, base_set_header_template, base_get_header_transitions, base_set_header_transitions};
static void clear_rows(struct list_view *list)
{
    struct list_row *row;
    while ((row = list->rows))
    {
        list->rows = row->next;
        if (row->element && row->element->template_component)
        {
            IDataTemplateComponent *component = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface(row->element->template_component, &IID_IDataTemplateComponent, (void **)&component)))
            { IDataTemplateComponent_Recycle(component); IDataTemplateComponent_Release(component); }
        }
        if (row->element && row->element->template_extension) IDataTemplateExtension_ResetTemplate(row->element->template_extension);
        if (row->element && row->element->parent == &list->element) row->element->parent = NULL;
        IInspectable_Release(row->item); IInspectable_Release(row->content); free(row);
    }
}
static HRESULT sync_rows(struct list_view *list)
{
    IVector_IInspectable *source = NULL;
    IBindableVector *bindable = NULL;
    IDataTemplate *template = NULL;
    IDataTemplateSelector *selector = NULL;
    IInspectable *item = NULL, *content = NULL, *ui = NULL;
    IInspectable *selected_template = NULL;
    IFrameworkElement *framework = NULL;
    struct list_row *row, **tail;
    UINT32 count = 0, i;
    HRESULT hr;
    if (list->source_binding)
    {
        IInspectable *resolved = NULL;
        hr = xaml_binding_resolve(&list->element, list->source_binding, &resolved);
        if (SUCCEEDED(hr) && resolved != list->source)
        { if (list->source) IInspectable_Release(list->source); list->source = resolved; resolved = NULL; }
        if (resolved) IInspectable_Release(resolved);
        if (FAILED(hr) && hr != E_NOTIMPL) return hr;
    }
    if (!list->source && !list->item_vector) { clear_rows(list); return S_OK; }
    hr = IInspectable_QueryInterface(list->source ? list->source : list->item_vector, &IID_IVector_IInspectable, (void **)&source);
    if (FAILED(hr)) hr = IInspectable_QueryInterface(list->source ? list->source : list->item_vector, &IID_IBindableVector, (void **)&bindable);
    if (FAILED(hr)) return hr;
    if (FAILED(hr = source ? IVector_IInspectable_get_Size(source, &count) : IBindableVector_get_Size(bindable, &count))) goto done;
    row = list->rows;
    for (i = 0; i < count && row; ++i, row = row->next)
    {
        if (FAILED(hr = source ? IVector_IInspectable_GetAt(source, i, &item) : IBindableVector_GetAt(bindable, i, &item))) goto done;
        if (item != row->item) { IInspectable_Release(item); item = NULL; break; }
        IInspectable_Release(item); item = NULL;
    }
    if (i == count && !row) { hr = S_OK; goto done; }
    clear_rows(list);
    if (!list->template && !list->template_selector && count) { hr = E_NOTIMPL; goto done; }
    if (count && list->template && FAILED(hr = IInspectable_QueryInterface(list->template, &IID_IDataTemplate, (void **)&template))) goto done;
    if (count && !template && FAILED(hr = IInspectable_QueryInterface(list->template_selector, &IID_IDataTemplateSelector, (void **)&selector))) goto done;
    tail = &list->rows;
    for (i = 0; i < count; ++i)
    {
        if (FAILED(hr = source ? IVector_IInspectable_GetAt(source, i, &item) : IBindableVector_GetAt(bindable, i, &item))) break;
        if (selector)
        {
            hr = IDataTemplateSelector_SelectTemplate(selector, item, (IInspectable *)&list->items, &selected_template);
            if (SUCCEEDED(hr) && selected_template) hr = IInspectable_QueryInterface(selected_template, &IID_IDataTemplate, (void **)&template);
            if (selected_template) { IInspectable_Release(selected_template); selected_template = NULL; }
            if (SUCCEEDED(hr) && !template) hr = E_NOTIMPL;
            if (FAILED(hr)) break;
        }
        if (FAILED(hr = IDataTemplate_LoadContent(template, &content))) break;
        if (selector) { IDataTemplate_Release(template); template = NULL; }
        if (FAILED(hr = IInspectable_QueryInterface(content, &xaml_iid_ui_element, (void **)&ui))) break;
        if (FAILED(hr = IInspectable_QueryInterface(content, &IID_IFrameworkElement, (void **)&framework))) break;
        if (FAILED(hr = IFrameworkElement_put_DataContext(framework, item))) break;
        if (!(row = calloc(1, sizeof(*row)))) { hr = E_OUTOFMEMORY; break; }
        row->element = xaml_element_from_interface(ui);
        if (!row->element || row->element->parent) { free(row); hr = E_INVALIDARG; break; }
        if (row->element->template_component)
        {
            IDataTemplateComponent *component = NULL;
            INT32 phase = 0, next = -1; UINT32 iterations = 0;
            hr = IInspectable_QueryInterface(row->element->template_component, &IID_IDataTemplateComponent, (void **)&component);
            if (SUCCEEDED(hr))
            {
                do { next = -1; hr = IDataTemplateComponent_ProcessBindings(component, item, i, phase, &next); phase = next; }
                while (SUCCEEDED(hr) && phase >= 0 && ++iterations < 64);
                if (SUCCEEDED(hr) && phase >= 0) hr = E_NOTIMPL;
                IDataTemplateComponent_Release(component);
            }
            if (FAILED(hr)) { free(row); break; }
        }
        else if (row->element->template_extension)
        {
            UINT32 phase = 0; boolean more;
            do { hr = IDataTemplateExtension_ProcessBinding(row->element->template_extension, phase++, &more); }
            while (SUCCEEDED(hr) && more && phase < 64);
            if (SUCCEEDED(hr) && more) hr = E_NOTIMPL;
            if (FAILED(hr)) { free(row); break; }
        }
        row->element->parent = &list->element; row->item = item; item = NULL; row->content = content; content = NULL;
        *tail = row; tail = &row->next;
        IFrameworkElement_Release(framework); framework = NULL; IInspectable_Release(ui); ui = NULL;
    }
    if (FAILED(hr)) clear_rows(list);
done:
    if (framework) IFrameworkElement_Release(framework);
    if (ui) IInspectable_Release(ui);
    if (content) IInspectable_Release(content);
    if (item) IInspectable_Release(item);
    if (template) IDataTemplate_Release(template);
    if (selector) IDataTemplateSelector_Release(selector);
    if (source) IVector_IInspectable_Release(source);
    if (bindable) IBindableVector_Release(bindable);
    return hr;
}
static LONG list_measure(struct xaml_element *element, HDC dc, LONG width)
{
    struct list_view *list = from_list((IListView *)element->owner); struct list_row *row; LONG height = 0;
    if (FAILED(sync_rows(list))) return 0;
    for (row = list->rows; row; row = row->next) height += xaml_element_measure(row->element, dc, width);
    return height;
}
static void list_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct list_view *list = from_list((IListView *)element->owner); struct list_row *row; RECT rect = *bounds; HRESULT hr;
    if (FAILED(hr = sync_rows(list))) { WARN("list item realization failed %#lx\n", hr); return; }
    for (row = list->rows; row; row = row->next)
    {
        rect.bottom = min(bounds->bottom, rect.top + xaml_element_measure(row->element, dc, bounds->right - bounds->left));
        row->bounds = rect; xaml_element_draw(row->element, dc, &rect); rect.top = rect.bottom;
        if (rect.top >= bounds->bottom) break;
    }
}
static struct xaml_element *list_hit(struct xaml_element *element, POINT point) { return element; }
static void list_loaded(struct xaml_element *element)
{ struct list_view *list = from_list((IListView *)element->owner); struct list_row *row; xaml_framework_loaded(list->inner); if (SUCCEEDED(sync_rows(list))) for (row = list->rows; row; row = row->next) xaml_element_loaded(row->element); }
static const struct xaml_element_ops list_ops = {list_measure, list_draw, list_hit, list_loaded};
struct item_args { IItemClickEventArgs iface; LONG ref; IInspectable *item; };
static struct item_args *from_args(IItemClickEventArgs *iface) { return CONTAINING_RECORD(iface, struct item_args, iface); }
static HRESULT WINAPI args_query(IItemClickEventArgs *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IItemClickEventArgs)) return E_NOINTERFACE; *out = iface; IItemClickEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI args_addref(IItemClickEventArgs *iface) { return InterlockedIncrement(&from_args(iface)->ref); }
static ULONG WINAPI args_release(IItemClickEventArgs *iface) { struct item_args *args = from_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) { IInspectable_Release(args->item); free(args); } return ref; }
static HRESULT WINAPI args_iids(IItemClickEventArgs *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI args_name(IItemClickEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.ItemClickEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI args_trust(IItemClickEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI args_item(IItemClickEventArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->item; IInspectable_AddRef(*out); return S_OK; }
static const IItemClickEventArgsVtbl args_vtbl = {args_query, args_addref, args_release, args_iids, args_name, args_trust, args_item};
HRESULT xaml_list_view_click(struct xaml_element *element, POINT point)
{
    struct list_view *list; struct list_row *row; struct list_event *event;
    struct item_args *args; IItemClickEventHandler **handlers; UINT32 count = 0, i = 0; HRESULT hr = S_OK;
    if (!element || element->ops != &list_ops) return S_FALSE;
    list = from_list((IListView *)element->owner);
    if (!list->click) return S_OK;
    for (row = list->rows; row && !PtInRect(&row->bounds, point); row = row->next) ;
    if (!row) return S_OK;
    for (event = list->events; event; event = event->next) ++count;
    if (!(handlers = calloc(count, sizeof(*handlers))) && count) return E_OUTOFMEMORY;
    if (!(args = calloc(1, sizeof(*args)))) { free(handlers); return E_OUTOFMEMORY; }
    args->iface.lpVtbl = &args_vtbl; args->ref = 1; args->item = row->item; IInspectable_AddRef(args->item);
    for (event = list->events; event; event = event->next) { handlers[i] = (IItemClickEventHandler *)event->handler; IItemClickEventHandler_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i) { HRESULT result = IItemClickEventHandler_Invoke(handlers[i], (IInspectable *)&list->iface, &args->iface); if (FAILED(result) && SUCCEEDED(hr)) hr = result; IItemClickEventHandler_Release(handlers[i]); }
    IItemClickEventArgs_Release(&args->iface); free(handlers); return hr;
}
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return list_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return list_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return list_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct list_view *list; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!(list = calloc(1, sizeof(*list)))) return E_OUTOFMEMORY;
    list->iface.lpVtbl = &list_vtbl; list->items.lpVtbl = &items_vtbl; list->base.lpVtbl = &base_vtbl;
    if (FAILED(hr = weak_reference_source_init(&list->weak_source, (IUnknown *)&list->iface))) { free(list); return hr; }
    xaml_element_init(&list->element, (IInspectable *)&list->iface, &list_ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&list->iface, &list->element, &list->inner, &list->framework, &list->dependency))) { weak_reference_strong_release(&list->weak_source); free(list); return hr; }
    *out = (IInspectable *)&list->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_list_view_factory = &factory;
static HRESULT WINAPI items_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    IInspectable *object = NULL; struct list_view *list; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    hr = factory_activate(iface, &object);
    if (SUCCEEDED(hr))
    {
        list = from_list((IListView *)object); list->items_only = TRUE;
        hr = IListView_QueryInterface(&list->iface, &IID_IItemsControl, (void **)out);
    }
    if (object) IInspectable_Release(object); return hr;
}
static const IActivationFactoryVtbl items_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, items_factory_activate};
static IActivationFactory items_factory = {&items_factory_vtbl};
IActivationFactory *xaml_items_control_factory = &items_factory;
