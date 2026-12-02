/* ControlTemplate identity and target-type ABI. */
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

int main(void)
{
    IInspectable *instance;
    IControlTemplate *template;
    IFrameworkTemplate *framework;
    IUnknown *identity;
    IInspectable *button, *returned;
    IControl *control;
    IFrameworkElement *element;
    boolean applied;
    TypeName type = {0}, result = {0};
    HSTRING name;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.ControlTemplate", 40, &name);
    hr = RoActivateInstance(name, &instance);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 2;
    if (FAILED(IInspectable_QueryInterface(instance, &IID_IControlTemplate, (void **)&template))) return 3;
    if (FAILED(IInspectable_QueryInterface(instance, &IID_IFrameworkTemplate, (void **)&framework))) return 4;
    if (FAILED(IFrameworkTemplate_QueryInterface(framework, &IID_IUnknown, (void **)&identity)) || identity != (IUnknown *)instance) return 5;
    IUnknown_Release(identity);
    WindowsCreateString(L"Windows.UI.Xaml.Controls.Button", 31, &type.Name);
    type.Kind = TypeKind_Metadata;
    hr = IControlTemplate_put_TargetType(template, type);
    WindowsDeleteString(type.Name);
    if (FAILED(hr) || FAILED(IControlTemplate_get_TargetType(template, &result))) return 6;
    if (result.Kind != TypeKind_Metadata || wcscmp(WindowsGetStringRawBuffer(result.Name, NULL), L"Windows.UI.Xaml.Controls.Button")) return 7;
    WindowsDeleteString(result.Name);
    WindowsCreateString(L"Windows.UI.Xaml.Controls.Button", 31, &name);
    hr = RoActivateInstance(name, &button);
    WindowsDeleteString(name);
    if (FAILED(hr) || FAILED(IInspectable_QueryInterface(button, &IID_IControl, (void **)&control))) return 8;
    if (FAILED(IInspectable_QueryInterface(button, &IID_IFrameworkElement, (void **)&element))) return 14;
    WindowsCreateString(L"Missing", 7, &name);
    returned = (IInspectable *)0xdeadbeef;
    hr = IFrameworkElement_FindName(element, name, &returned);
    WindowsDeleteString(name);
    IFrameworkElement_Release(element);
    if (FAILED(hr) || returned) return 15;
    if (FAILED(IControl_ApplyTemplate(control, &applied)) || applied) return 9;
    if (FAILED(IControl_put_Template(control, instance)) || FAILED(IControl_get_Template(control, &returned))) return 10;
    if (FAILED(IInspectable_QueryInterface(returned, &IID_IUnknown, (void **)&identity)) || identity != (IUnknown *)instance) return 11;
    IUnknown_Release(identity); IInspectable_Release(returned);
    if (IControl_ApplyTemplate(control, &applied) != E_NOTIMPL || applied) return 12;
    if (FAILED(IControl_put_Template(control, NULL)) || FAILED(IControl_get_Template(control, &returned)) || returned) return 13;
    IControl_Release(control); IInspectable_Release(button);
    IFrameworkTemplate_Release(framework); IControlTemplate_Release(template); IInspectable_Release(instance);
    RoUninitialize(); return 0;
}
