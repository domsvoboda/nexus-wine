/* A ScrollViewer hosts and clips a child and can scroll its measured extent. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Wine_Xaml
#include "windows.foundation.h"
#include "xaml_private.h"

struct handler { const struct handler_vtbl *vtbl; LONG ref; unsigned int calls; };
struct handler_vtbl { HRESULT (WINAPI *query)(struct handler *, REFIID, void **); ULONG (WINAPI *addref)(struct handler *); ULONG (WINAPI *release)(struct handler *); HRESULT (WINAPI *invoke)(struct handler *, IInspectable *, IInspectable *); };
static HRESULT WINAPI handler_query(struct handler *h, REFIID id, void **out) { if (!out) return E_POINTER; *out=h; ++h->ref; return S_OK; }
static ULONG WINAPI handler_addref(struct handler *h) { return ++h->ref; }
static ULONG WINAPI handler_release(struct handler *h) { return --h->ref; }
static HRESULT WINAPI handler_invoke(struct handler *h,IInspectable *sender,IInspectable *args)
{
    IScrollViewerViewChangedArgs *changed; boolean intermediate=TRUE; HRESULT hr;
    if (!sender || !args) return E_POINTER;
    hr=IInspectable_QueryInterface(args,&IID_IScrollViewerViewChangedArgs,(void **)&changed);
    if (SUCCEEDED(hr)) { hr=IScrollViewerViewChangedArgs_get_IsIntermediate(changed,&intermediate); IScrollViewerViewChangedArgs_Release(changed); }
    if (FAILED(hr) || intermediate) return E_FAIL;
    ++h->calls; return S_OK;
}
static const struct handler_vtbl handler_vtbl={handler_query,handler_addref,handler_release,handler_invoke};

int main(void)
{
    IInspectable *viewer, *child, *returned;
    IScrollViewer *scroll;
    IScrollViewer2 *scroll2;
    IPropertyValueStatics *statics;
    IInspectable *offset;
    EventRegistrationToken token;
    struct handler handler={&handler_vtbl,1,0};
    boolean changed;
    IContentControl *content;
    IFrameworkElement *framework;
    HRESULT (__cdecl *draw)(IInspectable *, HDC, const RECT *);
    HDC dc; HBITMAP bitmap, previous; RECT bounds = {0, 0, 80, 20};
    HSTRING name; DOUBLE value;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.ScrollViewer", 37, &name);
    if (FAILED(RoActivateInstance(name, &viewer))) return 2;
    WindowsDeleteString(name);
    if (FAILED(IInspectable_QueryInterface(viewer, &IID_IScrollViewer, (void **)&scroll)) ||
        FAILED(IInspectable_QueryInterface(viewer, &IID_IContentControl, (void **)&content)) ||
        FAILED(IInspectable_QueryInterface(viewer, &IID_IScrollViewer2, (void **)&scroll2))) return 3;
    if (FAILED(IScrollViewer_add_ViewChanged(scroll,(IUnknown *)&handler,&token))) return 8;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.TextBlock", 34, &name);
    if (FAILED(RoActivateInstance(name, &child))) return 4;
    WindowsDeleteString(name);
    if (FAILED(IInspectable_QueryInterface(child, &IID_IFrameworkElement, (void **)&framework)) ||
        FAILED(IFrameworkElement_put_Height(framework, 100)) || FAILED(IContentControl_put_Content(content, child)) ||
        FAILED(IContentControl_get_Content(content, &returned)) || returned != child) return 5;
    IInspectable_Release(returned);
    draw = (void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"), "__wine_xaml_draw_element");
    dc = CreateCompatibleDC(NULL); bitmap = CreateBitmap(80, 20, 1, 32, NULL);
    if (!draw || !dc || !bitmap) return 6;
    previous = SelectObject(dc, bitmap);
    if (FAILED(draw(viewer, dc, &bounds)) || FAILED(IScrollViewer_get_ViewportHeight(scroll, &value)) || value != 20 ||
        FAILED(IScrollViewer_get_ScrollableHeight(scroll, &value)) || value != 80 ||
        FAILED(IScrollViewer_ScrollToVerticalOffset(scroll, 30)) ||
        FAILED(IScrollViewer_get_VerticalOffset(scroll, &value)) || value != 30 ||
        FAILED(IScrollViewer_ScrollToVerticalOffset(scroll, 500)) ||
        FAILED(IScrollViewer_get_VerticalOffset(scroll, &value)) || value != 80 || handler.calls != 2) return 7;
    WindowsCreateString(L"Windows.Foundation.PropertyValue",32,&name);
    if (FAILED(RoGetActivationFactory(name,&IID_IPropertyValueStatics,(void **)&statics))) return 9;
    WindowsDeleteString(name);
    if (FAILED(IPropertyValueStatics_CreateDouble(statics,10,&offset)) ||
        FAILED(IScrollViewer2_ChangeView(scroll2,NULL,offset,NULL,&changed)) || !changed || handler.calls != 3 ||
        FAILED(IScrollViewer_get_VerticalOffset(scroll,&value)) || value != 10) return 10;
    IInspectable_Release(offset); IPropertyValueStatics_Release(statics);
    if (FAILED(IScrollViewer_remove_ViewChanged(scroll,token)) || handler.ref != 1 ||
        FAILED(IScrollViewer_ScrollToVerticalOffset(scroll,20)) || handler.calls != 3) return 11;
    if (FAILED(IFrameworkElement_put_Height(framework,10)) || FAILED(draw(viewer,dc,&bounds)) ||
        FAILED(IScrollViewer_get_VerticalOffset(scroll,&value)) || value != 0 ||
        FAILED(IScrollViewer_get_ScrollableHeight(scroll,&value)) || value != 0) return 12;
    SelectObject(dc, previous); DeleteObject(bitmap); DeleteDC(dc);
    IFrameworkElement_Release(framework); IInspectable_Release(child); IContentControl_Release(content);
    IScrollViewer2_Release(scroll2); IScrollViewer_Release(scroll); IInspectable_Release(viewer); RoUninitialize();
    return 0;
}
