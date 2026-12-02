/* Separate automatic Grid rows use their own children's natural heights. */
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
{ HSTRING text; HRESULT hr=WindowsCreateString(name,lstrlenW(name),&text); if (SUCCEEDED(hr)) hr=RoActivateInstance(text,out); WindowsDeleteString(text); return hr; }
int main(void)
{
    const GUID ui_iid={0x676d0be9,0xb65c,0x41c6,{0xba,0x40,0x58,0xcf,0x87,0xf2,0x01,0xc1}};
    const GUID vector_iid={0x62225981,0x7a0d,0x5d38,{0x80,0x88,0x7c,0x6b,0xb6,0xd9,0x59,0xbe}};
    struct vector_vtbl { IInspectableVtbl base; void *get,*size,*view,*index,*set,*insert,*remove; HRESULT (WINAPI *append)(IInspectable *,IInspectable *); };
    IInspectable *object,*rows,*row_object[2],*row_vector,*child[2],*ui,*children;
    IGrid *grid; IRowDefinition *row[2]; IPanel *panel; IElementVector *vector; IFrameworkElement *element;
    __x_ABI_CWine_CXaml_CXamlGridLength automatic={1,0}; DOUBLE height; UINT32 i;
    HRESULT (__cdecl *draw)(IInspectable *,HDC,const RECT *); HDC dc; HBITMAP bitmap,previous; RECT bounds={0,0,100,100};
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Grid",&object)) || FAILED(IInspectable_QueryInterface(object,&IID_IGrid,(void **)&grid)) ||
        FAILED(IInspectable_QueryInterface(object,&IID_IPanel,(void **)&panel)) || FAILED(IGrid_get_RowDefinitions(grid,&rows))) return 2;
    if (FAILED(IInspectable_QueryInterface(rows,&vector_iid,(void **)&row_vector))) return 3;
    if (FAILED(IPanel_get_Children(panel,&children)) || FAILED(IInspectable_QueryInterface(children,&IID_IElementVector,(void **)&vector))) return 5;
    for (i=0;i<2;++i)
    {
        if (FAILED(activate(L"Windows.UI.Xaml.Controls.RowDefinition",&row_object[i])) || FAILED(IInspectable_QueryInterface(row_object[i],&IID_IRowDefinition,(void **)&row[i])) ||
            FAILED(IRowDefinition_put_Height(row[i],automatic)) || FAILED(((const struct vector_vtbl *)row_vector->lpVtbl)->append(row_vector,row_object[i]))) return 6;
        child[i] = NULL;
        if (!i)
        {
            if (FAILED(activate(L"Windows.UI.Xaml.Controls.Border",&child[i])) || FAILED(IInspectable_QueryInterface(child[i],&IID_IFrameworkElement,(void **)&element)) ||
                FAILED(IFrameworkElement_put_Height(element,10)) || FAILED(IInspectable_QueryInterface(child[i],&ui_iid,(void **)&ui)) ||
                FAILED(IElementVector_Append(vector,ui))) return 6;
            IInspectable_Release(ui); IFrameworkElement_Release(element);
        }
    }
    draw=(void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"),"__wine_xaml_draw_element"); dc=CreateCompatibleDC(NULL); bitmap=CreateBitmap(100,100,1,32,NULL);
    if (!draw || !dc || !bitmap) return 7; previous=SelectObject(dc,bitmap);
    if (FAILED(draw(object,dc,&bounds)) || FAILED(IRowDefinition_get_ActualHeight(row[0],&height)) || height!=10 ||
        FAILED(IRowDefinition_get_ActualHeight(row[1],&height)) || height!=0) return 8;
    SelectObject(dc,previous); DeleteObject(bitmap); DeleteDC(dc);
    for (i=0;i<2;++i) { IRowDefinition_Release(row[i]); IInspectable_Release(row_object[i]); if (child[i]) IInspectable_Release(child[i]); }
    IElementVector_Release(vector); IInspectable_Release(children); IInspectable_Release(row_vector); IInspectable_Release(rows);
    IPanel_Release(panel); IGrid_Release(grid); IInspectable_Release(object); RoUninitialize(); return 0;
}
