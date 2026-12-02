/* Static dependency properties of FrameworkElement. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

struct factory { IActivationFactory activation; IFrameworkElementStatics statics; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IFrameworkElementStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.FrameworkElement"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static INIT_ONCE property_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *data_context_property;
static INIT_ONCE height_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *height_property;
static BOOL CALLBACK create_property(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics = NULL; TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    hr = WindowsCreateString(L"DataContext", 11, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Object", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.FrameworkElement", 32, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &data_context_property);
    if (statics) IDependencyPropertyStatics_Release(statics);
    WindowsDeleteString(name); WindowsDeleteString(type.Name); WindowsDeleteString(owner.Name); return SUCCEEDED(hr);
}
HRESULT xaml_data_context_property(IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&property_once, create_property, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)data_context_property; IInspectable_AddRef(*out); return S_OK;
}
static BOOL CALLBACK create_height_property(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics = NULL; TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    hr = WindowsCreateString(L"Height", 6, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.FrameworkElement", 32, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &height_property);
    if (statics) IDependencyPropertyStatics_Release(statics);
    WindowsDeleteString(name); WindowsDeleteString(type.Name); WindowsDeleteString(owner.Name); return SUCCEEDED(hr);
}
HRESULT xaml_height_property(IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&height_once, create_height_property, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)height_property; IInspectable_AddRef(*out); return S_OK;
}
DEFINE_IINSPECTABLE_(statics, IFrameworkElementStatics, struct factory, from_statics, statics, &impl->activation)
#define PROPERTY_STUB(name) static HRESULT WINAPI statics_##name(IFrameworkElementStatics *iface, IInspectable **out) { TRACE("%s not implemented\n", #name); if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
PROPERTY_STUB(tag) PROPERTY_STUB(language) PROPERTY_STUB(actual_width) PROPERTY_STUB(actual_height)
PROPERTY_STUB(width) PROPERTY_STUB(min_width) PROPERTY_STUB(max_width)
PROPERTY_STUB(min_height) PROPERTY_STUB(max_height) PROPERTY_STUB(horizontal_alignment) PROPERTY_STUB(vertical_alignment)
PROPERTY_STUB(margin) PROPERTY_STUB(name) PROPERTY_STUB(style) PROPERTY_STUB(flow_direction)
#undef PROPERTY_STUB
static HRESULT WINAPI statics_data(IFrameworkElementStatics *iface, IInspectable **out) { return xaml_data_context_property(out); }
static HRESULT WINAPI statics_height(IFrameworkElementStatics *iface, IInspectable **out) { return xaml_height_property(out); }
static const IFrameworkElementStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_tag, statics_language, statics_actual_width, statics_actual_height, statics_width, statics_height, statics_min_width, statics_max_width, statics_min_height, statics_max_height,
    statics_horizontal_alignment, statics_vertical_alignment, statics_margin, statics_name, statics_data, statics_style, statics_flow_direction};
static struct factory factory = {{&activation_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_framework_statics_factory = &factory.activation;
