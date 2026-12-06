/* XAML binding-helper attached component support. */
#include "private.h"

static const GUID binding_helper_statics_iid = {0xf65cfb71,0xc80c,0x4ffa,{0x86,0xee,0x55,0x87,0x54,0xee,0x33,0x6d}};
struct binding_helper_factory { IActivationFactory activation; IInspectable statics; };
static struct binding_helper_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &binding_helper_statics_iid)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Markup.XamlBindingHelper"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IInspectable, struct binding_helper_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI unsupported(IInspectable *iface) { return E_NOTIMPL; }
static HRESULT WINAPI get_component(IInspectable *iface, IInspectable *object, IInspectable **out)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!object || !out) return E_POINTER; *out = NULL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else { *out = element->template_component; if (*out) IInspectable_AddRef(*out); }
    IInspectable_Release(ui); return hr;
}
static HRESULT WINAPI set_component(IInspectable *iface, IInspectable *object, IInspectable *value)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!object) return E_POINTER;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else { if (value) IInspectable_AddRef(value); if (element->template_component) IInspectable_Release(element->template_component); element->template_component = value; }
    IInspectable_Release(ui); return hr;
}
static const struct { IInspectableVtbl base; void *methods[23]; } statics_vtbl = {
    {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel},
    {[0] = (void *)unsupported, [1] = (void *)get_component, [2] = (void *)set_component, [3 ... 22] = (void *)unsupported}
};
static struct binding_helper_factory factory = {{&activation_vtbl}, {&statics_vtbl.base}};
IActivationFactory *xaml_binding_helper_factory = &factory.activation;
