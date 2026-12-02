/* Attached automation properties retained on XAML elements. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
static const GUID statics2_iid = {0x3976547f,0x7089,0x4801,{0x8f,0x1d,0xaa,0xb7,0x80,0x90,0xd1,0xa0}};
static const GUID statics_iid = {0xb618fd7b,0x32d0,0x4970,{0x9c,0x42,0x7c,0x03,0x9a,0xc7,0xbe,0x78}};
struct factory { IActivationFactory activation; IInspectable statics, statics2; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &statics_iid)) *out = &factory.statics; else if (IsEqualGUID(iid, &statics2_iid)) *out = &factory.statics2; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR value[] = L"Windows.UI.Xaml.Automation.AutomationProperties"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IInspectable *iface, REFIID iid, void **out) { return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI statics_iids(IInspectable *iface, ULONG *count, IID **iids) { return factory_iids(NULL, count, iids); }
static HRESULT WINAPI statics_name(IInspectable *iface, HSTRING *out) { return factory_name(NULL, out); }
static HRESULT WINAPI statics_trust(IInspectable *iface, TrustLevel *out) { return factory_trust(NULL, out); }
static HRESULT WINAPI unimplemented(IInspectable *iface) { return E_NOTIMPL; }
static HRESULT get_string(IInspectable *object, HSTRING *out, BOOL id)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL; if (!object) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui); hr = element ? WindowsDuplicateString(id ? element->automation_id : element->automation_name, out) : E_NOINTERFACE;
    IInspectable_Release(ui); return hr;
}
static HRESULT set_string(IInspectable *object, HSTRING value, BOOL id)
{
    IInspectable *ui = NULL; struct xaml_element *element; HSTRING copy = NULL, *slot; HRESULT hr;
    if (!object) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else if (SUCCEEDED(hr = WindowsDuplicateString(value, &copy))) { slot = id ? &element->automation_id : &element->automation_name; WindowsDeleteString(*slot); *slot = copy; }
    IInspectable_Release(ui); return hr;
}
static HRESULT WINAPI get_id(IInspectable *iface, IInspectable *object, HSTRING *out) { return get_string(object, out, TRUE); }
static HRESULT WINAPI set_id(IInspectable *iface, IInspectable *object, HSTRING value) { return set_string(object, value, TRUE); }
static HRESULT WINAPI get_name(IInspectable *iface, IInspectable *object, HSTRING *out) { return get_string(object, out, FALSE); }
static HRESULT WINAPI set_name(IInspectable *iface, IInspectable *object, HSTRING value) { return set_string(object, value, FALSE); }
static INIT_ONCE name_property_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *name_property;
static BOOL CALLBACK create_name_property(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics = NULL;
    TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    hr = WindowsCreateString(L"Name", 4, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"String", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Automation.AutomationProperties", 47, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = IDependencyPropertyStatics_RegisterAttached(statics, name, type, owner, NULL, &name_property);
    if (statics) IDependencyPropertyStatics_Release(statics);
    WindowsDeleteString(name); WindowsDeleteString(type.Name); WindowsDeleteString(owner.Name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_name_property(IInspectable *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; if (!InitOnceExecuteOnce(&name_property_once, create_name_property, NULL, NULL)) return E_FAIL; *out = (IInspectable *)name_property; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI get_view(IInspectable *iface, IInspectable *object, INT32 *out)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!out) return E_POINTER;
    if (!object) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (element) *out = element->automation_view; else hr = E_NOINTERFACE;
    IInspectable_Release(ui); return hr;
}
static HRESULT WINAPI set_view(IInspectable *iface, IInspectable *object, INT32 value)
{
    IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr;
    if (!object || value < 0 || value > 2) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (element) element->automation_view = value; else hr = E_NOINTERFACE;
    IInspectable_Release(ui); return hr;
}
static const struct { IInspectableVtbl inspectable; void *methods[5]; } statics2_vtbl =
{ {statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust},
  {(void *)unimplemented, (void *)get_view, (void *)set_view, (void *)unimplemented, (void *)unimplemented} };
static const struct { IInspectableVtbl inspectable; void *methods[30]; } statics_vtbl =
{ {statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust},
  { [0 ... 6] = (void *)unimplemented, [7] = (void *)get_id, [8] = (void *)set_id,
    [9 ... 23] = (void *)unimplemented, [24] = (void *)get_name_property, [25] = (void *)get_name, [26] = (void *)set_name, [27 ... 29] = (void *)unimplemented } };
static struct factory factory = {{&factory_vtbl}, {&statics_vtbl.inspectable}, {&statics2_vtbl.inspectable}};
IActivationFactory *xaml_automation_properties_factory = &factory.activation;
