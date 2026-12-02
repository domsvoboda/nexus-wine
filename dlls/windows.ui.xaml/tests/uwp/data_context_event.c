/* FrameworkElement notifies registered handlers when its DataContext changes. */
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
struct handler { const struct handler_vtbl *vtbl; LONG refs; unsigned int calls; IInspectable *expected; };
struct handler_vtbl { HRESULT (WINAPI *query)(struct handler *,REFIID,void **); ULONG (WINAPI *addref)(struct handler *); ULONG (WINAPI *release)(struct handler *); HRESULT (WINAPI *invoke)(struct handler *,IInspectable *,IDataContextChangedEventArgs *); };
static HRESULT WINAPI query(struct handler *h,REFIID iid,void **out) { if (!out) return E_POINTER; *out=h; ++h->refs; return S_OK; }
static ULONG WINAPI addref(struct handler *h) { return ++h->refs; }
static ULONG WINAPI release(struct handler *h) { return --h->refs; }
static HRESULT WINAPI invoke(struct handler *h,IInspectable *sender,IDataContextChangedEventArgs *args)
{ IInspectable *value=NULL; HRESULT hr=IDataContextChangedEventArgs_get_NewValue(args,&value); if (FAILED(hr) || !sender || value!=h->expected) hr=E_FAIL; else ++h->calls; if(value) IInspectable_Release(value); return hr; }
static const struct handler_vtbl handler_vtbl={query,addref,release,invoke};
static HRESULT activate(const WCHAR *name,IInspectable **out)
{ HSTRING text; HRESULT hr=WindowsCreateString(name,lstrlenW(name),&text); if (SUCCEEDED(hr)) hr=RoActivateInstance(text,out); WindowsDeleteString(text); return hr; }
int main(void)
{
    IInspectable *grid,*value; IFrameworkElement *framework; IFrameworkElement2 *framework2; EventRegistrationToken token;
    struct handler h={&handler_vtbl,1,0,NULL};
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Grid",&grid)) || FAILED(activate(L"Windows.UI.Xaml.Controls.TextBlock",&value)) ||
        FAILED(IInspectable_QueryInterface(grid,&IID_IFrameworkElement,(void **)&framework)) ||
        FAILED(IInspectable_QueryInterface(grid,&IID_IFrameworkElement2,(void **)&framework2))) return 2;
    h.expected=value;
    if (FAILED(IFrameworkElement2_add_DataContextChanged(framework2,(IUnknown *)&h,&token)) ||
        FAILED(IFrameworkElement_put_DataContext(framework,value)) || h.calls!=1 ||
        FAILED(IFrameworkElement_put_DataContext(framework,value)) || h.calls!=1) return 3;
    if (FAILED(IFrameworkElement2_remove_DataContextChanged(framework2,token)) || h.refs!=1 ||
        FAILED(IFrameworkElement_put_DataContext(framework,NULL)) || h.calls!=1) return 4;
    IFrameworkElement2_Release(framework2); IFrameworkElement_Release(framework); IInspectable_Release(value); IInspectable_Release(grid); RoUninitialize(); return 0;
}
