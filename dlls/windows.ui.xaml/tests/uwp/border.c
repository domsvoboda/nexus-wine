/* Check Border ownership, identity, and layout properties. */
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
#include <string.h>
#include <wchar.h>
typedef HRESULT (__cdecl *draw_fn)(IInspectable *, HDC, const RECT *);
static HRESULT activate(const WCHAR *name, IInspectable **out);
static int check_rendering(IInspectable *object, IBorder *border)
{
    IInspectable *background, *stroke;
    ISolidColorBrush *solid;
    __x_ABI_CWine_CXaml_CXamlColor red = {255, 255, 0, 0}, blue = {255, 0, 0, 255};
    __x_ABI_CWine_CXaml_CXamlThickness thickness = {4, 4, 4, 4};
    __x_ABI_CWine_CXaml_CXamlCornerRadius radius = {12, 12, 12, 12};
    BITMAPINFO info = {0};
    HMODULE module;
    HDC dc;
    HBITMAP bitmap, previous;
    DWORD *pixels;
    RECT bounds = {0, 0, 40, 40};
    draw_fn draw;
    int result = 0;
    if (FAILED(activate(L"Windows.UI.Xaml.Media.SolidColorBrush", &background)) ||
        FAILED(activate(L"Windows.UI.Xaml.Media.SolidColorBrush", &stroke))) return 1;
    if (FAILED(IInspectable_QueryInterface(background, &IID_ISolidColorBrush, (void **)&solid))) return 2;
    if (FAILED(ISolidColorBrush_put_Color(solid, red))) return 3;
    ISolidColorBrush_Release(solid);
    if (FAILED(IInspectable_QueryInterface(stroke, &IID_ISolidColorBrush, (void **)&solid))) return 4;
    if (FAILED(ISolidColorBrush_put_Color(solid, blue))) return 5;
    ISolidColorBrush_Release(solid);
    if (FAILED(IBorder_put_Background(border, background)) || FAILED(IBorder_put_BorderBrush(border, stroke)) ||
        FAILED(IBorder_put_BorderThickness(border, thickness)) || FAILED(IBorder_put_CornerRadius(border, radius))) return 6;
    module = LoadLibraryW(L"windows.ui.xaml.dll");
    if (!module || !(draw = (draw_fn)GetProcAddress(module, "__wine_xaml_draw_element"))) return 7;
    dc = CreateCompatibleDC(NULL);
    info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = 40; info.bmiHeader.biHeight = -40;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!dc || !bitmap) return 8;
    memset(pixels, 0, 40 * 40 * sizeof(*pixels)); previous = SelectObject(dc, bitmap);
    if (FAILED(draw(object, dc, &bounds))) result = 9;
    GdiFlush();
    if (!result && ((pixels[0] & 0xffffff) != 0 || (pixels[20] & 0xffffff) != 0x0000ff ||
                    (pixels[20 * 40 + 20] & 0xffffff) != 0xff0000)) result = 10;
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc); FreeLibrary(module);
    IInspectable_Release(background); IInspectable_Release(stroke);
    return result;
}

static HRESULT activate(const WCHAR *name, IInspectable **out)
{
    HSTRING class_name;
    HRESULT hr;
    if (FAILED(hr = WindowsCreateString(name, wcslen(name), &class_name))) return hr;
    hr = RoActivateInstance(class_name, out);
    WindowsDeleteString(class_name);
    return hr;
}
int main(void)
{
    IInspectable *object, *child, *retrieved, *second;
    IBorder *border, *other;
    IUnknown *identity, *border_identity;
    int rendering;
    __x_ABI_CWine_CXaml_CXamlThickness padding = {2, 3, 4, 5}, actual, invalid = {-1, 0, 0, 0};
    __x_ABI_CWine_CXaml_CXamlCornerRadius rounded = {1, 2, 3, 4}, actual_corner;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Border", &object)) ||
        FAILED(activate(L"Windows.UI.Xaml.Controls.Border", &second)) ||
        FAILED(activate(L"Windows.UI.Xaml.Controls.Grid", &child))) return 2;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IBorder, (void **)&border)) ||
        FAILED(IInspectable_QueryInterface(second, &IID_IBorder, (void **)&other))) return 3;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IUnknown, (void **)&identity)) ||
        FAILED(IBorder_QueryInterface(border, &IID_IUnknown, (void **)&border_identity)) || identity != border_identity) return 4;
    IUnknown_Release(identity); IUnknown_Release(border_identity);
    if (FAILED(IBorder_put_Padding(border, padding)) || FAILED(IBorder_get_Padding(border, &actual)) ||
        actual.left != 2 || actual.top != 3 || actual.right != 4 || actual.bottom != 5) return 5;
    if (IBorder_put_BorderThickness(border, invalid) != E_INVALIDARG ||
        FAILED(IBorder_put_CornerRadius(border, rounded)) || FAILED(IBorder_get_CornerRadius(border, &actual_corner)) ||
        actual_corner.top_left != 1 || actual_corner.top_right != 2 ||
        actual_corner.bottom_right != 3 || actual_corner.bottom_left != 4) return 6;
    if ((rendering = check_rendering(object, border))) return 10 + rendering;
    if (FAILED(IBorder_put_Child(border, child)) || FAILED(IBorder_get_Child(border, &retrieved)) || !retrieved) return 7;
    IInspectable_Release(retrieved);
    if (IBorder_put_Child(other, child) != E_INVALIDARG || IBorder_put_Child(border, object) != E_INVALIDARG) return 8;
    if (FAILED(IBorder_put_Child(border, NULL)) || FAILED(IBorder_put_Child(other, child))) return 9;
    IBorder_Release(other); IBorder_Release(border);
    IInspectable_Release(child); IInspectable_Release(second); IInspectable_Release(object);
    RoUninitialize();
    return 0;
}
