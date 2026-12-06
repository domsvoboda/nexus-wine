/* Linear gradient stops, interpolation and relative transform rendering. */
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
#include <wchar.h>
typedef HRESULT (__cdecl *draw_fn)(IInspectable *, HDC, const RECT *);
static HRESULT activate(const WCHAR *id, IInspectable **out)
{ HSTRING name; HRESULT hr = WindowsCreateString(id, wcslen(id), &name); if (SUCCEEDED(hr)) hr = RoActivateInstance(name, out); WindowsDeleteString(name); return hr; }
int main(void)
{
    IInspectable *object, *brush_obj, *red_obj, *blue_obj, *stops_obj, *scale_obj;
    IBorder *border; ILinearGradientBrush *linear; IGradientBrush *gradient; IGradientStop *red, *blue;
    IGradientStopVector *stops; IScaleTransform *scale; IBrush *brush;
    __x_ABI_CWine_CXaml_CXamlColor red_color = {255,255,0,0}, blue_color = {255,0,0,255};
    __x_ABI_CWindows_CFoundation_CPoint start = {0,0}, end = {1,0};
    HDC dc; HBITMAP bitmap, previous; BITMAPINFO info = {0}; DWORD *pixels;
    RECT bounds = {0,0,100,20}; COLORREF left, right; HMODULE module; draw_fn draw;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Border", &object)) || FAILED(activate(L"Windows.UI.Xaml.Media.LinearGradientBrush", &brush_obj)) ||
        FAILED(activate(L"Windows.UI.Xaml.Media.GradientStop", &red_obj)) || FAILED(activate(L"Windows.UI.Xaml.Media.GradientStop", &blue_obj)) ||
        FAILED(activate(L"Windows.UI.Xaml.Media.ScaleTransform", &scale_obj))) return 2;
    if (FAILED(IInspectable_QueryInterface(object, &IID_IBorder, (void **)&border)) ||
        FAILED(IInspectable_QueryInterface(brush_obj, &IID_ILinearGradientBrush, (void **)&linear)) ||
        FAILED(IInspectable_QueryInterface(brush_obj, &IID_IGradientBrush, (void **)&gradient)) ||
        FAILED(IInspectable_QueryInterface(brush_obj, &IID_IBrush, (void **)&brush)) ||
        FAILED(IInspectable_QueryInterface(red_obj, &IID_IGradientStop, (void **)&red)) ||
        FAILED(IInspectable_QueryInterface(blue_obj, &IID_IGradientStop, (void **)&blue)) ||
        FAILED(IInspectable_QueryInterface(scale_obj, &IID_IScaleTransform, (void **)&scale))) return 3;
    if (FAILED(ILinearGradientBrush_put_StartPoint(linear, start)) || FAILED(ILinearGradientBrush_put_EndPoint(linear, end)) ||
        FAILED(IGradientStop_put_Color(red, red_color)) || FAILED(IGradientStop_put_Color(blue, blue_color)) ||
        FAILED(IGradientStop_put_Offset(red, 0)) || FAILED(IGradientStop_put_Offset(blue, 1)) ||
        FAILED(IGradientBrush_get_GradientStops(gradient, &stops_obj)) ||
        FAILED(IInspectable_QueryInterface(stops_obj, &IID_IGradientStopVector, (void **)&stops)) ||
        FAILED(IGradientStopVector_Append(stops, red_obj)) || FAILED(IGradientStopVector_Append(stops, blue_obj)) ||
        FAILED(IBorder_put_Background(border, brush_obj))) return 4;
    module = GetModuleHandleW(L"windows.ui.xaml.dll"); draw = (void *)GetProcAddress(module, "__wine_xaml_draw_element");
    dc = CreateCompatibleDC(NULL); info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = 100; info.bmiHeader.biHeight = -20;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!draw || !dc || !bitmap) return 5;
    previous = SelectObject(dc, bitmap);
    if (FAILED(draw(object, dc, &bounds))) return 6;
    left = GetPixel(dc, 5, 10); right = GetPixel(dc, 95, 10);
    if (GetRValue(left) < 220 || GetBValue(left) > 40 || GetBValue(right) < 220 || GetRValue(right) > 40) return 7;
    if (FAILED(IScaleTransform_put_CenterX(scale, .5)) || FAILED(IScaleTransform_put_ScaleX(scale, -1)) || FAILED(IBrush_put_RelativeTransform(brush, scale_obj))) return 8;
    if (FAILED(draw(object, dc, &bounds))) return 9;
    left = GetPixel(dc, 5, 10); right = GetPixel(dc, 95, 10);
    if (GetBValue(left) < 220 || GetRValue(left) > 40 || GetRValue(right) < 220 || GetBValue(right) > 40) return 10;
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc);
    IGradientStopVector_Release(stops); IInspectable_Release(stops_obj); IScaleTransform_Release(scale); IGradientStop_Release(red); IGradientStop_Release(blue);
    IBrush_Release(brush); IGradientBrush_Release(gradient); ILinearGradientBrush_Release(linear); IBorder_Release(border);
    IInspectable_Release(scale_obj); IInspectable_Release(blue_obj); IInspectable_Release(red_obj); IInspectable_Release(brush_obj); IInspectable_Release(object);
    RoUninitialize(); return 0;
}
