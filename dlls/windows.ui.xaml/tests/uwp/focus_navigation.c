/* UIElement5 focus-navigation properties retain their values and identity. */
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
int main(void)
{
    const GUID iid={0x8eed9bc2,0xa58c,0x4453,{0xaf,0x0f,0xa9,0x2e,0xe0,0x6d,0x03,0x17}};
    struct ui5_vtbl { IInspectableVtbl base; void *first[7]; HRESULT (WINAPI *get_xy)(IInspectable *,INT32 *); HRESULT (WINAPI *put_xy)(IInspectable *,INT32); void *middle[10]; HRESULT (WINAPI *get_tab)(IInspectable *,INT32 *); HRESULT (WINAPI *put_tab)(IInspectable *,INT32); };
    IInspectable *grid=NULL,*ui5=NULL; IUnknown *a=NULL,*b=NULL; HSTRING name; INT32 value; HRESULT hr;
    IInspectable *button; IControl *control; boolean focused;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.Grid",29,&name); hr=RoActivateInstance(name,&grid); WindowsDeleteString(name);
    if (FAILED(hr) || FAILED(IInspectable_QueryInterface(grid,&iid,(void **)&ui5)) ||
        FAILED(IInspectable_QueryInterface(grid,&IID_IUnknown,(void **)&a)) || FAILED(IInspectable_QueryInterface(ui5,&IID_IUnknown,(void **)&b)) || a!=b) return 2;
    if (FAILED(((const struct ui5_vtbl *)ui5->lpVtbl)->put_xy(ui5,2)) || FAILED(((const struct ui5_vtbl *)ui5->lpVtbl)->get_xy(ui5,&value)) || value!=2 ||
        FAILED(((const struct ui5_vtbl *)ui5->lpVtbl)->put_tab(ui5,2)) || FAILED(((const struct ui5_vtbl *)ui5->lpVtbl)->get_tab(ui5,&value)) || value!=2) return 3;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.Button",31,&name); hr=RoActivateInstance(name,&button); WindowsDeleteString(name);
    if (FAILED(hr) || FAILED(IInspectable_QueryInterface(button,&IID_IControl,(void **)&control))) return 4;
    focused = TRUE; hr = IControl_Focus(control,3,&focused);
    if (FAILED(hr) || focused || IControl_Focus(control,0,&focused) != E_INVALIDARG) return 5;
    IControl_Release(control); IInspectable_Release(button);
    IUnknown_Release(a); IUnknown_Release(b); IInspectable_Release(ui5); IInspectable_Release(grid); RoUninitialize(); return 0;
}
