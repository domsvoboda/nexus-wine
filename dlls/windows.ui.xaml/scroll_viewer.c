/* ScrollViewer content hosting and scrolling. */
#include "private.h"
#include "weakref.h"
#include <math.h>
#include <stdlib.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct scroll_event { struct scroll_event *next; IUnknown *handler; INT64 token; };
struct scroll_viewer { IScrollViewer iface; IScrollViewer2 iface2; IContentControl content_iface; struct weak_reference_source weak; struct xaml_element element; IInspectable *inner, *framework, *dependency, *content, *child; struct scroll_event *events; INT64 next_event; DOUBLE horizontal, vertical, extent_height; FLOAT min_zoom, max_zoom; INT32 scalars[19]; boolean deferred, bring; };
static struct scroll_viewer *from_scroll(IScrollViewer *iface) { return CONTAINING_RECORD(iface, struct scroll_viewer, iface); }
static HRESULT WINAPI query(IScrollViewer *iface, REFIID iid, void **out)
{
    struct scroll_viewer *s = from_scroll(iface); TRACE("scroll viewer %p iid %s\n", s, debugstr_guid(iid)); if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IScrollViewer)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IScrollViewer2)) *out = &s->iface2;
    else if (IsEqualGUID(iid, &IID_IContentControl)) *out = &s->content_iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &s->weak.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &IID_IControl) || IsEqualGUID(iid, &IID_IControl2) || IsEqualGUID(iid, &IID_IControl3) || IsEqualGUID(iid, &IID_IControl7) || IsEqualGUID(iid, &IID_IControlProtected) || (IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3)) || IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(s->inner, iid, out);
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = s->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = s->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &s->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &s->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &s->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &s->element.ui7;
    else return E_NOINTERFACE;
    IScrollViewer_AddRef(iface); return S_OK;
}
static ULONG WINAPI addref(IScrollViewer *iface) { return weak_reference_strong_add_ref(&from_scroll(iface)->weak); }
static ULONG WINAPI release(IScrollViewer *iface) { struct scroll_viewer *s = from_scroll(iface); ULONG ref = weak_reference_strong_release(&s->weak); if (!ref) { struct scroll_event *event; while ((event=s->events)) { s->events=event->next; IUnknown_Release(event->handler); free(event); } if (s->child) { struct xaml_element *e = xaml_element_from_interface(s->child); if (e && e->parent == &s->element) e->parent = NULL; IInspectable_Release(s->child); } if (s->content) IInspectable_Release(s->content); if (s->inner) IInspectable_Release(s->inner); xaml_element_cleanup(&s->element); free(s); } return ref; }
static HRESULT WINAPI iids(IScrollViewer *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IScrollViewer *iface, HSTRING *out) { static const WCHAR n[] = L"Windows.UI.Xaml.Controls.ScrollViewer"; if (!out) return E_POINTER; return WindowsCreateString(n, ARRAY_SIZE(n)-1, out); }
static HRESULT WINAPI trust(IScrollViewer *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI get_HorizontalScrollBarVisibility(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[0]; return S_OK; }
static HRESULT WINAPI set_HorizontalScrollBarVisibility(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[0] = value; return S_OK; }
static HRESULT WINAPI get_VerticalScrollBarVisibility(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[1]; return S_OK; }
static HRESULT WINAPI set_VerticalScrollBarVisibility(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[1] = value; return S_OK; }
static HRESULT WINAPI get_IsHorizontalRailEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[2]; return S_OK; }
static HRESULT WINAPI set_IsHorizontalRailEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[2] = value; return S_OK; }
static HRESULT WINAPI get_IsVerticalRailEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[3]; return S_OK; }
static HRESULT WINAPI set_IsVerticalRailEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[3] = value; return S_OK; }
static HRESULT WINAPI get_IsHorizontalScrollChainingEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[4]; return S_OK; }
static HRESULT WINAPI set_IsHorizontalScrollChainingEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[4] = value; return S_OK; }
static HRESULT WINAPI get_IsVerticalScrollChainingEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[5]; return S_OK; }
static HRESULT WINAPI set_IsVerticalScrollChainingEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[5] = value; return S_OK; }
static HRESULT WINAPI get_IsZoomChainingEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[6]; return S_OK; }
static HRESULT WINAPI set_IsZoomChainingEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[6] = value; return S_OK; }
static HRESULT WINAPI get_IsScrollInertiaEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[7]; return S_OK; }
static HRESULT WINAPI set_IsScrollInertiaEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[7] = value; return S_OK; }
static HRESULT WINAPI get_IsZoomInertiaEnabled(IScrollViewer *iface, boolean *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[8]; return S_OK; }
static HRESULT WINAPI set_IsZoomInertiaEnabled(IScrollViewer *iface, boolean value) { from_scroll(iface)->scalars[8] = value; return S_OK; }
static HRESULT WINAPI get_HorizontalScrollMode(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[9]; return S_OK; }
static HRESULT WINAPI set_HorizontalScrollMode(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[9] = value; return S_OK; }
static HRESULT WINAPI get_VerticalScrollMode(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[10]; return S_OK; }
static HRESULT WINAPI set_VerticalScrollMode(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[10] = value; return S_OK; }
static HRESULT WINAPI get_ZoomMode(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[11]; return S_OK; }
static HRESULT WINAPI set_ZoomMode(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[11] = value; return S_OK; }
static HRESULT WINAPI get_HorizontalSnapPointsAlignment(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[12]; return S_OK; }
static HRESULT WINAPI set_HorizontalSnapPointsAlignment(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[12] = value; return S_OK; }
static HRESULT WINAPI get_VerticalSnapPointsAlignment(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[13]; return S_OK; }
static HRESULT WINAPI set_VerticalSnapPointsAlignment(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[13] = value; return S_OK; }
static HRESULT WINAPI get_HorizontalSnapPointsType(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[14]; return S_OK; }
static HRESULT WINAPI set_HorizontalSnapPointsType(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[14] = value; return S_OK; }
static HRESULT WINAPI get_VerticalSnapPointsType(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[15]; return S_OK; }
static HRESULT WINAPI set_VerticalSnapPointsType(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[15] = value; return S_OK; }
static HRESULT WINAPI get_ZoomSnapPointsType(IScrollViewer *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_scroll(iface)->scalars[16]; return S_OK; }
static HRESULT WINAPI set_ZoomSnapPointsType(IScrollViewer *iface, INT32 value) { from_scroll(iface)->scalars[16] = value; return S_OK; }
static HRESULT WINAPI get_HorizontalOffset(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=from_scroll(i)->horizontal; return S_OK; }
static HRESULT WINAPI get_VerticalOffset(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=from_scroll(i)->vertical; return S_OK; }
static HRESULT WINAPI get_ViewportWidth(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=from_scroll(i)->element.bounds.right-from_scroll(i)->element.bounds.left; return S_OK; }
static HRESULT WINAPI get_ViewportHeight(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=from_scroll(i)->element.bounds.bottom-from_scroll(i)->element.bounds.top; return S_OK; }
static HRESULT WINAPI get_ExtentWidth(IScrollViewer *i, DOUBLE *o) { return get_ViewportWidth(i,o); }
static HRESULT WINAPI get_ExtentHeight(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=from_scroll(i)->extent_height; return S_OK; }
static HRESULT WINAPI get_ScrollableWidth(IScrollViewer *i, DOUBLE *o) { if (!o) return E_POINTER; *o=0; return S_OK; }
static HRESULT WINAPI get_ScrollableHeight(IScrollViewer *i, DOUBLE *o) { DOUBLE h; if (!o) return E_POINTER; get_ViewportHeight(i,&h); *o=max(0,from_scroll(i)->extent_height-h); return S_OK; }
static HRESULT WINAPI get_ComputedHorizontalScrollBarVisibility(IScrollViewer *i, INT32 *o) { if (!o) return E_POINTER; *o=1; return S_OK; }
static HRESULT WINAPI get_ComputedVerticalScrollBarVisibility(IScrollViewer *i, INT32 *o) { if (!o) return E_POINTER; *o=1; return S_OK; }
static HRESULT WINAPI get_MinZoomFactor(IScrollViewer *i, FLOAT *o) { if (!o) return E_POINTER; *o=from_scroll(i)->min_zoom; return S_OK; }
static HRESULT WINAPI set_MinZoomFactor(IScrollViewer *i, FLOAT v) { if (v<=0) return E_INVALIDARG; from_scroll(i)->min_zoom=v; return S_OK; }
static HRESULT WINAPI get_MaxZoomFactor(IScrollViewer *i, FLOAT *o) { if (!o) return E_POINTER; *o=from_scroll(i)->max_zoom; return S_OK; }
static HRESULT WINAPI set_MaxZoomFactor(IScrollViewer *i, FLOAT v) { if (v<=0) return E_INVALIDARG; from_scroll(i)->max_zoom=v; return S_OK; }
static HRESULT WINAPI get_ZoomFactor(IScrollViewer *i, FLOAT *o) { if (!o) return E_POINTER; *o=1; return S_OK; }
static HRESULT WINAPI get_ZoomSnapPoints(IScrollViewer *i, IInspectable **o) { if (o) *o=NULL; return E_NOTIMPL; }
static HRESULT WINAPI add_ViewChanged(IScrollViewer *i, IUnknown *h, EventRegistrationToken *t) { struct scroll_viewer *s=from_scroll(i); struct scroll_event *e; if (!h || !t) return E_POINTER; if (!(e=calloc(1,sizeof(*e)))) return E_OUTOFMEMORY; e->handler=h; IUnknown_AddRef(h); e->token=++s->next_event; t->value=e->token; e->next=s->events; s->events=e; return S_OK; }
static HRESULT WINAPI remove_ViewChanged(IScrollViewer *i, EventRegistrationToken t) { struct scroll_event **p,*e; for (p=&from_scroll(i)->events;(e=*p);p=&e->next) if(e->token==t.value) { *p=e->next; IUnknown_Release(e->handler); free(e); break; } return S_OK; }
struct scroll_args { IScrollViewerViewChangedArgs iface; LONG ref; };
static HRESULT WINAPI args_query(IScrollViewerViewChangedArgs *i, REFIID id, void **o) { if (!o) return E_POINTER; *o=NULL; if (!IsEqualGUID(id,&IID_IUnknown) && !IsEqualGUID(id,&IID_IInspectable) && !IsEqualGUID(id,&IID_IScrollViewerViewChangedArgs)) return E_NOINTERFACE; *o=i; IScrollViewerViewChangedArgs_AddRef(i); return S_OK; }
static ULONG WINAPI args_addref(IScrollViewerViewChangedArgs *i) { return InterlockedIncrement(&CONTAINING_RECORD(i,struct scroll_args,iface)->ref); }
static ULONG WINAPI args_release(IScrollViewerViewChangedArgs *i) { struct scroll_args *a=CONTAINING_RECORD(i,struct scroll_args,iface); ULONG r=InterlockedDecrement(&a->ref); if (!r) free(a); return r; }
static HRESULT WINAPI args_iids(IScrollViewerViewChangedArgs *i, ULONG *c, IID **o) { if (!c || !o) return E_POINTER; *c=0; *o=NULL; return E_NOTIMPL; }
static HRESULT WINAPI args_name(IScrollViewerViewChangedArgs *i,HSTRING *o) { static const WCHAR n[]=L"Windows.UI.Xaml.Controls.ScrollViewerViewChangedEventArgs"; if (!o) return E_POINTER; return WindowsCreateString(n,ARRAY_SIZE(n)-1,o); }
static HRESULT WINAPI args_trust(IScrollViewerViewChangedArgs *i,TrustLevel *o) { if (!o) return E_POINTER; *o=BaseTrust; return S_OK; }
static HRESULT WINAPI args_intermediate(IScrollViewerViewChangedArgs *i,boolean *o) { if (!o) return E_POINTER; *o=FALSE; return S_OK; }
static const IScrollViewerViewChangedArgsVtbl args_vtbl={args_query,args_addref,args_release,args_iids,args_name,args_trust,args_intermediate};
struct scroll_handler_vtbl { HRESULT (WINAPI *query)(IUnknown *,REFIID,void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *,IInspectable *,IInspectable *); };
static HRESULT notify_view_changed(struct scroll_viewer *s)
{
    struct scroll_event *e; IUnknown **handlers; struct scroll_args *args; UINT32 count=0,i=0; HRESULT hr=S_OK;
    for (e=s->events;e;e=e->next) ++count;
    if (!count) return S_OK;
    if (!(handlers=calloc(count,sizeof(*handlers)))) return E_OUTOFMEMORY;
    if (!(args=calloc(1,sizeof(*args)))) { free(handlers); return E_OUTOFMEMORY; }
    args->iface.lpVtbl=&args_vtbl; args->ref=1;
    for (e=s->events;e;e=e->next) { handlers[i]=e->handler; IUnknown_AddRef(handlers[i]); ++i; }
    for (i=0;i<count;++i) { HRESULT result=((const struct scroll_handler_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i],(IInspectable *)&s->iface,(IInspectable *)&args->iface); if (FAILED(result) && SUCCEEDED(hr)) hr=result; IUnknown_Release(handlers[i]); }
    IScrollViewerViewChangedArgs_Release(&args->iface); free(handlers); return hr;
}
static HRESULT WINAPI ScrollToHorizontalOffset(IScrollViewer *i, DOUBLE v) { if (!isfinite(v) || v<0) return E_INVALIDARG; return v ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI ScrollToVerticalOffset(IScrollViewer *i, DOUBLE v) { struct scroll_viewer *s=from_scroll(i); DOUBLE max_offset, old=s->vertical; if (!isfinite(v) || v<0) return E_INVALIDARG; get_ScrollableHeight(i,&max_offset); s->vertical=min(v,max_offset); xaml_element_invalidate(&s->element); return old!=s->vertical ? notify_view_changed(s) : S_OK; }
static HRESULT WINAPI ZoomToFactor(IScrollViewer *i, FLOAT v) { return v == 1 ? S_OK : E_NOTIMPL; }
static HRESULT WINAPI InvalidateScrollInfo(IScrollViewer *i) { xaml_element_invalidate(&from_scroll(i)->element); return S_OK; }
static HRESULT WINAPI get_IsDeferredScrollingEnabled(IScrollViewer *i, boolean *o) { if (!o) return E_POINTER; *o=from_scroll(i)->deferred; return S_OK; }
static HRESULT WINAPI set_IsDeferredScrollingEnabled(IScrollViewer *i, boolean v) { from_scroll(i)->deferred=!!v; return S_OK; }
static HRESULT WINAPI get_BringIntoViewOnFocusChange(IScrollViewer *i, boolean *o) { if (!o) return E_POINTER; *o=from_scroll(i)->bring; return S_OK; }
static HRESULT WINAPI set_BringIntoViewOnFocusChange(IScrollViewer *i, boolean v) { from_scroll(i)->bring=!!v; return S_OK; }
static const IScrollViewerVtbl scroll_vtbl = {query, addref, release, iids, name, trust, get_HorizontalScrollBarVisibility, set_HorizontalScrollBarVisibility, get_VerticalScrollBarVisibility, set_VerticalScrollBarVisibility, get_IsHorizontalRailEnabled, set_IsHorizontalRailEnabled, get_IsVerticalRailEnabled, set_IsVerticalRailEnabled, get_IsHorizontalScrollChainingEnabled, set_IsHorizontalScrollChainingEnabled, get_IsVerticalScrollChainingEnabled, set_IsVerticalScrollChainingEnabled, get_IsZoomChainingEnabled, set_IsZoomChainingEnabled, get_IsScrollInertiaEnabled, set_IsScrollInertiaEnabled, get_IsZoomInertiaEnabled, set_IsZoomInertiaEnabled, get_HorizontalScrollMode, set_HorizontalScrollMode, get_VerticalScrollMode, set_VerticalScrollMode, get_ZoomMode, set_ZoomMode, get_HorizontalSnapPointsAlignment, set_HorizontalSnapPointsAlignment, get_VerticalSnapPointsAlignment, set_VerticalSnapPointsAlignment, get_HorizontalSnapPointsType, set_HorizontalSnapPointsType, get_VerticalSnapPointsType, set_VerticalSnapPointsType, get_ZoomSnapPointsType, set_ZoomSnapPointsType, get_HorizontalOffset, get_ViewportWidth, get_ScrollableWidth, get_ComputedHorizontalScrollBarVisibility, get_ExtentWidth, get_VerticalOffset, get_ViewportHeight, get_ScrollableHeight, get_ComputedVerticalScrollBarVisibility, get_ExtentHeight, get_MinZoomFactor, set_MinZoomFactor, get_MaxZoomFactor, set_MaxZoomFactor, get_ZoomFactor, get_ZoomSnapPoints, add_ViewChanged, remove_ViewChanged, ScrollToHorizontalOffset, ScrollToVerticalOffset, ZoomToFactor, InvalidateScrollInfo, get_IsDeferredScrollingEnabled, set_IsDeferredScrollingEnabled, get_BringIntoViewOnFocusChange, set_BringIntoViewOnFocusChange};
DEFINE_IINSPECTABLE_(scroll2, IScrollViewer2, struct scroll_viewer, from_scroll2, iface2, &impl->iface)
static HRESULT WINAPI scroll2_get_header(IScrollViewer2 *i,IInspectable **o) { if (!o) return E_POINTER; *o=NULL; return E_NOTIMPL; }
static HRESULT WINAPI scroll2_set_header(IScrollViewer2 *i,IInspectable *v) { return E_NOTIMPL; }
static HRESULT WINAPI scroll2_add_changing(IScrollViewer2 *i,IUnknown *h,EventRegistrationToken *t) { return E_NOTIMPL; }
static HRESULT WINAPI scroll2_remove_changing(IScrollViewer2 *i,EventRegistrationToken t) { return E_NOTIMPL; }
static HRESULT unbox_offset(IInspectable *value,DOUBLE *out) { IPropertyValue *p; HRESULT hr; if (FAILED(hr=IInspectable_QueryInterface(value,&IID_IPropertyValue,(void **)&p))) return hr; hr=IPropertyValue_GetDouble(p,out); IPropertyValue_Release(p); return hr; }
static HRESULT WINAPI scroll2_change(IScrollViewer2 *i,IInspectable *h,IInspectable *v,IInspectable *z,boolean *changed)
{
    struct scroll_viewer *s=from_scroll2(i); DOUBLE horizontal=0,vertical=0; FLOAT zoom; IPropertyValue *p; HRESULT hr=S_OK;
    if (!changed) return E_POINTER; *changed=FALSE;
    if (h && FAILED(hr=unbox_offset(h,&horizontal))) return hr;
    if (v && FAILED(hr=unbox_offset(v,&vertical))) return hr;
    if ((h && (!isfinite(horizontal) || horizontal<0)) || (v && (!isfinite(vertical) || vertical<0))) return E_INVALIDARG;
    if (z) { if (FAILED(hr=IInspectable_QueryInterface(z,&IID_IPropertyValue,(void **)&p))) return hr; hr=IPropertyValue_GetSingle(p,&zoom); IPropertyValue_Release(p); if (FAILED(hr)) return hr; if (zoom!=1) return E_NOTIMPL; }
    if (h && FAILED(hr=ScrollToHorizontalOffset(&s->iface,horizontal))) return hr;
    if (v && FAILED(hr=ScrollToVerticalOffset(&s->iface,vertical))) return hr;
    *changed=TRUE; return S_OK;
}
static HRESULT WINAPI scroll2_change_animation(IScrollViewer2 *i,IInspectable *h,IInspectable *v,IInspectable *z,boolean disable,boolean *changed) { return scroll2_change(i,h,v,z,changed); }
static const IScrollViewer2Vtbl scroll2_vtbl={scroll2_QueryInterface,scroll2_AddRef,scroll2_Release,scroll2_GetIids,scroll2_GetRuntimeClassName,scroll2_GetTrustLevel,scroll2_get_header,scroll2_set_header,scroll2_get_header,scroll2_set_header,scroll2_get_header,scroll2_set_header,scroll2_add_changing,scroll2_remove_changing,scroll2_change,scroll2_change_animation};
DEFINE_IINSPECTABLE_(content, IContentControl, struct scroll_viewer, from_content, content_iface, &impl->iface)
static HRESULT WINAPI content_get(IContentControl *i, IInspectable **o) { if (!o) return E_POINTER; *o=from_content(i)->content; if (*o) IInspectable_AddRef(*o); return S_OK; }
static HRESULT WINAPI content_set(IContentControl *i, IInspectable *v)
{
    struct scroll_viewer *s=from_content(i); IInspectable *ui=NULL; struct xaml_element *child=NULL, *old, *ancestor, *root;
    HRESULT hr; if (s->content==v) return S_OK;
    if (v) { if (FAILED(hr=IInspectable_QueryInterface(v,&xaml_iid_ui_element,(void **)&ui))) return hr; child=xaml_element_from_interface(ui); for (ancestor=&s->element; ancestor && ancestor!=child; ancestor=ancestor->parent) ; if (!child || ancestor || child->parent || child->hwnd) { IInspectable_Release(ui); return E_INVALIDARG; } }
    if (v) IInspectable_AddRef(v);
    if (s->child) { old=xaml_element_from_interface(s->child); if (old && old->parent==&s->element) old->parent=NULL; IInspectable_Release(s->child); }
    if (s->content) IInspectable_Release(s->content); s->content=v; s->child=ui; if (child) child->parent=&s->element;
    for (root=&s->element; root->parent; root=root->parent) ;
    if (child && root->hwnd) xaml_element_loaded(child);
    xaml_element_invalidate(&s->element); return S_OK;
}
static HRESULT WINAPI content_get_stub(IContentControl *i, IInspectable **o) { if (o) *o=NULL; return E_NOTIMPL; }
static HRESULT WINAPI content_set_stub(IContentControl *i, IInspectable *v) { return E_NOTIMPL; }
static const IContentControlVtbl content_vtbl={content_QueryInterface,content_AddRef,content_Release,content_GetIids,content_GetRuntimeClassName,content_GetTrustLevel,content_get,content_set,content_get_stub,content_set_stub,content_get_stub,content_set_stub,content_get_stub,content_set_stub};
static LONG measure(struct xaml_element *e,HDC dc,LONG width) { struct scroll_viewer *s=from_scroll((IScrollViewer *)e->owner); return s->child ? xaml_element_measure(xaml_element_from_interface(s->child),dc,width) : 0; }
static void draw(struct xaml_element *e,HDC dc,const RECT *bounds) { struct scroll_viewer *s=from_scroll((IScrollViewer *)e->owner); RECT child=*bounds; int saved; DOUBLE viewport=max(0,bounds->bottom-bounds->top), old=s->vertical; if (!s->child) { s->extent_height=viewport; s->vertical=0; return; } s->extent_height=max(viewport,xaml_element_measure(xaml_element_from_interface(s->child),dc,bounds->right-bounds->left)); s->vertical=min(s->vertical,s->extent_height-viewport); child.top-=(LONG)s->vertical; child.bottom=child.top+(LONG)s->extent_height; saved=SaveDC(dc); IntersectClipRect(dc,bounds->left,bounds->top,bounds->right,bounds->bottom); xaml_element_draw(xaml_element_from_interface(s->child),dc,&child); if (saved) RestoreDC(dc,saved); if (old!=s->vertical) notify_view_changed(s); }
static struct xaml_element *hit(struct xaml_element *e,POINT p) { struct scroll_viewer *s=from_scroll((IScrollViewer *)e->owner); return s->child ? xaml_element_hit_test(xaml_element_from_interface(s->child),p) : NULL; }
static void loaded(struct xaml_element *e) { struct scroll_viewer *s=from_scroll((IScrollViewer *)e->owner); xaml_framework_loaded(s->inner); if (s->child) xaml_element_loaded(xaml_element_from_interface(s->child)); }
static const struct xaml_element_ops ops={measure,draw,hit,loaded};
static HRESULT WINAPI factory_query(IActivationFactory *i,REFIID id,void **o) { if (!o) return E_POINTER; *o=NULL; if (!IsEqualGUID(id,&IID_IUnknown) && !IsEqualGUID(id,&IID_IInspectable) && !IsEqualGUID(id,&IID_IActivationFactory) && !IsEqualGUID(id,&IID_IAgileObject)) return E_NOINTERFACE; *o=i; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *i) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *i,ULONG *c,IID **o) { return iids(NULL,c,o); }
static HRESULT WINAPI factory_name(IActivationFactory *i,HSTRING *o) { return name(NULL,o); }
static HRESULT WINAPI factory_trust(IActivationFactory *i,TrustLevel *o) { return trust(NULL,o); }
static HRESULT WINAPI factory_activate(IActivationFactory *i,IInspectable **out) { struct scroll_viewer *s; HRESULT hr; if (!out) return E_POINTER; *out=NULL; if (!(s=calloc(1,sizeof(*s)))) return E_OUTOFMEMORY; s->iface.lpVtbl=&scroll_vtbl; s->iface2.lpVtbl=&scroll2_vtbl; s->content_iface.lpVtbl=&content_vtbl; s->min_zoom=0.1f; s->max_zoom=10.0f; if (FAILED(hr=weak_reference_source_init(&s->weak,(IUnknown *)&s->iface))) { free(s); return hr; } xaml_element_init(&s->element,(IInspectable *)&s->iface,&ops); if (FAILED(hr=xaml_create_framework_base((IInspectable *)&s->iface,&s->element,&s->inner,&s->framework,&s->dependency))) { weak_reference_strong_release(&s->weak); free(s); return hr; } *out=(IInspectable *)&s->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_ref,factory_ref,factory_iids,factory_name,factory_trust,factory_activate};
static IActivationFactory factory={&factory_vtbl};
IActivationFactory *xaml_scroll_viewer_factory=&factory;
