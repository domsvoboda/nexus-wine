/* Verify IUIElement4 AccessKey storage and controlling identity. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include <wchar.h>

static const IID ui4_iid = {0x69145cd4,0x199a,0x4657,{0x9e,0x57,0xe9,0x9e,0x8f,0x13,0x67,0x12}};
typedef HRESULT (WINAPI *get_key_fn)(IInspectable *, HSTRING *);
typedef HRESULT (WINAPI *put_key_fn)(IInspectable *, HSTRING);
static int check(const WCHAR *class_name)
{
    IInspectable *object, *ui4;
    IUnknown *identity, *ui_identity;
    HSTRING name, key, actual;
    void **vtable;
    INT32 comparison;
    HRESULT hr;
    WindowsCreateString(class_name, wcslen(class_name), &name);
    hr = RoActivateInstance(name, &object);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 1;
    if (FAILED(IInspectable_QueryInterface(object, &ui4_iid, (void **)&ui4))) return 2;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IUnknown, (void **)&identity)) ||
        FAILED(IInspectable_QueryInterface(ui4, &IID_IUnknown, (void **)&ui_identity)) || identity != ui_identity) return 3;
    IUnknown_Release(identity); IUnknown_Release(ui_identity);
    vtable = *(void ***)ui4;
    WindowsCreateString(L"N", 1, &key);
    if (FAILED(((put_key_fn)vtable[15])(ui4, key)) || FAILED(((get_key_fn)vtable[14])(ui4, &actual)) ||
        FAILED(WindowsCompareStringOrdinal(key, actual, &comparison)) || comparison) return 4;
    WindowsDeleteString(actual);
    if (FAILED(((put_key_fn)vtable[15])(ui4, NULL)) || FAILED(((get_key_fn)vtable[14])(ui4, &actual)) ||
        !WindowsIsStringEmpty(actual)) return 5;
    WindowsDeleteString(actual); WindowsDeleteString(key);
    IInspectable_Release(ui4); IInspectable_Release(object);
    return 0;
}
int main(void)
{
    int result;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if ((result = check(L"Windows.UI.Xaml.Controls.Button"))) return result + 10;
    if ((result = check(L"Windows.UI.Xaml.Controls.Grid"))) return result + 20;
    if ((result = check(L"Windows.UI.Xaml.Controls.UserControl"))) return result + 30;
    RoUninitialize();
    return 0;
}
