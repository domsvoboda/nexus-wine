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
static HRESULT activate(const WCHAR *name, IInspectable **out)
{ HSTRING string; HRESULT hr = WindowsCreateString(name, lstrlenW(name), &string); if (FAILED(hr)) return hr; hr = RoActivateInstance(string, out); WindowsDeleteString(string); return hr; }
int main(void)
{
    IInspectable *object = NULL, *child = NULL, *actual = NULL; IPopup *popup = NULL;
    boolean value; DOUBLE offset;
    RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Primitives.Popup", &object)) || FAILED(activate(L"Windows.UI.Xaml.Controls.Button", &child))) return 1;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IPopup, (void **)&popup))) return 2;
    if (FAILED(IPopup_get_IsOpen(popup, &value)) || value || IPopup_put_IsOpen(popup, TRUE) != E_NOTIMPL) return 3;
    if (FAILED(IPopup_put_Child(popup, child)) || FAILED(IPopup_get_Child(popup, &actual)) || !actual) return 4;
    IInspectable_Release(actual);
    if (FAILED(IPopup_put_HorizontalOffset(popup, 12.5)) || FAILED(IPopup_get_HorizontalOffset(popup, &offset)) || offset != 12.5) return 5;
    if (FAILED(IPopup_put_IsLightDismissEnabled(popup, TRUE)) || FAILED(IPopup_get_IsLightDismissEnabled(popup, &value)) || !value) return 6;
    if (FAILED(IPopup_put_Child(popup, NULL))) return 7;
    IPopup_Release(popup); IInspectable_Release(child); IInspectable_Release(object); RoUninitialize();
    puts("Closed Popup child, offsets and light dismissal passed"); return 0;
}
