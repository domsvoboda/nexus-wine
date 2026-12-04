/* Grid border and padding render and reserve space for children. */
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
static HRESULT activate(const WCHAR *name, IInspectable **out)
{ HSTRING text; HRESULT hr = WindowsCreateString(name, lstrlenW(name), &text); if (SUCCEEDED(hr)) hr = RoActivateInstance(text, out); WindowsDeleteString(text); return hr; }
static HRESULT brush(__x_ABI_CWine_CXaml_CXamlColor color, IInspectable **out)
{ ISolidColorBrush *solid; HRESULT hr = activate(L"Windows.UI.Xaml.Media.SolidColorBrush", out); if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(*out, &IID_ISolidColorBrush, (void **)&solid); if (SUCCEEDED(hr)) { hr = ISolidColorBrush_put_Color(solid, color); ISolidColorBrush_Release(solid); } return hr; }
int main(void)
{
    const GUID ui_iid = {0x676d0be9,0xb65c,0x41c6,{0xba,0x40,0x58,0xcf,0x87,0xf2,0x01,0xc1}};
    __x_ABI_CWine_CXaml_CXamlColor colors[] = {{255,255,0,0}, {255,0,0,255}, {255,0,255,0}};
    __x_ABI_CWine_CXaml_CXamlThickness thickness = {4,4,4,4}, padding = {3,3,3,3}, actual;
    IInspectable *object, *children, *child, *ui, *paint[3]; IGrid2 *grid; IPanel *panel; IElementVector *vector; IBorder *border;
    HRESULT (__cdecl *draw)(IInspectable *, HDC, const RECT *);
    BITMAPINFO info = {0}; HDC dc; HBITMAP bitmap, previous; DWORD *pixels; RECT bounds = {0,0,40,40}; unsigned int i;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Grid", &object)) || FAILED(IInspectable_QueryInterface(object, &IID_IGrid2, (void **)&grid)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IPanel, (void **)&panel))) return 2;
    for (i = 0; i < 3; ++i) if (FAILED(brush(colors[i], &paint[i]))) return 3;
    if (FAILED(IGrid2_put_BorderBrush(grid, paint[0])) || FAILED(IGrid2_put_BorderThickness(grid, thickness)) ||
        FAILED(IGrid2_put_Padding(grid, padding)) || FAILED(IGrid2_get_Padding(grid, &actual)) || actual.left != 3 ||
        FAILED(IPanel_put_Background(panel, paint[1])) || FAILED(IPanel_get_Children(panel, &children)) ||
        FAILED(IInspectable_QueryInterface(children, &IID_IElementVector, (void **)&vector))) return 4;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Border", &child)) || FAILED(IInspectable_QueryInterface(child, &IID_IBorder, (void **)&border)) ||
        FAILED(IBorder_put_Background(border, paint[2])) || FAILED(IInspectable_QueryInterface(child, &ui_iid, (void **)&ui)) ||
        FAILED(IElementVector_Append(vector, ui))) return 5;
    draw = (void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"), "__wine_xaml_draw_element");
    dc = CreateCompatibleDC(NULL); info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = 40; info.bmiHeader.biHeight = -40;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!draw || !dc || !bitmap) return 6;
    memset(pixels, 0, 40 * 40 * sizeof(*pixels)); previous = SelectObject(dc, bitmap);
    if (FAILED(draw(object, dc, &bounds))) return 7;
    GdiFlush();
    if ((pixels[20 * 40 + 1] & 0xffffff) != 0xff0000 || (pixels[20 * 40 + 5] & 0xffffff) != 0x0000ff ||
        (pixels[20 * 40 + 10] & 0xffffff) != 0x00ff00) return 8;
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc);
    IInspectable_Release(ui); IBorder_Release(border); IInspectable_Release(child); IElementVector_Release(vector); IInspectable_Release(children);
    for (i = 0; i < 3; ++i) IInspectable_Release(paint[i]);
    IPanel_Release(panel); IGrid2_Release(grid); IInspectable_Release(object); RoUninitialize(); return 0;
}
