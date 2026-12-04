/* Composable Windows.UI.Xaml.Controls.Panel base. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct panel_base
{
    IInspectable inner;
    IPanel panel;
    struct weak_reference_source weak_source;
    IWeakReferenceSource exposed_weak_source;
    IUnknown weak_adapter;
    IInspectable *outer, *framework_inner, *framework, *dependency, *background;
    IElementVector *children;
    struct xaml_element element;
};
static struct panel_base *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct panel_base, inner); }
static struct panel_base *from_panel(IPanel *iface) { return CONTAINING_RECORD(iface, struct panel_base, panel); }
static HRESULT WINAPI panel_query(IPanel *, REFIID, void **);
static ULONG WINAPI panel_addref(IPanel *);
static ULONG WINAPI panel_release(IPanel *);
static HRESULT local_query(struct panel_base *panel, REFIID iid, void **out)
{
    TRACE("panel inner %p outer %p iid %s\n", panel, panel->outer, debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable))
    { *out = &panel->inner; IInspectable_AddRef(&panel->inner); return S_OK; }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &panel->exposed_weak_source;
    else if (IsEqualGUID(iid, &IID_IPanel)) *out = &panel->panel;
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = panel->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = panel->dependency;
    else if ((IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3)) || IsEqualGUID(iid, &xaml_iid_framework_element7) || IsEqualGUID(iid, &xaml_iid_dependency_object2))
        return IInspectable_QueryInterface(panel->framework_inner, iid, out);
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &panel->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &panel->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &panel->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &panel->element.ui7;
    else { TRACE("panel base does not expose %s\n", debugstr_guid(iid)); return E_NOINTERFACE; }
    IInspectable_AddRef((IInspectable *)*out);
    return S_OK;
}
static ULONG release_inner(struct panel_base *panel)
{
    ULONG ref = weak_reference_strong_release(&panel->weak_source);
    if (!ref)
    {
        xaml_element_vector_detach(panel->children);
        IElementVector_Release(panel->children);
        if (panel->background) IInspectable_Release(panel->background);
        if (panel->framework_inner) IInspectable_Release(panel->framework_inner);
        xaml_element_cleanup(&panel->element);
        free(panel);
    }
    return ref;
}
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out) { return local_query(from_inner(iface), iid, out); }
static ULONG WINAPI inner_addref(IInspectable *iface) { return weak_reference_strong_add_ref(&from_inner(iface)->weak_source); }
static ULONG WINAPI inner_release(IInspectable *iface) { return release_inner(from_inner(iface)); }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count=0; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[]=L"Windows.UI.Xaml.Controls.Panel"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl={inner_query,inner_addref,inner_release,inner_iids,inner_name,inner_trust};
static struct panel_base *from_adapter(IUnknown *iface) { return CONTAINING_RECORD(iface, struct panel_base, weak_adapter); }
static struct panel_base *from_exposed_source(IWeakReferenceSource *iface) { return CONTAINING_RECORD(iface, struct panel_base, exposed_weak_source); }
static HRESULT WINAPI adapter_query(IUnknown *iface, REFIID iid, void **out)
{ struct panel_base *panel=from_adapter(iface); return panel->outer ? IInspectable_QueryInterface(panel->outer,iid,out) : local_query(panel,iid,out); }
static ULONG WINAPI adapter_addref(IUnknown *iface) { return weak_reference_strong_add_ref(&from_adapter(iface)->weak_source); }
static ULONG WINAPI adapter_release(IUnknown *iface) { return release_inner(from_adapter(iface)); }
static const IUnknownVtbl adapter_vtbl={adapter_query,adapter_addref,adapter_release};
static HRESULT WINAPI source_query(IWeakReferenceSource *iface, REFIID iid, void **out)
{ struct panel_base *panel=from_exposed_source(iface); return panel->outer ? IInspectable_QueryInterface(panel->outer,iid,out) : local_query(panel,iid,out); }
static ULONG WINAPI source_addref(IWeakReferenceSource *iface) { struct panel_base *panel=from_exposed_source(iface); return panel->outer ? IInspectable_AddRef(panel->outer) : weak_reference_strong_add_ref(&panel->weak_source); }
static ULONG WINAPI source_release(IWeakReferenceSource *iface) { struct panel_base *panel=from_exposed_source(iface); return panel->outer ? IInspectable_Release(panel->outer) : release_inner(panel); }
static HRESULT WINAPI source_get(IWeakReferenceSource *iface, IWeakReference **out)
{ if (!out) return E_POINTER; *out=from_exposed_source(iface)->weak_source.weak_reference; IWeakReference_AddRef(*out); return S_OK; }
static const IWeakReferenceSourceVtbl exposed_source_vtbl={source_query,source_addref,source_release,source_get};

static HRESULT WINAPI panel_query(IPanel *iface, REFIID iid, void **out) { struct panel_base *panel=from_panel(iface); return panel->outer ? IInspectable_QueryInterface(panel->outer,iid,out) : local_query(panel,iid,out); }
static ULONG WINAPI panel_addref(IPanel *iface) { struct panel_base *panel=from_panel(iface); return panel->outer ? IInspectable_AddRef(panel->outer) : weak_reference_strong_add_ref(&panel->weak_source); }
static ULONG WINAPI panel_release(IPanel *iface) { struct panel_base *panel=from_panel(iface); return panel->outer ? IInspectable_Release(panel->outer) : release_inner(panel); }
static HRESULT WINAPI panel_iids(IPanel *iface, ULONG *count, IID **out) { return inner_iids(NULL,count,out); }
static HRESULT WINAPI panel_name(IPanel *iface, HSTRING *out) { return inner_name(NULL,out); }
static HRESULT WINAPI panel_trust(IPanel *iface, TrustLevel *out) { return inner_trust(NULL,out); }
static HRESULT WINAPI panel_children(IPanel *iface, IInspectable **out) { if (!out) return E_POINTER; *out=(IInspectable *)from_panel(iface)->children; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI panel_get_background(IPanel *iface, IInspectable **out) { if (!out) return E_POINTER; *out=from_panel(iface)->background; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI panel_set_background(IPanel *iface, IInspectable *value) { struct panel_base *panel=from_panel(iface); IInspectable *old=panel->background; if (value) IInspectable_AddRef(value); panel->background=value; if (old) IInspectable_Release(old); xaml_element_invalidate(&panel->element); return S_OK; }
static HRESULT WINAPI panel_items_host(IPanel *iface, boolean *out) { if (!out) return E_POINTER; *out=FALSE; return S_OK; }
static HRESULT WINAPI panel_get_transitions(IPanel *iface, IInspectable **out) { if (out) *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI panel_set_transitions(IPanel *iface, IInspectable *value) { return E_NOTIMPL; }
static const IPanelVtbl panel_vtbl={panel_query,panel_addref,panel_release,panel_iids,panel_name,panel_trust,panel_children,panel_get_background,panel_set_background,panel_items_host,panel_get_transitions,panel_set_transitions};
static LONG measure(struct xaml_element *element,HDC dc,LONG width)
{
    struct panel_base *panel=CONTAINING_RECORD(element,struct panel_base,element);
    IInspectable *item; UINT32 i,count; LONG height=0;
    IElementVector_get_Size(panel->children,&count);
    for (i=0;i<count;++i) if (SUCCEEDED(IElementVector_GetAt(panel->children,i,&item)))
    { struct xaml_element *child=xaml_element_from_interface(item); if (child) height=max(height,xaml_element_measure(child,dc,width)); IInspectable_Release(item); }
    return height;
}
static void draw(struct xaml_element *element,HDC dc,const RECT *bounds)
{
    struct panel_base *panel=CONTAINING_RECORD(element,struct panel_base,element);
    IInspectable *item; UINT32 i,count;
    xaml_brush_fill(panel->background,dc,bounds);
    IElementVector_get_Size(panel->children,&count);
    for (i=0;i<count;++i) if (SUCCEEDED(IElementVector_GetAt(panel->children,i,&item)))
    { struct xaml_element *child=xaml_element_from_interface(item); if (child) xaml_element_draw(child,dc,bounds); IInspectable_Release(item); }
}
static struct xaml_element *hit(struct xaml_element *element,POINT point)
{
    struct panel_base *panel=CONTAINING_RECORD(element,struct panel_base,element);
    IInspectable *item; UINT32 count; struct xaml_element *result=NULL;
    IElementVector_get_Size(panel->children,&count);
    while (count--) if (SUCCEEDED(IElementVector_GetAt(panel->children,count,&item)))
    { struct xaml_element *child=xaml_element_from_interface(item); if (child) result=xaml_element_hit_test(child,point); IInspectable_Release(item); if (result) break; }
    return result ? result : panel->background ? element : NULL;
}
static void loaded(struct xaml_element *element) { struct panel_base *panel=CONTAINING_RECORD(element,struct panel_base,element); xaml_framework_loaded(panel->framework_inner); xaml_element_vector_loaded(panel->children); }
static const struct xaml_element_ops ops={measure,draw,hit,loaded};
struct factory { IActivationFactory activation; IPanelFactory composable; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{ if (!out) return E_POINTER; *out=NULL; if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IActivationFactory)) *out=iface; else if (IsEqualGUID(iid,&IID_IPanelFactory)) *out=&factory.composable; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out) { return inner_iids(NULL,count,out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out) { return inner_name(NULL,out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out) { return inner_trust(NULL,out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface,IInspectable **out) { if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl={factory_query,factory_ref,factory_ref,factory_iids,factory_name,factory_trust,factory_activate};
DEFINE_IINSPECTABLE_(composable, IPanelFactory, struct factory, from_factory, composable, &impl->activation)
static HRESULT WINAPI factory_create(IPanelFactory *iface,IInspectable *outer,IInspectable **inner,IPanel **out)
{
    struct panel_base *panel;
    IInspectable *owner;
    HRESULT hr;
    if (!inner || !out) return E_POINTER;
    *inner=NULL; *out=NULL;
    if (!(panel=calloc(1,sizeof(*panel)))) return E_OUTOFMEMORY;
    panel->inner.lpVtbl=&inner_vtbl; panel->panel.lpVtbl=&panel_vtbl; panel->outer=outer;
    panel->weak_adapter.lpVtbl=&adapter_vtbl; panel->exposed_weak_source.lpVtbl=&exposed_source_vtbl;
    if (FAILED(hr=weak_reference_source_init(&panel->weak_source,&panel->weak_adapter))) { free(panel); return hr; }
    owner=outer ? outer : (IInspectable *)&panel->panel;
    xaml_element_init(&panel->element,owner,&ops);
    if (FAILED(hr=xaml_create_framework_base(owner,&panel->element,&panel->framework_inner,&panel->framework,&panel->dependency))) { weak_reference_strong_release(&panel->weak_source); free(panel); return hr; }
    if (FAILED(hr=xaml_element_vector_create(&panel->element,&panel->children))) { IInspectable_Release(panel->framework_inner); weak_reference_strong_release(&panel->weak_source); free(panel); return hr; }
    *inner=&panel->inner; *out=&panel->panel; IPanel_AddRef(*out); return S_OK;
}
static const IPanelFactoryVtbl composable_vtbl={composable_QueryInterface,composable_AddRef,composable_Release,composable_GetIids,composable_GetRuntimeClassName,composable_GetTrustLevel,factory_create};
static struct factory factory={{&activation_vtbl},{&composable_vtbl}};
IActivationFactory *xaml_panel_factory=&factory.activation;
