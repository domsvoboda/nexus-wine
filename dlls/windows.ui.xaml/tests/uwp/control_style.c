/* Control style inheritance, local precedence and transactional failures. */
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
#include <wchar.h>
typedef HRESULT (__cdecl *add_fn)(IStyle *, HSTRING, HSTRING, IInspectable *, BOOL, BOOL);
static HRESULT activate(const WCHAR *id, IInspectable **out)
{ HSTRING name; HRESULT hr = WindowsCreateString(id, wcslen(id), &name); if (SUCCEEDED(hr)) hr = RoActivateInstance(name, out); WindowsDeleteString(name); return hr; }
static HRESULT add(add_fn add_setter, IStyle *style, IPropertyValueStatics *statics, const WCHAR *property, INT32 n)
{
    IInspectable *value; HSTRING owner, name; HRESULT hr;
    hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.Control", 32, &owner);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(property, wcslen(property), &name);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(statics, n, &value);
    if (SUCCEEDED(hr)) { hr = add_setter(style, owner, name, value, FALSE, FALSE); IInspectable_Release(value); }
    WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
}
int main(void)
{
    IInspectable *button, *base_obj, *derived_obj, *bad_obj, *current;
    IFrameworkElement *element;
    IControl *control;
    IStyle *base, *derived, *bad;
    IPropertyValueStatics *statics;
    HSTRING name;
    HMODULE module;
    add_fn add_setter;
    INT32 n;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Button", &button)) ||
        FAILED(IInspectable_QueryInterface(button, &IID_IFrameworkElement, (void **)&element)) ||
        FAILED(IInspectable_QueryInterface(button, &IID_IControl, (void **)&control))) return 2;
    if (FAILED(activate(L"Windows.UI.Xaml.Style", &base_obj)) || FAILED(activate(L"Windows.UI.Xaml.Style", &derived_obj)) ||
        FAILED(activate(L"Windows.UI.Xaml.Style", &bad_obj)) || FAILED(IInspectable_QueryInterface(base_obj, &IID_IStyle, (void **)&base)) ||
        FAILED(IInspectable_QueryInterface(derived_obj, &IID_IStyle, (void **)&derived)) || FAILED(IInspectable_QueryInterface(bad_obj, &IID_IStyle, (void **)&bad))) return 3;
    module = GetModuleHandleW(L"windows.ui.xaml.dll"); add_setter = (void *)GetProcAddress(module, "__wine_xaml_add_style_setter");
    WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &name);
    hr = RoGetActivationFactory(name, &IID_IPropertyValueStatics, (void **)&statics); WindowsDeleteString(name);
    if (FAILED(hr) || !add_setter || FAILED(add(add_setter, base, statics, L"HorizontalContentAlignment", 0)) ||
        FAILED(add(add_setter, derived, statics, L"HorizontalContentAlignment", 2)) || FAILED(IStyle_put_BasedOn(derived, base))) return 4;
    if (FAILED(IFrameworkElement_put_Style(element, derived_obj)) || FAILED(IControl_get_HorizontalContentAlignment(control, &n)) || n != 2) return 5;
    if (FAILED(IControl_put_HorizontalContentAlignment(control, 1)) || FAILED(IFrameworkElement_put_Style(element, base_obj)) ||
        FAILED(IControl_get_HorizontalContentAlignment(control, &n)) || n != 1) return 6;
    if (FAILED(add(add_setter, bad, statics, L"HorizontalContentAlignment", 2)) || FAILED(add(add_setter, bad, statics, L"Unsupported", 0))) return 7;
    if (IFrameworkElement_put_Style(element, bad_obj) != E_NOTIMPL || FAILED(IControl_get_HorizontalContentAlignment(control, &n)) || n != 1 ||
        FAILED(IFrameworkElement_get_Style(element, &current)) || current != base_obj) return 8;
    IInspectable_Release(current);
    if (FAILED(IFrameworkElement_put_Style(element, NULL)) || FAILED(IControl_get_HorizontalContentAlignment(control, &n)) || n != 1) return 9;
    IPropertyValueStatics_Release(statics); IStyle_Release(base); IStyle_Release(derived); IStyle_Release(bad);
    IInspectable_Release(base_obj); IInspectable_Release(derived_obj); IInspectable_Release(bad_obj);
    IControl_Release(control); IFrameworkElement_Release(element); IInspectable_Release(button); RoUninitialize(); return 0;
}
