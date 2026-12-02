#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"

int main(void)
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Media.XamlCompositionBrushBase";
    IXamlCompositionBrushBaseFactory *factory;
    IXamlCompositionBrushBase *composition;
    IInspectable *inner;
    IBrush *brush;
    __x_ABI_CWine_CXaml_CXamlColor expected = {255, 12, 34, 56}, actual;
    HSTRING name;
    DOUBLE opacity;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(WindowsCreateString(class_name, ARRAYSIZE(class_name) - 1, &name))) return 2;
    hr = RoGetActivationFactory(name, &IID_IXamlCompositionBrushBaseFactory, (void **)&factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 3;
    hr = IXamlCompositionBrushBaseFactory_CreateInstance(factory, NULL, &inner, &composition);
    if (FAILED(hr) || !inner || !composition) return 4;
    if (FAILED(IXamlCompositionBrushBase_put_FallbackColor(composition, expected)) ||
        FAILED(IXamlCompositionBrushBase_get_FallbackColor(composition, &actual)) ||
        memcmp(&expected, &actual, sizeof(actual))) return 5;
    if (FAILED(IXamlCompositionBrushBase_QueryInterface(composition, &IID_IBrush, (void **)&brush)) ||
        FAILED(IBrush_put_Opacity(brush, 0.5)) || FAILED(IBrush_get_Opacity(brush, &opacity)) || opacity != 0.5) return 6;
    IBrush_Release(brush);
    IXamlCompositionBrushBase_Release(composition);
    IInspectable_Release(inner);
    IXamlCompositionBrushBaseFactory_Release(factory);
    if (FAILED(WindowsCreateString(L"Windows.UI.Xaml.Media.RevealBorderBrush", 39, &name))) return 7;
    hr = RoActivateInstance(name, &inner);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 8;
    {
        IRevealBrush *reveal;
        if (FAILED(IInspectable_QueryInterface(inner, &IID_IRevealBrush, (void **)&reveal))) return 9;
        if (FAILED(IRevealBrush_put_Color(reveal, expected)) || FAILED(IRevealBrush_get_Color(reveal, &actual)) ||
            memcmp(&expected, &actual, sizeof(actual))) return 10;
        IRevealBrush_Release(reveal);
    }
    IInspectable_Release(inner);
    RoUninitialize();
    return 0;
}
