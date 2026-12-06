/* Deferred XAML data template. */
#include "private.h"
#include "weakreference.h"
#include <stdlib.h>
static const GUID weak_reference_source_iid = {0x00000038,0x0000,0x0000,{0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
struct template { IDataTemplate iface; LONG ref; BYTE *xbf; UINT32 size, section; BOOL needs_resources; IWeakReference *component; };
static struct template *from_template(IDataTemplate *iface) { return CONTAINING_RECORD(iface, struct template, iface); }
static HRESULT WINAPI template_query(IDataTemplate *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IDataTemplate) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; IDataTemplate_AddRef(iface); return S_OK; }
static ULONG WINAPI template_addref(IDataTemplate *iface) { return InterlockedIncrement(&from_template(iface)->ref); }
static ULONG WINAPI template_release(IDataTemplate *iface) { struct template *t = from_template(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) { if (t->component) IWeakReference_Release(t->component); free(t->xbf); free(t); } return ref; }
static HRESULT WINAPI template_iids(IDataTemplate *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI template_name(IDataTemplate *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.DataTemplate"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI template_trust(IDataTemplate *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI template_load(IDataTemplate *iface, IInspectable **out)
{
    struct template *t = from_template(iface);
    IInspectable *component = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!t->xbf) return E_NOTIMPL;
    if (t->component && FAILED(hr = IWeakReference_Resolve(t->component, &IID_IInspectable, &component))) return hr;
    hr = xaml_load_xbf_section(component, t->xbf, t->size, t->section, out);
    if (component) IInspectable_Release(component);
    return hr;
}
static const IDataTemplateVtbl template_vtbl = {template_query, template_addref, template_release, template_iids, template_name, template_trust, template_load};
HRESULT xaml_data_template_set_xbf(IDataTemplate *iface, IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, BOOL needs_resources)
{
    struct template *t = from_template(iface);
    IWeakReferenceSource *source;
    IWeakReference *weak = NULL;
    BYTE *copy;
    HRESULT hr;
    if (!data || !size) return E_INVALIDARG;
    if (component && SUCCEEDED(IInspectable_QueryInterface(component, &weak_reference_source_iid, (void **)&source)))
    {
        hr = IWeakReferenceSource_GetWeakReference(source, &weak);
        IWeakReferenceSource_Release(source);
        if (FAILED(hr)) return hr;
    }
    if (!(copy = malloc(size))) { if (weak) IWeakReference_Release(weak); return E_OUTOFMEMORY; }
    memcpy(copy, data, size);
    if (t->component) IWeakReference_Release(t->component);
    free(t->xbf); t->xbf = copy; t->size = size; t->section = section; t->needs_resources = needs_resources; t->component = weak;
    return S_OK;
}
struct template_factory { IActivationFactory activation; IDataTemplateStatics2 statics; };
static struct template_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IDataTemplateStatics2)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return template_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return template_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return template_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct template *t; if (!out) return E_POINTER; *out = NULL; if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl = &template_vtbl; t->ref = 1; *out = (IInspectable *)&t->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IDataTemplateStatics2, struct template_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI statics_property(IDataTemplateStatics2 *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_get(IDataTemplateStatics2 *iface, IInspectable *object, IDataTemplateExtension **out)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!object || !out) return E_POINTER; *out = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else { *out = element->template_extension; if (*out) IDataTemplateExtension_AddRef(*out); }
    IInspectable_Release(ui); return hr;
}
static HRESULT WINAPI statics_set(IDataTemplateStatics2 *iface, IInspectable *object, IDataTemplateExtension *value)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!object) return E_POINTER;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else { if (value) IDataTemplateExtension_AddRef(value); if (element->template_extension) IDataTemplateExtension_Release(element->template_extension); element->template_extension = value; }
    IInspectable_Release(ui); return hr;
}
static const IDataTemplateStatics2Vtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_property, statics_get, statics_set};
static struct template_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_data_template_factory = &factory.activation;
