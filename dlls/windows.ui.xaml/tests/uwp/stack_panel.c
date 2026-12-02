/* StackPanel background and horizontal placement of real child elements. */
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
    IInspectable *object, *children, *child[2], *ui, *paint[3], *retrieved;
    IStackPanel *stack; IPanel *panel; IElementVector *vector; IBorder *border; IFrameworkElement *element;
    HRESULT (__cdecl *draw)(IInspectable *, HDC, const RECT *);
    BITMAPINFO info = {0}; HDC dc; HBITMAP bitmap, previous; DWORD *pixels;
    RECT bounds = {0,0,60,20}; unsigned int i;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.StackPanel", &object)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IStackPanel, (void **)&stack)) ||
        FAILED(IInspectable_QueryInterface(object, &IID_IPanel, (void **)&panel)) ||
        FAILED(IStackPanel_put_Orientation(stack, 0)) || FAILED(IPanel_get_Children(panel, &children)) ||
        FAILED(IInspectable_QueryInterface(children, &IID_IElementVector, (void **)&vector))) return 2;
    for (i = 0; i < 3; ++i) if (FAILED(brush(colors[i], &paint[i]))) return 3;
    if (FAILED(IPanel_put_Background(panel, paint[2])) || FAILED(IPanel_get_Background(panel, &retrieved)) || retrieved != paint[2]) return 4;
    IInspectable_Release(retrieved);
    for (i = 0; i < 2; ++i)
    {
        if (FAILED(activate(L"Windows.UI.Xaml.Controls.Border", &child[i])) ||
            FAILED(IInspectable_QueryInterface(child[i], &IID_IBorder, (void **)&border)) ||
            FAILED(IInspectable_QueryInterface(child[i], &IID_IFrameworkElement, (void **)&element)) ||
            FAILED(IBorder_put_Background(border, paint[i])) || FAILED(IFrameworkElement_put_Width(element, 20)) ||
            FAILED(IInspectable_QueryInterface(child[i], &ui_iid, (void **)&ui)) || FAILED(IElementVector_Append(vector, ui))) return 5;
        IInspectable_Release(ui); IFrameworkElement_Release(element); IBorder_Release(border);
    }
    draw = (void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"), "__wine_xaml_draw_element");
    dc = CreateCompatibleDC(NULL); info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = 60;
    info.bmiHeader.biHeight = -20; info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!draw || !dc || !bitmap) return 6;
    memset(pixels, 0, 60 * 20 * sizeof(*pixels)); previous = SelectObject(dc, bitmap);
    if (FAILED(draw(object, dc, &bounds))) return 7;
    GdiFlush();
    if ((pixels[10 * 60 + 10] & 0xffffff) != 0xff0000 || (pixels[10 * 60 + 30] & 0xffffff) != 0x0000ff ||
        (pixels[10 * 60 + 50] & 0xffffff) != 0x00ff00) return 8;
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc);
    for (i = 0; i < 2; ++i) IInspectable_Release(child[i]);
    for (i = 0; i < 3; ++i) IInspectable_Release(paint[i]);
    IElementVector_Release(vector); IInspectable_Release(children); IPanel_Release(panel); IStackPanel_Release(stack); IInspectable_Release(object);
    RoUninitialize(); return 0;
}
