#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"

int main(void)
{
    IInspectable *object;
    IActivationFactory *factory;
    ISwapChainPanel *panel;
    IGrid *grid;
    IUnknown *identity;
    HSTRING name;
    FLOAT x, y;
    HRESULT hr;
    static const WCHAR cls[] = L"Windows.UI.Xaml.Controls.SwapChainPanel";

    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(WindowsCreateString(cls, ARRAYSIZE(cls) - 1, &name))) return 2;
    hr = RoGetActivationFactory(name, &IID_IActivationFactory, (void **)&factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 3;
    hr = IActivationFactory_ActivateInstance(factory, &object);
    IActivationFactory_Release(factory);
    if (FAILED(hr)) return 4;
    if (FAILED(IInspectable_QueryInterface(object, &IID_ISwapChainPanel, (void **)&panel))) return 5;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IGrid, (void **)&grid))) return 6;
    if (FAILED(ISwapChainPanel_QueryInterface(panel, &IID_IUnknown, (void **)&identity)) || identity != (IUnknown *)object) return 7;
    IUnknown_Release(identity);
    if (FAILED(ISwapChainPanel_get_CompositionScaleX(panel, &x)) || x <= 0) return 8;
    if (FAILED(ISwapChainPanel_get_CompositionScaleY(panel, &y)) || y <= 0) return 9;
    IGrid_Release(grid);
    ISwapChainPanel_Release(panel);
    IInspectable_Release(object);
    RoUninitialize();
    return 0;
}
