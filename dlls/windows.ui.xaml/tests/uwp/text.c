/* Check TextBlock formatting and foreground rendering. */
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
static HRESULT activate(const WCHAR *name, IInspectable **out)
{ HSTRING id; HRESULT hr = WindowsCreateString(name, wcslen(name), &id); if (SUCCEEDED(hr)) hr = RoActivateInstance(id, out); WindowsDeleteString(id); return hr; }
int main(void)
{
    IInspectable *object = NULL, *brush = NULL, *returned = NULL;
    ITextBlock *text = NULL;
    ISolidColorBrush *solid = NULL;
    IFontFamilyFactory *family_factory = NULL;
    IFontFamily *family = NULL;
    IActivationFactory *activation = NULL;
    IInspectable *inner = NULL;
    __x_ABI_CWine_CXaml_CXamlColor color = {255, 255, 0, 0};
    BITMAPINFO info = {0};
    HMODULE module;
    HDC dc;
    HBITMAP bitmap, previous;
    HSTRING label;
    DWORD *pixels;
    UINT16 weight;
    INT32 wrapping;
    RECT bounds = {0, 0, 120, 40};
    draw_fn draw;
    HRESULT (WINAPI *get_factory)(HSTRING, IActivationFactory **);
    unsigned int i;
    BOOL red = FALSE;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.TextBlock", &object)) ||
        FAILED(activate(L"Windows.UI.Xaml.Media.SolidColorBrush", &brush))) return 2;
    if (FAILED(IInspectable_QueryInterface(object, &IID_ITextBlock, (void **)&text)) ||
        FAILED(IInspectable_QueryInterface(brush, &IID_ISolidColorBrush, (void **)&solid))) return 3;
    if (FAILED(ITextBlock_get_FontWeight(text, &weight)) || weight != 400 ||
        FAILED(ITextBlock_put_FontWeight(text, 700)) || FAILED(ITextBlock_get_FontWeight(text, &weight)) || weight != 700 ||
        FAILED(ITextBlock_get_TextWrapping(text, &wrapping)) || wrapping != 1 ||
        FAILED(ITextBlock_put_TextWrapping(text, 2)) || FAILED(ITextBlock_get_TextWrapping(text, &wrapping)) || wrapping != 2 ||
        ITextBlock_put_TextWrapping(text, 0) != E_INVALIDARG) return 4;
    if (FAILED(ISolidColorBrush_put_Color(solid, color)) || FAILED(ITextBlock_put_Foreground(text, brush)) ||
        FAILED(ITextBlock_get_Foreground(text, &returned)) || returned != brush) return 5;
    IInspectable_Release(returned);
    if (FAILED(WindowsCreateString(L"Text", 4, &label)) || FAILED(ITextBlock_put_Text(text, label))) return 6;
    WindowsDeleteString(label);
    if (!(module = LoadLibraryW(L"windows.ui.xaml.dll")) || !(draw = (draw_fn)GetProcAddress(module, "__wine_xaml_draw_element"))) return 7;
    get_factory = (void *)GetProcAddress(module, "DllGetActivationFactory");
    if (!get_factory || FAILED(WindowsCreateString(L"Windows.UI.Xaml.Media.FontFamily", 32, &label)) ||
        FAILED(get_factory(label, &activation))) return 11;
    WindowsDeleteString(label);
    if (FAILED(IActivationFactory_QueryInterface(activation, &IID_IFontFamilyFactory, (void **)&family_factory)) ||
        FAILED(WindowsCreateString(L"Tahoma", 6, &label)) ||
        FAILED(IFontFamilyFactory_CreateInstanceWithName(family_factory, label, NULL, &inner, &family))) return 12;
    WindowsDeleteString(label);
    if (inner || FAILED(IFontFamily_get_Source(family, &label)) || wcscmp(WindowsGetStringRawBuffer(label, NULL), L"Tahoma") ||
        FAILED(ITextBlock_put_FontFamily(text, (IInspectable *)family)) || FAILED(ITextBlock_get_FontFamily(text, &returned)) ||
        returned != (IInspectable *)family) return 13;
    WindowsDeleteString(label); IInspectable_Release(returned);
    IFontFamily_Release(family); IFontFamilyFactory_Release(family_factory); IActivationFactory_Release(activation);
    dc = CreateCompatibleDC(NULL);
    info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = 120; info.bmiHeader.biHeight = -40;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (!dc || !bitmap) return 8;
    for (i = 0; i < 120 * 40; ++i) pixels[i] = 0xffffff;
    previous = SelectObject(dc, bitmap);
    if (FAILED(draw(object, dc, &bounds))) return 9;
    GdiFlush();
    for (i = 0; i < 120 * 40; ++i)
        if (((pixels[i] >> 16) & 255) > ((pixels[i] >> 8) & 255) && ((pixels[i] >> 16) & 255) > (pixels[i] & 255)) { red = TRUE; break; }
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc); FreeLibrary(module);
    ISolidColorBrush_Release(solid); ITextBlock_Release(text); IInspectable_Release(brush); IInspectable_Release(object); RoUninitialize();
    return red ? 0 : 10;
}
