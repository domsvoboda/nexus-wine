#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"

int main(void)
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Controls.Frame";
    IFrameFactory *factory;
    INavigate *navigate;
    IUnknown *identity;
    __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName type = {0};
    boolean success = TRUE;
    IBindingFactory *binding_factory;
    IXamlBinding *binding;
    IInspectable *frame, *inner;
    HSTRING name;
    HRESULT hr;

    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(WindowsCreateString(class_name, ARRAYSIZE(class_name) - 1, &name))) return 2;
    hr = RoGetActivationFactory(name, &IID_IFrameFactory, (void **)&factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 3;
    hr = IFrameFactory_CreateInstance(factory, NULL, NULL, &frame);
    if (FAILED(hr) || !frame) return 4;
    IInspectable_Release(frame);
    hr = IFrameFactory_CreateInstance(factory, NULL, &inner, &frame);
    if (FAILED(hr) || !frame || !inner) return 5;
    IInspectable_Release(inner);
    hr = IInspectable_QueryInterface(frame, &IID_INavigate, (void **)&navigate);
    if (FAILED(hr)) return 10;
    hr = INavigate_QueryInterface(navigate, &IID_IUnknown, (void **)&identity);
    if (FAILED(hr) || identity != (IUnknown *)frame) return 11;
    IUnknown_Release(identity);
    hr = INavigate_Navigate(navigate, type, &success);
    if (hr != E_INVALIDARG || success) return 12;
    INavigate_Release(navigate);
    IInspectable_Release(frame);
    IFrameFactory_Release(factory);
    if (FAILED(WindowsCreateString(L"Windows.UI.Xaml.Data.Binding", 28, &name))) return 6;
    hr = RoGetActivationFactory(name, &IID_IBindingFactory, (void **)&binding_factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 7;
    hr = IBindingFactory_CreateInstance(binding_factory, NULL, NULL, &binding);
    if (FAILED(hr) || !binding) return 8;
    IXamlBinding_Release(binding);
    hr = IBindingFactory_CreateInstance(binding_factory, NULL, &inner, &binding);
    if (FAILED(hr) || !binding || !inner) return 9;
    IInspectable_Release(inner);
    IXamlBinding_Release(binding);
    IBindingFactory_Release(binding_factory);
    RoUninitialize();
    return 0;
}
