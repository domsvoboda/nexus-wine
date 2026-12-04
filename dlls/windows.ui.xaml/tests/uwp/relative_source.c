/* RelativeSource activation, modes, and Binding ownership. */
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

static HRESULT activate(const WCHAR *name, IInspectable **out)
{
    HSTRING string;
    HRESULT hr = WindowsCreateString(name, lstrlenW(name), &string);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(string, out);
    WindowsDeleteString(string);
    return hr;
}
int main(void)
{
    IInspectable *object = NULL, *binding_object = NULL, *stored = NULL;
    IRelativeSource *source = NULL;
    IXamlBinding *binding = NULL;
    INT32 mode;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Data.RelativeSource", &object)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IRelativeSource, (void **)&source))) return 2;
    if (FAILED(IRelativeSource_get_Mode(source, &mode)) || mode != 0 ||
        FAILED(IRelativeSource_put_Mode(source, 1)) || FAILED(IRelativeSource_get_Mode(source, &mode)) || mode != 1 ||
        FAILED(IRelativeSource_put_Mode(source, 2)) || IRelativeSource_put_Mode(source, 3) != E_INVALIDARG) return 3;
    if (FAILED(activate(L"Windows.UI.Xaml.Data.Binding", &binding_object)) ||
        FAILED(IInspectable_QueryInterface(binding_object, &IID_IXamlBinding, (void **)&binding)) ||
        FAILED(IXamlBinding_put_RelativeSource(binding, object)) ||
        FAILED(IXamlBinding_get_RelativeSource(binding, &stored)) || stored != object) return 4;
    IInspectable_Release(stored); IXamlBinding_Release(binding); IInspectable_Release(binding_object);
    IRelativeSource_Release(source); IInspectable_Release(object); RoUninitialize(); return 0;
}
