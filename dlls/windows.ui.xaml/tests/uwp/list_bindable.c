/* ListView realizes a row from an IBindableVector that is not IVector<Object>. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"

static unsigned int size_calls, get_calls, load_calls, process_calls, reset_calls, component_calls, recycle_calls;
static IBindableVector vector;
static IDataTemplate template;
static IDataTemplateExtension extension;
static IDataTemplateComponent component;
static const GUID helper_statics_iid={0xf65cfb71,0xc80c,0x4ffa,{0x86,0xee,0x55,0x87,0x54,0xee,0x33,0x6d}};
struct helper_vtbl { IInspectableVtbl base; void *property; HRESULT (WINAPI *get)(IInspectable *,IInspectable *,IInspectable **); HRESULT (WINAPI *set)(IInspectable *,IInspectable *,IInspectable *); };
static HRESULT activate(const WCHAR *name,IInspectable **out)
{ HSTRING text; HRESULT hr=WindowsCreateString(name,lstrlenW(name),&text); if (SUCCEEDED(hr)) hr=RoActivateInstance(text,out); WindowsDeleteString(text); return hr; }
static HRESULT WINAPI vector_query(IBindableVector *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out=NULL; if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IBindableVector)) return E_NOINTERFACE; *out=iface; return S_OK; }
static ULONG WINAPI vector_ref(IBindableVector *iface) { return 2; }
static HRESULT WINAPI vector_iids(IBindableVector *iface,ULONG *count,IID **ids) { return E_NOTIMPL; }
static HRESULT WINAPI vector_name(IBindableVector *iface,HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI vector_trust(IBindableVector *iface,TrustLevel *value) { return E_NOTIMPL; }
static HRESULT WINAPI vector_get(IBindableVector *iface,UINT32 index,IInspectable **out)
{ ++get_calls; if (!out) return E_POINTER; *out=NULL; if (index) return E_BOUNDS; *out=(IInspectable *)iface; return S_OK; }
static HRESULT WINAPI vector_size(IBindableVector *iface,UINT32 *out) { ++size_calls; if (!out) return E_POINTER; *out=1; return S_OK; }
static IBindableVectorVtbl vector_vtbl={vector_query,vector_ref,vector_ref,vector_iids,vector_name,vector_trust,vector_get,vector_size};
static HRESULT WINAPI template_query(IDataTemplate *iface,REFIID iid,void **out)
{ if (!out) return E_POINTER; *out=NULL; if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IDataTemplate)) return E_NOINTERFACE; *out=iface; return S_OK; }
static ULONG WINAPI template_ref(IDataTemplate *iface) { return 2; }
static HRESULT WINAPI template_iids(IDataTemplate *iface,ULONG *count,IID **ids) { return E_NOTIMPL; }
static HRESULT WINAPI template_name(IDataTemplate *iface,HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI template_trust(IDataTemplate *iface,TrustLevel *value) { return E_NOTIMPL; }
static HRESULT WINAPI extension_query(IDataTemplateExtension *iface,REFIID iid,void **out)
{ if (!out) return E_POINTER; *out=NULL; if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IDataTemplateExtension)) return E_NOINTERFACE; *out=iface; return S_OK; }
static ULONG WINAPI extension_ref(IDataTemplateExtension *iface) { return 2; }
static HRESULT WINAPI extension_iids(IDataTemplateExtension *iface,ULONG *count,IID **ids) { return E_NOTIMPL; }
static HRESULT WINAPI extension_name(IDataTemplateExtension *iface,HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI extension_trust(IDataTemplateExtension *iface,TrustLevel *value) { return E_NOTIMPL; }
static HRESULT WINAPI extension_reset(IDataTemplateExtension *iface) { ++reset_calls; return S_OK; }
static HRESULT WINAPI extension_process(IDataTemplateExtension *iface,UINT32 phase,boolean *more)
{ if (!more) return E_POINTER; if (phase) return E_INVALIDARG; ++process_calls; *more=FALSE; return S_OK; }
static IDataTemplateExtensionVtbl extension_vtbl={extension_query,extension_ref,extension_ref,extension_iids,extension_name,extension_trust,extension_reset,extension_process};
static HRESULT WINAPI component_query(IDataTemplateComponent *iface,REFIID iid,void **out)
{ if (!out) return E_POINTER; *out=NULL; if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IDataTemplateComponent)) return E_NOINTERFACE; *out=iface; return S_OK; }
static ULONG WINAPI component_ref(IDataTemplateComponent *iface) { return 2; }
static HRESULT WINAPI component_iids(IDataTemplateComponent *iface,ULONG *count,IID **ids) { return E_NOTIMPL; }
static HRESULT WINAPI component_name(IDataTemplateComponent *iface,HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI component_trust(IDataTemplateComponent *iface,TrustLevel *value) { return E_NOTIMPL; }
static HRESULT WINAPI component_recycle(IDataTemplateComponent *iface) { ++recycle_calls; return S_OK; }
static HRESULT WINAPI component_process(IDataTemplateComponent *iface,IInspectable *item,INT32 index,INT32 phase,INT32 *next)
{ if (!next) return E_POINTER; if (item!=(IInspectable *)&vector || index || phase) return E_INVALIDARG; ++component_calls; *next=-1; return S_OK; }
static IDataTemplateComponentVtbl component_vtbl={component_query,component_ref,component_ref,component_iids,component_name,component_trust,component_recycle,component_process};
static HRESULT WINAPI template_load(IDataTemplate *iface,IInspectable **out)
{
    IDataTemplateStatics2 *statics=NULL; IInspectable *helper=NULL,*retrieved=NULL; HSTRING name=NULL; HRESULT hr;
    ++load_calls; hr=activate(L"Windows.UI.Xaml.Controls.TextBlock",out);
    if (SUCCEEDED(hr)) hr=WindowsCreateString(L"Windows.UI.Xaml.DataTemplate",28,&name);
    if (SUCCEEDED(hr)) hr=RoGetActivationFactory(name,&IID_IDataTemplateStatics2,(void **)&statics);
    if (SUCCEEDED(hr)) hr=IDataTemplateStatics2_SetExtensionInstance(statics,*out,&extension);
    if (statics) IDataTemplateStatics2_Release(statics); WindowsDeleteString(name);
    name=NULL;
    if (SUCCEEDED(hr)) hr=WindowsCreateString(L"Windows.UI.Xaml.Markup.XamlBindingHelper",40,&name);
    if (SUCCEEDED(hr)) hr=RoGetActivationFactory(name,&helper_statics_iid,(void **)&helper);
    if (SUCCEEDED(hr)) hr=((const struct helper_vtbl *)helper->lpVtbl)->set(helper,*out,(IInspectable *)&component);
    if (SUCCEEDED(hr)) hr=((const struct helper_vtbl *)helper->lpVtbl)->get(helper,*out,&retrieved);
    if (SUCCEEDED(hr) && retrieved!=(IInspectable *)&component) hr=E_FAIL;
    if (retrieved) IInspectable_Release(retrieved); if (helper) IInspectable_Release(helper); WindowsDeleteString(name);
    return hr;
}
static IDataTemplateVtbl template_vtbl={template_query,template_ref,template_ref,template_iids,template_name,template_trust,template_load};
int main(void)
{
    IInspectable *object; IItemsControl *items; HDC dc; HBITMAP bitmap,old; RECT bounds={0,0,100,100};
    HRESULT (__cdecl *draw)(IInspectable *,HDC,const RECT *);
    vector.lpVtbl=&vector_vtbl; template.lpVtbl=&template_vtbl; extension.lpVtbl=&extension_vtbl; component.lpVtbl=&component_vtbl;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.ListView",&object)) || FAILED(IInspectable_QueryInterface(object,&IID_IItemsControl,(void **)&items))) return 2;
    if (FAILED(IItemsControl_put_ItemsSource(items,(IInspectable *)&vector)) || FAILED(IItemsControl_put_ItemTemplate(items,(IInspectable *)&template))) return 3;
    draw=(void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"),"__wine_xaml_draw_element");
    dc=CreateCompatibleDC(NULL); bitmap=CreateBitmap(100,100,1,32,NULL); if (!draw || !dc || !bitmap) return 4;
    old=SelectObject(dc,bitmap);
    if (FAILED(draw(object,dc,&bounds)) || !size_calls || !get_calls || load_calls!=1 || component_calls!=1 || process_calls) return 5;
    if (FAILED(IItemsControl_put_ItemTemplate(items,NULL)) || recycle_calls!=1 || reset_calls!=1) return 6;
    SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc); IItemsControl_Release(items); IInspectable_Release(object); RoUninitialize(); return 0;
}
