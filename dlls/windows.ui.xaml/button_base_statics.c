/* Dependency properties exposed by ButtonBase. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"

struct base_factory { IActivationFactory activation; IButtonBaseStatics statics; };
static struct base_factory factory;
static INIT_ONCE command_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *command_property;
static BOOL CALLBACK create_command_property(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"Command", 7, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Input.ICommand", 30, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.Primitives.ButtonBase", 46, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &command_property); IDependencyPropertyStatics_Release(statics); }
    WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
HRESULT xaml_button_command_property(IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; if (!InitOnceExecuteOnce(&command_once, create_command_property, NULL, NULL)) return E_FAIL; *out = (IInspectable *)command_property; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IButtonBaseStatics)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Primitives.ButtonBase"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IButtonBaseStatics, struct base_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI property_stub(IButtonBaseStatics *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_command(IButtonBaseStatics *iface, IInspectable **out) { return xaml_button_command_property(out); }
static const IButtonBaseStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    property_stub, property_stub, property_stub, get_command, property_stub};
static struct base_factory factory = {{&activation_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_button_base_factory = &factory.activation;
