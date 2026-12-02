/* AccessibilityView on the AutomationProperties statics interface. */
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
    const GUID statics_iid={0x3976547f,0x7089,0x4801,{0x8f,0x1d,0xaa,0xb7,0x80,0x90,0xd1,0xa0}};
    struct statics_vtbl { IInspectableVtbl base; void *property; HRESULT (WINAPI *get)(IInspectable *,IInspectable *,INT32 *); HRESULT (WINAPI *set)(IInspectable *,IInspectable *,INT32); };
    IInspectable *grid=NULL,*statics=NULL; HSTRING name; HRESULT hr; INT32 value;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.Grid",29,&name); hr=RoActivateInstance(name,&grid); WindowsDeleteString(name);
    if (FAILED(hr)) return 2;
    WindowsCreateString(L"Windows.UI.Xaml.Automation.AutomationProperties",47,&name); hr=RoGetActivationFactory(name,&statics_iid,(void **)&statics); WindowsDeleteString(name);
    if (FAILED(hr) || FAILED(((const struct statics_vtbl *)statics->lpVtbl)->get(statics,grid,&value)) || value!=1 ||
        FAILED(((const struct statics_vtbl *)statics->lpVtbl)->set(statics,grid,0)) ||
        FAILED(((const struct statics_vtbl *)statics->lpVtbl)->get(statics,grid,&value)) || value!=0 ||
        ((const struct statics_vtbl *)statics->lpVtbl)->set(statics,grid,3)!=E_INVALIDARG) return 3;
    IInspectable_Release(statics); IInspectable_Release(grid); RoUninitialize(); return 0;
}
