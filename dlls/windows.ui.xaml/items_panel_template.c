/* Deferred ItemsPanelTemplate used by ItemsControl. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
struct panel_template { IItemsPanelTemplate iface; IFrameworkTemplate framework; LONG ref; BYTE *xbf; UINT32 size, section; BOOL needs_resources; IWeakReference *component; };
static struct panel_template *from_template(IItemsPanelTemplate *iface) { return CONTAINING_RECORD(iface, struct panel_template, iface); }
static HRESULT WINAPI query(IItemsPanelTemplate *iface, REFIID iid, void **out)
{ struct panel_template *t=from_template(iface); if (!out) return E_POINTER; *out=NULL; if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IItemsPanelTemplate)) *out=iface; else if (IsEqualGUID(iid,&IID_IFrameworkTemplate)) *out=&t->framework; else return E_NOINTERFACE; IItemsPanelTemplate_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IItemsPanelTemplate *iface) { return InterlockedIncrement(&from_template(iface)->ref); }
static ULONG WINAPI release(IItemsPanelTemplate *iface) { struct panel_template *t=from_template(iface); ULONG ref=InterlockedDecrement(&t->ref); if (!ref) { if (t->component) IWeakReference_Release(t->component); free(t->xbf); free(t); } return ref; }
static HRESULT WINAPI iids(IItemsPanelTemplate *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count=0; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IItemsPanelTemplate *iface, HSTRING *out) { static const WCHAR n[]=L"Windows.UI.Xaml.Controls.ItemsPanelTemplate"; if (!out) return E_POINTER; return WindowsCreateString(n,ARRAY_SIZE(n)-1,out); }
static HRESULT WINAPI trust(IItemsPanelTemplate *iface, TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static const IItemsPanelTemplateVtbl vtbl={query,addref,release,iids,name,trust};
DEFINE_IINSPECTABLE_(framework, IFrameworkTemplate, struct panel_template, from_framework, framework, &impl->iface)
static const IFrameworkTemplateVtbl framework_vtbl={framework_QueryInterface,framework_AddRef,framework_Release,framework_GetIids,framework_GetRuntimeClassName,framework_GetTrustLevel};
HRESULT xaml_items_panel_template_set_xbf(IItemsPanelTemplate *iface,IInspectable *component,const BYTE *data,UINT32 size,UINT32 section,BOOL needs_resources)
{
    struct panel_template *t=from_template(iface); IWeakReferenceSource *source=NULL; IWeakReference *weak=NULL; BYTE *copy; HRESULT hr;
    if (iface->lpVtbl != &vtbl || !data || !size) return E_INVALIDARG;
    if (component && SUCCEEDED(IInspectable_QueryInterface(component,&IID_IWeakReferenceSource,(void **)&source)))
    { hr=IWeakReferenceSource_GetWeakReference(source,&weak); IWeakReferenceSource_Release(source); if (FAILED(hr)) return hr; }
    if (!(copy=malloc(size))) { if (weak) IWeakReference_Release(weak); return E_OUTOFMEMORY; }
    memcpy(copy,data,size); if (t->component) IWeakReference_Release(t->component); free(t->xbf);
    t->component=weak; t->xbf=copy; t->size=size; t->section=section; t->needs_resources=needs_resources; return S_OK;
}
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out) { if (!out) return E_POINTER; *out=NULL; if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IActivationFactory) && !IsEqualGUID(iid,&IID_IAgileObject)) return E_NOINTERFACE; *out=iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out) { return iids(NULL,count,out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out) { return name(NULL,out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out) { return trust(NULL,out); }
static HRESULT WINAPI activate(IActivationFactory *iface,IInspectable **out) { struct panel_template *t; if (!out) return E_POINTER; *out=NULL; if (!(t=calloc(1,sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl=&vtbl; t->framework.lpVtbl=&framework_vtbl; t->ref=1; *out=(IInspectable *)&t->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_ref,factory_ref,factory_iids,factory_name,factory_trust,activate};
static IActivationFactory factory={&factory_vtbl};
IActivationFactory *xaml_items_panel_template_factory=&factory;
