/* ToolTip activation, content-control composition, and properties. */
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
    IInspectable *object = NULL;
    IToolTip *tip = NULL;
    IContentControl *content = NULL;
    HSTRING name;
    DOUBLE offset;
    boolean open;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.ToolTip", 32, &name);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &object);
    WindowsDeleteString(name);
    if (FAILED(hr) || FAILED(IInspectable_QueryInterface(object, &IID_IToolTip, (void **)&tip)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IContentControl, (void **)&content))) return 2;
    if (FAILED(IToolTip_put_HorizontalOffset(tip, 4.5)) || FAILED(IToolTip_get_HorizontalOffset(tip, &offset)) || offset != 4.5 ||
        FAILED(IToolTip_get_IsOpen(tip, &open)) || open || IToolTip_put_IsOpen(tip, TRUE) != E_NOTIMPL) return 3;
    IContentControl_Release(content); IToolTip_Release(tip); IInspectable_Release(object); RoUninitialize(); return 0;
}
