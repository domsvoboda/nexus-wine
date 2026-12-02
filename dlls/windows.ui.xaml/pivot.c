/* XAML Pivot: selection and its logical item collection. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct pivot_event { struct pivot_event *next; IUnknown *handler; INT64 token; unsigned int kind; };
struct pivot
{
    IPivot iface;
    struct xaml_element element;
    struct weak_reference_source weak_source;
    IInspectable *framework_inner, *framework, *dependency, *title, *title_template, *header_template;
    IElementVector *children;
    struct pivot_event *events;
    INT64 next_token;
    INT32 selected;
    BOOL selected_explicit, is_loaded;
    boolean locked;
};
static struct pivot *from_pivot(IPivot *iface) { return CONTAINING_RECORD(iface, struct pivot, iface); }
static HRESULT WINAPI pivot_query(IPivot *iface, REFIID iid, void **out)
{
    struct pivot *p = from_pivot(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IPivot)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &p->weak_source.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IControl) || IsEqualGUID(iid, &IID_IControl2) || IsEqualGUID(iid, &IID_IControl3) || IsEqualGUID(iid, &IID_IControl7) || IsEqualGUID(iid, &IID_IControlProtected)) return IInspectable_QueryInterface(p->framework_inner, iid, out);
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(p->framework_inner, iid, out); else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = p->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(p->framework_inner, iid, out); else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = p->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &p->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &p->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &p->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &p->element.ui7;
    else return E_NOINTERFACE;
    IPivot_AddRef(iface); return S_OK;
}
static ULONG WINAPI pivot_addref(IPivot *iface) { return weak_reference_strong_add_ref(&from_pivot(iface)->weak_source); }
static ULONG WINAPI pivot_release(IPivot *iface)
{
    struct pivot *p = from_pivot(iface); struct pivot_event *event;
    ULONG ref = weak_reference_strong_release(&p->weak_source);
    if (!ref) { while ((event = p->events)) { p->events = event->next; IUnknown_Release(event->handler); free(event); } xaml_element_vector_detach(p->children); IElementVector_Release(p->children); if (p->framework_inner) IInspectable_Release(p->framework_inner); if (p->title) IInspectable_Release(p->title); if (p->title_template) IInspectable_Release(p->title_template); if (p->header_template) IInspectable_Release(p->header_template); xaml_element_cleanup(&p->element); free(p); }
    return ref;
}
static HRESULT WINAPI pivot_iids(IPivot *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI pivot_name(IPivot *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Pivot"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI pivot_trust(IPivot *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define OBJECT(name, field) static HRESULT WINAPI pivot_get_##name(IPivot *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_pivot(iface)->field; if (*out) IInspectable_AddRef(*out); return S_OK; } static HRESULT WINAPI pivot_set_##name(IPivot *iface, IInspectable *value) { struct pivot *p = from_pivot(iface); IInspectable *old = p->field; if (value) IInspectable_AddRef(value); p->field = value; if (old) IInspectable_Release(old); return S_OK; }
OBJECT(title, title) OBJECT(title_template, title_template) OBJECT(header_template, header_template)
#undef OBJECT
static INT32 pivot_effective_index(struct pivot *p) { UINT32 count=0; if (p->selected_explicit) return p->selected; IElementVector_get_Size(p->children,&count); return count ? 0 : -1; }
static HRESULT WINAPI pivot_get_index(IPivot *iface, INT32 *out) { if (!out) return E_POINTER; *out = pivot_effective_index(from_pivot(iface)); return S_OK; }
static struct xaml_element *selected_child(struct pivot *p);
static HRESULT WINAPI pivot_set_index(IPivot *iface, INT32 value)
{
    struct pivot *p = from_pivot(iface);
    INT32 previous = pivot_effective_index(p);
    UINT32 count;
    IElementVector_get_Size(p->children, &count);
    if (value < -1 || (value >= 0 && (UINT32)value >= count)) return E_INVALIDARG;
    p->selected = value; p->selected_explicit = TRUE;
    if (previous != value && p->is_loaded) xaml_element_loaded(selected_child(p));
    xaml_element_invalidate(&p->element);
    return S_OK;
}
static HRESULT WINAPI pivot_get_item(IPivot *iface, IInspectable **out) { struct pivot *p = from_pivot(iface); INT32 selected=pivot_effective_index(p); if (!out) return E_POINTER; *out = NULL; return selected < 0 ? S_OK : IElementVector_GetAt(p->children, selected, out); }
static HRESULT WINAPI pivot_set_item(IPivot *iface, IInspectable *value) { struct pivot *p = from_pivot(iface); UINT32 index; boolean found; HRESULT hr; if (!value) return pivot_set_index(iface, -1); hr = IElementVector_IndexOf(p->children, value, &index, &found); if (FAILED(hr)) return hr; return found ? pivot_set_index(iface, index) : E_INVALIDARG; }
static HRESULT WINAPI pivot_get_locked(IPivot *iface, boolean *out) { if (!out) return E_POINTER; *out = from_pivot(iface)->locked; return S_OK; }
static HRESULT WINAPI pivot_set_locked(IPivot *iface, boolean value) { from_pivot(iface)->locked = !!value; return S_OK; }
static HRESULT add_event(IPivot *iface, IUnknown *handler, EventRegistrationToken *token, unsigned int kind)
{ struct pivot *p = from_pivot(iface); struct pivot_event *e; if (!handler || !token) return E_POINTER; if (!(e = malloc(sizeof(*e)))) return E_OUTOFMEMORY; e->handler = handler; IUnknown_AddRef(handler); e->kind = kind; e->token = ++p->next_token; e->next = p->events; p->events = e; token->value = e->token; return S_OK; }
static HRESULT remove_event(IPivot *iface, EventRegistrationToken token, unsigned int kind)
{ struct pivot_event **cursor, *e; for (cursor = &from_pivot(iface)->events; (e = *cursor); cursor = &e->next) if (e->token == token.value && e->kind == kind) { *cursor = e->next; IUnknown_Release(e->handler); free(e); break; } return S_OK; }
#define EVENT(name, kind) static HRESULT WINAPI add_##name(IPivot *iface, IUnknown *handler, EventRegistrationToken *token) { return add_event(iface, handler, token, kind); } static HRESULT WINAPI remove_##name(IPivot *iface, EventRegistrationToken token) { return remove_event(iface, token, kind); }
EVENT(selection, 0) EVENT(loading, 1) EVENT(loaded, 2) EVENT(unloading, 3) EVENT(unloaded, 4)
#undef EVENT
static const IPivotVtbl pivot_vtbl = {pivot_query, pivot_addref, pivot_release, pivot_iids, pivot_name, pivot_trust,
    pivot_get_title, pivot_set_title, pivot_get_title_template, pivot_set_title_template, pivot_get_header_template, pivot_set_header_template,
    pivot_get_index, pivot_set_index, pivot_get_item, pivot_set_item, pivot_get_locked, pivot_set_locked,
    add_selection, remove_selection, add_loading, remove_loading, add_loaded, remove_loaded, add_unloading, remove_unloading, add_unloaded, remove_unloaded};
static struct xaml_element *selected_child(struct pivot *p)
{ IInspectable *item = NULL; struct xaml_element *element = NULL; INT32 selected=pivot_effective_index(p); if (selected >= 0 && SUCCEEDED(IElementVector_GetAt(p->children, selected, &item))) { element = xaml_element_from_interface(item); IInspectable_Release(item); } return element; }
static LONG pivot_measure(struct xaml_element *element, HDC dc, LONG width) { struct pivot *p=from_pivot((IPivot *)element->owner); struct xaml_element *child=selected_child(p); UINT32 count=0; IElementVector_get_Size(p->children,&count); return (count ? 48 : 0) + (child ? xaml_element_measure(child, dc, width) : 0); }
static void pivot_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct pivot *p=from_pivot((IPivot *)element->owner); struct xaml_element *child=selected_child(p), *header;
    IInspectable *item=NULL,*header_object=NULL,*ui=NULL; IPivotItem *pivot_item=NULL;
    RECT body=*bounds, label; UINT32 i,count=0; LONG x=bounds->left, width;
    IElementVector_get_Size(p->children,&count);
    for (i=0;i<count && x<bounds->right;++i)
    {
        if (FAILED(IElementVector_GetAt(p->children,i,&item))) continue;
        if (SUCCEEDED(IInspectable_QueryInterface(item,&IID_IPivotItem,(void **)&pivot_item)) &&
            SUCCEEDED(IPivotItem_get_Header(pivot_item,&header_object)) && header_object &&
            SUCCEEDED(IInspectable_QueryInterface(header_object,&xaml_iid_ui_element,(void **)&ui)) &&
            (header=xaml_element_from_interface(ui)))
        {
            width=xaml_element_measure_width(header,dc,max(0,bounds->right-x-24));
            label=(RECT){x+12,bounds->top,x+12+width,min(bounds->bottom,bounds->top+48)};
            xaml_element_draw(header,dc,&label);
            if ((INT32)i==pivot_effective_index(p)) { RECT underline={label.left,bounds->top+45,label.right,min(bounds->bottom,bounds->top+47)}; FillRect(dc,&underline,(HBRUSH)GetStockObject(BLACK_BRUSH)); }
            x+=width+24;
        }
        if (ui) { IInspectable_Release(ui); ui=NULL; } if (header_object) { IInspectable_Release(header_object); header_object=NULL; }
        if (pivot_item) { IPivotItem_Release(pivot_item); pivot_item=NULL; } IInspectable_Release(item); item=NULL;
    }
    if (count) body.top=min(body.bottom,body.top+48);
    if (child) xaml_element_draw(child,dc,&body);
}
static const struct xaml_element_ops pivot_ops;
static struct xaml_element *pivot_hit(struct xaml_element *element, POINT point)
{
    struct xaml_element *child;
    if (point.y >= element->bounds.top && point.y < element->bounds.top + 48) return element;
    child = selected_child(from_pivot((IPivot *)element->owner));
    return child ? xaml_element_hit_test(child, point) : NULL;
}
HRESULT xaml_pivot_click(struct xaml_element *element, POINT point)
{
    struct pivot *p;
    IInspectable *item = NULL, *header_object = NULL, *ui = NULL;
    IPivotItem *pivot_item = NULL;
    struct xaml_element *header;
    UINT32 i, count = 0;
    HRESULT hr = S_FALSE;
    if (!element || element->ops != &pivot_ops) return S_FALSE;
    p = from_pivot((IPivot *)element->owner);
    TRACE("pivot click at %ld,%ld\n", point.x, point.y);
    if (p->locked) return S_OK;
    IElementVector_get_Size(p->children, &count);
    for (i = 0; i < count; ++i)
    {
        if (SUCCEEDED(IElementVector_GetAt(p->children, i, &item)) &&
            SUCCEEDED(IInspectable_QueryInterface(item, &IID_IPivotItem, (void **)&pivot_item)) &&
            SUCCEEDED(IPivotItem_get_Header(pivot_item, &header_object)) && header_object &&
            SUCCEEDED(IInspectable_QueryInterface(header_object, &xaml_iid_ui_element, (void **)&ui)) &&
            (header = xaml_element_from_interface(ui)) && point.x >= header->bounds.left - 12 &&
            point.x < header->bounds.right + 12)
        {
            hr = pivot_set_index(&p->iface, i);
            TRACE("pivot selected item %u result %#lx\n", i, hr);
        }
        if (ui) { IInspectable_Release(ui); ui = NULL; }
        if (header_object) { IInspectable_Release(header_object); header_object = NULL; }
        if (pivot_item) { IPivotItem_Release(pivot_item); pivot_item = NULL; }
        if (item) { IInspectable_Release(item); item = NULL; }
        if (hr != S_FALSE) break;
    }
    return hr == S_FALSE ? S_OK : hr;
}
static void pivot_loaded(struct xaml_element *element) { struct pivot *p = from_pivot((IPivot *)element->owner); p->is_loaded = TRUE; xaml_element_loaded(selected_child(p)); }
static const struct xaml_element_ops pivot_ops = {pivot_measure, pivot_draw, pivot_hit, pivot_loaded};
HRESULT xaml_pivot_get_children(IInspectable *object, IInspectable **out)
{ IPivot *iface; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IPivot, (void **)&iface))) return hr; if (iface->lpVtbl != &pivot_vtbl) hr = E_NOINTERFACE; else { *out = (IInspectable *)from_pivot(iface)->children; IInspectable_AddRef(*out); } IPivot_Release(iface); return hr; }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return pivot_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return pivot_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return pivot_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct pivot *p; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY;
    p->iface.lpVtbl = &pivot_vtbl; p->selected = -1;
    if (FAILED(hr = weak_reference_source_init(&p->weak_source, (IUnknown *)&p->iface))) { free(p); return hr; }
    xaml_element_init(&p->element, (IInspectable *)&p->iface, &pivot_ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&p->iface, &p->element, &p->framework_inner, &p->framework, &p->dependency))) { weak_reference_strong_release(&p->weak_source); free(p); return hr; }
    if (FAILED(hr = xaml_element_vector_create(&p->element, &p->children))) { IInspectable_Release(p->framework_inner); weak_reference_strong_release(&p->weak_source); free(p); return hr; }
    *out = (IInspectable *)&p->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_pivot_factory = &factory;
