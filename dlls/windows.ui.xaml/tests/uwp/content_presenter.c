/* ContentPresenter activation and basic string content. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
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
    IInspectable *object, *content, *returned;
    IContentPresenter *presenter;
    IFrameworkElement *framework;
    IPropertyValueStatics *statics;
    IPropertyValue *property;
    HSTRING name, text;
    DOUBLE size;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.ContentPresenter", 41, &name);
    hr = RoActivateInstance(name, &object); WindowsDeleteString(name);
    if (FAILED(hr)) return 2;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IContentPresenter, (void **)&presenter)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IFrameworkElement, (void **)&framework))) return 3;
    if (FAILED(IContentPresenter_get_FontSize(presenter, &size)) || size != 14 ||
        FAILED(IContentPresenter_put_FontSize(presenter, 18)) ||
        FAILED(IContentPresenter_get_FontSize(presenter, &size)) || size != 18) return 4;
    WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &name);
    hr = RoGetActivationFactory(name, &IID_IPropertyValueStatics, (void **)&statics); WindowsDeleteString(name);
    WindowsCreateString(L"42", 2, &text);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, text, &content);
    WindowsDeleteString(text);
    if (FAILED(hr) || FAILED(IContentPresenter_put_Content(presenter, content)) ||
        FAILED(IContentPresenter_get_Content(presenter, &returned)) || returned != content ||
        FAILED(IInspectable_QueryInterface(returned, &IID_IPropertyValue, (void **)&property))) return 5;
    if (FAILED(IPropertyValue_GetString(property, &text)) || wcscmp(WindowsGetStringRawBuffer(text, NULL), L"42")) return 6;
    WindowsDeleteString(text); IPropertyValue_Release(property); IInspectable_Release(returned); IInspectable_Release(content);
    {
        HRESULT (__cdecl *bind)(IInspectable *, IInspectable *, HSTRING, HSTRING);
        HRESULT (__cdecl *draw)(IInspectable *, HDC, const RECT *);
        IInspectable *button, *brush, *next_brush, *current;
        IControl *control;
        IControl7 *control7;
        IContentControl *content_control;
        IContentPresenter4 *presenter4;
        IContentPresenter5 *presenter5;
        INT32 sizing;
        HMODULE module = GetModuleHandleW(L"windows.ui.xaml.dll");
        HDC dc = CreateCompatibleDC(NULL);
        HBITMAP bitmap = CreateBitmap(20, 20, 1, 32, NULL), previous;
        RECT bounds = {0, 0, 20, 20};
        bind = (void *)GetProcAddress(module, "__wine_xaml_bind_content_presenter");
        draw = (void *)GetProcAddress(module, "__wine_xaml_draw_element");
        if (!bind || !draw || !dc || !bitmap) return 7;
        previous = SelectObject(dc, bitmap);
        if (FAILED(IPropertyValueStatics_CreateChar16(statics, L'7', &content)) ||
            FAILED(IContentPresenter_put_Content(presenter, content))) return 30;
        PatBlt(dc, 0, 0, 20, 20, WHITENESS);
        SetTextColor(dc, RGB(0, 0, 0));
        if (FAILED(draw(object, dc, &bounds))) return 31;
        {
            int x, y, ink = 0;
            for (y = 0; y < 20; ++y) for (x = 0; x < 20; ++x)
                if (GetPixel(dc, x, y) != RGB(255, 255, 255)) ++ink;
            if (!ink) return 32;
        }
        IInspectable_Release(content);
        WindowsCreateString(L"Windows.UI.Xaml.Controls.Button", 31, &name);
        hr = RoActivateInstance(name, &button); WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IInspectable_QueryInterface(button, &IID_IControl, (void **)&control)) ||
            FAILED(IInspectable_QueryInterface(object, &IID_IContentPresenter4, (void **)&presenter4))) return 8;
        WindowsCreateString(L"FontSize", 8, &name);
        hr = IControl_put_FontSize(control, 22);
        if (SUCCEEDED(hr)) hr = bind(object, button, name, name);
        WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IContentPresenter_get_FontSize(presenter, &size)) || size != 22) return 34;
        {
            __x_ABI_CWine_CXaml_CXamlThickness padding = {1, 0, -1, 0}, actual;
            if (FAILED(IContentPresenter4_put_Padding(presenter4, padding)) ||
                FAILED(IContentPresenter4_get_Padding(presenter4, &actual)) || actual.right != -1) return 33;
        }
        WindowsCreateString(L"Windows.UI.Xaml.Media.SolidColorBrush", 37, &name);
        hr = RoActivateInstance(name, &brush);
        if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &next_brush);
        WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IControl_put_Background(control, brush))) return 9;
        WindowsCreateString(L"Background", 10, &name);
        hr = bind(object, button, name, name); WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IContentPresenter4_get_Background(presenter4, &current)) || current != brush) return 10;
        IInspectable_Release(current);
        if (FAILED(IControl_put_Background(control, next_brush)) || FAILED(draw(object, dc, &bounds)) ||
            FAILED(IContentPresenter4_get_Background(presenter4, &current)) || current != next_brush) return 11;
        IInspectable_Release(current);
        if (FAILED(IInspectable_QueryInterface(button, &IID_IControl7, (void **)&control7)) ||
            FAILED(IInspectable_QueryInterface(button, &IID_IContentControl, (void **)&content_control)) ||
            FAILED(IInspectable_QueryInterface(object, &IID_IContentPresenter5, (void **)&presenter5))) return 13;
        if (FAILED(IControl7_put_BackgroundSizing(control7, 1))) return 14;
        WindowsCreateString(L"BackgroundSizing", 16, &name);
        hr = bind(object, button, name, name); WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IContentPresenter5_get_BackgroundSizing(presenter5, &sizing)) || sizing != 1) return 15;
        WindowsCreateString(L"new", 3, &text);
        hr = IPropertyValueStatics_CreateString(statics, text, &content); WindowsDeleteString(text);
        if (FAILED(hr) || FAILED(IContentControl_put_Content(content_control, content))) return 16;
        WindowsCreateString(L"Content", 7, &name);
        hr = bind(object, button, name, name); WindowsDeleteString(name);
        if (FAILED(hr) || FAILED(IContentPresenter_get_Content(presenter, &current)) || current != content) return 17;
        IInspectable_Release(current); IInspectable_Release(content);
        {
            IInspectable *child, *other;
            IContentPresenter *other_presenter;
            WindowsCreateString(L"Windows.UI.Xaml.Controls.Grid", 29, &name);
            hr = RoActivateInstance(name, &child); WindowsDeleteString(name);
            WindowsCreateString(L"Windows.UI.Xaml.Controls.ContentPresenter", 41, &name);
            if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &other);
            WindowsDeleteString(name);
            if (FAILED(hr) || FAILED(IInspectable_QueryInterface(other, &IID_IContentPresenter, (void **)&other_presenter)) ||
                FAILED(IContentControl_put_Content(content_control, child)) || FAILED(draw(object, dc, &bounds)) ||
                FAILED(IContentPresenter_get_Content(presenter, &current)) || current != child ||
                IContentPresenter_put_Content(other_presenter, child) != E_INVALIDARG) return 18;
            IInspectable_Release(current);
            if (FAILED(IContentControl_put_Content(content_control, NULL)) || FAILED(draw(object, dc, &bounds)) ||
                FAILED(IContentPresenter_put_Content(other_presenter, child))) return 19;
            IContentPresenter_Release(other_presenter); IInspectable_Release(other); IInspectable_Release(child);
        }
        IContentPresenter5_Release(presenter5); IContentControl_Release(content_control); IControl7_Release(control7);
        IControl_Release(control); IInspectable_Release(button);
        if (FAILED(draw(object, dc, &bounds)) || FAILED(IContentPresenter4_get_Background(presenter4, &current)) || current) return 12;
        IInspectable_Release(brush); IInspectable_Release(next_brush); IContentPresenter4_Release(presenter4);
        {
            IInspectable *rounded, *red;
            IContentPresenter4 *rounded4;
            ISolidColorBrush *solid;
            __x_ABI_CWine_CXaml_CXamlColor color = {255, 255, 0, 0};
            __x_ABI_CWine_CXaml_CXamlCornerRadius radius = {8, 8, 8, 8};
            WindowsCreateString(L"Windows.UI.Xaml.Controls.ContentPresenter", 41, &name);
            hr = RoActivateInstance(name, &rounded); WindowsDeleteString(name);
            WindowsCreateString(L"Windows.UI.Xaml.Media.SolidColorBrush", 37, &name);
            if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &red);
            WindowsDeleteString(name);
            if (FAILED(hr) || FAILED(IInspectable_QueryInterface(rounded, &IID_IContentPresenter4, (void **)&rounded4)) ||
                FAILED(IInspectable_QueryInterface(red, &IID_ISolidColorBrush, (void **)&solid)) ||
                FAILED(ISolidColorBrush_put_Color(solid, color)) || FAILED(IContentPresenter4_put_Background(rounded4, red)) ||
                FAILED(IContentPresenter4_put_CornerRadius(rounded4, radius))) return 20;
            PatBlt(dc, 0, 0, 20, 20, WHITENESS);
            if (FAILED(draw(rounded, dc, &bounds)) || GetPixel(dc, 0, 0) != RGB(255, 255, 255) ||
                GetPixel(dc, 10, 10) != RGB(255, 0, 0)) return 21;
            ISolidColorBrush_Release(solid); IContentPresenter4_Release(rounded4); IInspectable_Release(red); IInspectable_Release(rounded);
        }
        SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc);
    }
    IPropertyValueStatics_Release(statics); IFrameworkElement_Release(framework); IContentPresenter_Release(presenter); IInspectable_Release(object);
    RoUninitialize(); return 0;
}
