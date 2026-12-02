#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include <stdio.h>

static IXamlCommand command;
static ICustomProperty property;
static ICustomPropertyProvider provider;
static HRESULT WINAPI command_query(IXamlCommand *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IXamlCommand)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI command_ref(IXamlCommand *iface) { return 2; }
static HRESULT WINAPI command_iids(IXamlCommand *iface, ULONG *count, IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI command_name(IXamlCommand *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI command_trust(IXamlCommand *iface, TrustLevel *out) { return E_NOTIMPL; }
static HRESULT WINAPI command_add(IXamlCommand *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI command_remove(IXamlCommand *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static HRESULT WINAPI command_can(IXamlCommand *iface, IInspectable *parameter, boolean *out) { *out = TRUE; return S_OK; }
static HRESULT WINAPI command_execute(IXamlCommand *iface, IInspectable *parameter) { return S_OK; }
static const IXamlCommandVtbl command_vtbl = {command_query, command_ref, command_ref, command_iids, command_name, command_trust, command_add, command_remove, command_can, command_execute};
static IXamlCommand command = {&command_vtbl};
static HRESULT WINAPI property_query(ICustomProperty *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_ICustomProperty)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI property_ref(ICustomProperty *iface) { return 2; }
static HRESULT WINAPI property_iids(ICustomProperty *iface, ULONG *count, IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI property_name(ICustomProperty *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI property_trust(ICustomProperty *iface, TrustLevel *out) { return E_NOTIMPL; }
static HRESULT WINAPI property_type(ICustomProperty *iface, TypeName *out) { return E_NOTIMPL; }
static HRESULT WINAPI property_get_name(ICustomProperty *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI property_get(ICustomProperty *iface, IInspectable *target, IInspectable **out) { if (!out) return E_POINTER; *out = (IInspectable *)&command; return S_OK; }
static HRESULT WINAPI property_set(ICustomProperty *iface, IInspectable *target, IInspectable *value) { return E_NOTIMPL; }
static HRESULT WINAPI property_get_indexed(ICustomProperty *iface, IInspectable *target, IInspectable *index, IInspectable **out) { return E_NOTIMPL; }
static HRESULT WINAPI property_set_indexed(ICustomProperty *iface, IInspectable *target, IInspectable *value, IInspectable *index) { return E_NOTIMPL; }
static HRESULT WINAPI property_can(ICustomProperty *iface, boolean *out) { return E_NOTIMPL; }
static const ICustomPropertyVtbl property_vtbl = {property_query, property_ref, property_ref, property_iids, property_name, property_trust, property_type, property_get_name, property_get, property_set, property_get_indexed, property_set_indexed, property_can, property_can};
static ICustomProperty property = {&property_vtbl};
static HRESULT WINAPI nested_get(ICustomProperty *iface, IInspectable *target, IInspectable **out) { if (!out) return E_POINTER; *out = (IInspectable *)&provider; IInspectable_AddRef(*out); return S_OK; }
static const ICustomPropertyVtbl nested_vtbl = {property_query, property_ref, property_ref, property_iids, property_name, property_trust, property_type, property_get_name, nested_get, property_set, property_get_indexed, property_set_indexed, property_can, property_can};
static ICustomProperty nested = {&nested_vtbl};
static HRESULT WINAPI provider_query(ICustomPropertyProvider *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_ICustomPropertyProvider)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI provider_ref(ICustomPropertyProvider *iface) { return 2; }
static HRESULT WINAPI provider_iids(ICustomPropertyProvider *iface, ULONG *count, IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_name(ICustomPropertyProvider *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_trust(ICustomPropertyProvider *iface, TrustLevel *out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_get(ICustomPropertyProvider *iface, HSTRING name, ICustomProperty **out)
{ if (!out) return E_POINTER; *out = NULL; if (!lstrcmpW(WindowsGetStringRawBuffer(name, NULL), L"ButtonPressed")) *out = &property; else if (!lstrcmpW(WindowsGetStringRawBuffer(name, NULL), L"Nested")) *out = &nested; else return E_BOUNDS; return S_OK; }
static HRESULT WINAPI provider_index(ICustomPropertyProvider *iface, HSTRING name, TypeName type, ICustomProperty **out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_string(ICustomPropertyProvider *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_type(ICustomPropertyProvider *iface, TypeName *out) { return E_NOTIMPL; }
static const ICustomPropertyProviderVtbl provider_vtbl = {provider_query, provider_ref, provider_ref, provider_iids, provider_name, provider_trust, provider_get, provider_index, provider_string, provider_type};
static ICustomPropertyProvider provider = {&provider_vtbl};
static HRESULT factory(const WCHAR *class_name, REFIID iid, void **out)
{ HSTRING name; HRESULT hr = WindowsCreateString(class_name, lstrlenW(class_name), &name); if (SUCCEEDED(hr)) { hr = RoGetActivationFactory(name, iid, out); WindowsDeleteString(name); } return hr; }
static HRESULT activate(const WCHAR *class_name, IInspectable **out)
{ HSTRING name; HRESULT hr = WindowsCreateString(class_name, lstrlenW(class_name), &name); if (SUCCEEDED(hr)) { hr = RoActivateInstance(name, out); WindowsDeleteString(name); } return hr; }
int main(void)
{
    IInspectable *button = NULL, *grid = NULL, *ui = NULL, *children = NULL, *binding_object = NULL, *path = NULL, *dp = NULL, *actual = NULL;
    IFrameworkElement *grid_framework = NULL; IPanel *panel = NULL; IElementVector *elements = NULL;
    static const IID ui_iid = {0x676d0be9,0xb65c,0x41c6,{0xba,0x40,0x58,0xcf,0x87,0xf2,0x01,0xc1}};
    IFrameworkElement *framework = NULL; IButtonBase *button_base = NULL;
    IXamlBinding *binding = NULL; IPropertyPathFactory *path_factory = NULL; IButtonBaseStatics *statics = NULL;
    HSTRING path_name; HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Button", &button)) || FAILED(activate(L"Windows.UI.Xaml.Data.Binding", &binding_object))) return 2;
    if (FAILED(IInspectable_QueryInterface(button, &IID_IFrameworkElement, (void **)&framework)) || FAILED(IInspectable_QueryInterface(button, &IID_IButtonBase, (void **)&button_base)) || FAILED(IInspectable_QueryInterface(binding_object, &IID_IXamlBinding, (void **)&binding))) return 3;
    if (FAILED(factory(L"Windows.UI.Xaml.PropertyPath", &IID_IPropertyPathFactory, (void **)&path_factory)) || FAILED(factory(L"Windows.UI.Xaml.Controls.Primitives.ButtonBase", &IID_IButtonBaseStatics, (void **)&statics))) return 4;
    WindowsCreateString(L"ButtonPressed", 13, &path_name);
    hr = IPropertyPathFactory_CreateInstance(path_factory, path_name, &path); WindowsDeleteString(path_name);
    if (FAILED(hr) || FAILED(IXamlBinding_put_Path(binding, path)) || FAILED(IButtonBaseStatics_get_CommandProperty(statics, &dp))) return 5;
    if (FAILED(IFrameworkElement_SetBinding(framework, dp, binding_object))) return 6;
    if (FAILED(IButtonBase_get_Command(button_base, &actual)) || actual) return 7;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Grid", &grid)) ||
        FAILED(IInspectable_QueryInterface(grid, &IID_IFrameworkElement, (void **)&grid_framework)) ||
        FAILED(IInspectable_QueryInterface(grid, &IID_IPanel, (void **)&panel)) ||
        FAILED(IPanel_get_Children(panel, &children)) ||
        FAILED(IInspectable_QueryInterface(children, &IID_IElementVector, (void **)&elements)) ||
        FAILED(IInspectable_QueryInterface(button, &ui_iid, (void **)&ui)) ||
        FAILED(IElementVector_Append(elements, ui)) ||
        FAILED(IFrameworkElement_put_DataContext(grid_framework, (IInspectable *)&provider))) return 8;
    if (FAILED(IButtonBase_get_Command(button_base, &actual)) || actual != (IInspectable *)&command) return 9;
    IInspectable_Release(actual); actual = NULL;
    IInspectable_Release(path); path = NULL;
    WindowsCreateString(L"Nested.ButtonPressed", 20, &path_name);
    hr = IPropertyPathFactory_CreateInstance(path_factory, path_name, &path); WindowsDeleteString(path_name);
    if (FAILED(hr) || FAILED(IXamlBinding_put_Path(binding, path)) ||
        FAILED(IButtonBase_get_Command(button_base, &actual)) || actual != (IInspectable *)&command) return 10;
    IInspectable_Release(actual); IInspectable_Release(ui); IElementVector_Release(elements); IInspectable_Release(children);
    IPanel_Release(panel); IFrameworkElement_Release(grid_framework); IInspectable_Release(grid);
    IInspectable_Release(dp); IInspectable_Release(path); IButtonBaseStatics_Release(statics); IPropertyPathFactory_Release(path_factory);
    IXamlBinding_Release(binding); IButtonBase_Release(button_base); IFrameworkElement_Release(framework); IInspectable_Release(binding_object); IInspectable_Release(button); RoUninitialize();
    puts("Command binding resolves its inherited data context"); return 0;
}
