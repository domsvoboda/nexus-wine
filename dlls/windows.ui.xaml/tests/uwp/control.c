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
#include <stdio.h>
#include <limits.h>
int main(void) {
 HSTRING name=NULL; IInspectable *button=NULL; IControl *control=NULL; IControl3 *control3=NULL; IUnknown *a=NULL,*b=NULL; INT32 v=-1; boolean focus; HRESULT hr; __x_ABI_CWine_CXaml_CXamlThickness padding={3,4,5,6},actual;
 RoInitialize(RO_INIT_MULTITHREADED); WindowsCreateString(L"Windows.UI.Xaml.Controls.Button",31,&name); hr=RoActivateInstance(name,&button); WindowsDeleteString(name); if(FAILED(hr)) return 1;
 hr=IInspectable_QueryInterface(button,&IID_IControl,(void **)&control); if(FAILED(hr)) return 2;
 IInspectable_QueryInterface(button,&IID_IUnknown,(void **)&a); IControl_QueryInterface(control,&IID_IUnknown,(void **)&b); if(a!=b) return 3; IUnknown_Release(a); IUnknown_Release(b);
 if(FAILED(IControl_get_HorizontalContentAlignment(control,&v)) || v!=1) return 4;
 if(FAILED(IControl_put_HorizontalContentAlignment(control,2)) || FAILED(IControl_get_HorizontalContentAlignment(control,&v)) || v!=2) return 5;
 if(FAILED(IControl_put_VerticalContentAlignment(control,3)) || FAILED(IControl_get_VerticalContentAlignment(control,&v)) || v!=3) return 6;
 if(IControl_put_HorizontalContentAlignment(control,4)!=E_INVALIDARG) return 7;
 if(FAILED(IControl_put_Padding(control,padding)) || FAILED(IControl_get_Padding(control,&actual)) || actual.left!=3 || actual.top!=4 || actual.right!=5 || actual.bottom!=6) return 8;
 if(FAILED(IControl_get_TabIndex(control,&v)) || v!=INT_MAX || FAILED(IControl_put_TabIndex(control,7)) || FAILED(IControl_get_TabIndex(control,&v)) || v!=7) return 9;
 if(FAILED(IInspectable_QueryInterface(button,&IID_IControl3,(void **)&control3)) || FAILED(IControl3_get_UseSystemFocusVisuals(control3,&focus)) || focus || FAILED(IControl3_put_UseSystemFocusVisuals(control3,TRUE)) || FAILED(IControl3_get_UseSystemFocusVisuals(control3,&focus)) || !focus) return 10;
 IControl3_Release(control3);
 IControl_Release(control); IInspectable_Release(button); RoUninitialize(); puts("Button Control identity, alignment, padding and tab index passed"); return 0;
}
