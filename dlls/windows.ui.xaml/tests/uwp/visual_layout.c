/* Auto-sized Grid columns and FrameworkElement layout notifications. */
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

struct handler { const struct handler_vtbl *vtbl; LONG refs; unsigned int calls; };
struct handler_vtbl { HRESULT (WINAPI *query)(struct handler *,REFIID,void **); ULONG (WINAPI *addref)(struct handler *); ULONG (WINAPI *release)(struct handler *); HRESULT (WINAPI *invoke)(struct handler *,IInspectable *,IInspectable *); };
static HRESULT WINAPI handler_query(struct handler *h,REFIID id,void **out) { if (!out) return E_POINTER; *out=h; ++h->refs; return S_OK; }
static ULONG WINAPI handler_addref(struct handler *h) { return ++h->refs; }
static ULONG WINAPI handler_release(struct handler *h) { return --h->refs; }
static HRESULT WINAPI handler_invoke(struct handler *h,IInspectable *sender,IInspectable *args) { if (!sender) return E_POINTER; ++h->calls; return S_OK; }
static const struct handler_vtbl handler_vtbl={handler_query,handler_addref,handler_release,handler_invoke};
static HRESULT activate(const WCHAR *name,IInspectable **out) { HSTRING s; HRESULT hr=WindowsCreateString(name,wcslen(name),&s); if (SUCCEEDED(hr)) hr=RoActivateInstance(s,out); WindowsDeleteString(s); return hr; }

int main(void)
{
    IInspectable *grid_object,*column_object,*text_object,*columns,*children,*ui;
    IGrid *grid; IColumnDefinition *column; IPanel *panel; ITextBlock *text; IFrameworkElement *framework;
    IElementVector *vector; IInspectable *column_vector;
    struct vector_vtbl { IInspectableVtbl base; void *get,*size,*view,*index,*set,*insert,*remove; HRESULT (WINAPI *append)(IInspectable *,IInspectable *); };
    const GUID column_vector_iid={0x6e137874,0xdd39,0x5b4f,{0xa7,0xec,0x2e,0xa6,0x9e,0x4c,0x22,0x29}};
    const GUID ui_iid={0x676d0be9,0xb65c,0x41c6,{0xba,0x40,0x58,0xcf,0x87,0xf2,0x01,0xc1}};
    struct handler handler={&handler_vtbl,1,0}; EventRegistrationToken token;
    __x_ABI_CWine_CXaml_CXamlGridLength length={1,0}; HSTRING label; DOUBLE width; RECT bounds={0,0,240,50};
    HRESULT (__cdecl *draw)(IInspectable *,HDC,const RECT *); HDC dc; HBITMAP bitmap,old;
    HRESULT (WINAPI *get_rounding)(IInspectable *, boolean *), (WINAPI *set_rounding)(IInspectable *, boolean);
    HRESULT (WINAPI *get_render_size)(IInspectable *, Size *); Size render_size;
    boolean rounding;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Grid",&grid_object)) || FAILED(activate(L"Windows.UI.Xaml.Controls.ColumnDefinition",&column_object)) || FAILED(activate(L"Windows.UI.Xaml.Controls.TextBlock",&text_object))) return 2;
    if (FAILED(IInspectable_QueryInterface(grid_object,&IID_IGrid,(void **)&grid)) || FAILED(IInspectable_QueryInterface(grid_object,&IID_IPanel,(void **)&panel)) || FAILED(IInspectable_QueryInterface(column_object,&IID_IColumnDefinition,(void **)&column)) || FAILED(IInspectable_QueryInterface(text_object,&IID_ITextBlock,(void **)&text)) || FAILED(IInspectable_QueryInterface(text_object,&IID_IFrameworkElement,(void **)&framework))) return 3;
    if (FAILED(IColumnDefinition_put_Width(column,length)) || FAILED(IGrid_get_ColumnDefinitions(grid,&columns)) || FAILED(IInspectable_QueryInterface(columns,&column_vector_iid,(void **)&column_vector)) || FAILED(((const struct vector_vtbl *)column_vector->lpVtbl)->append(column_vector,column_object))) return 4;
    WindowsCreateString(L"Standard",8,&label); if (FAILED(ITextBlock_put_Text(text,label))) return 5; WindowsDeleteString(label);
    if (FAILED(IFrameworkElement_put_HorizontalAlignment(framework,0)) || FAILED(IFrameworkElement_add_LayoutUpdated(framework,(IUnknown *)&handler,&token)) || FAILED(IPanel_get_Children(panel,&children)) || FAILED(IInspectable_QueryInterface(children,&IID_IElementVector,(void **)&vector)) || FAILED(IInspectable_QueryInterface(text_object,&ui_iid,(void **)&ui)) || FAILED(IElementVector_Append(vector,ui))) return 6;
    get_rounding = (void *)((void **)ui->lpVtbl)[24]; set_rounding = (void *)((void **)ui->lpVtbl)[25];
    if (FAILED(get_rounding(ui, &rounding)) || !rounding || FAILED(set_rounding(ui, FALSE)) ||
        FAILED(get_rounding(ui, &rounding)) || rounding || FAILED(set_rounding(ui, TRUE))) return 10;
    draw=(void *)GetProcAddress(GetModuleHandleW(L"windows.ui.xaml.dll"),"__wine_xaml_draw_element"); dc=CreateCompatibleDC(NULL); bitmap=CreateBitmap(240,50,1,32,NULL); if (!draw || !dc || !bitmap) return 7; old=SelectObject(dc,bitmap);
    if (FAILED(draw(grid_object,dc,&bounds)) || FAILED(IColumnDefinition_get_ActualWidth(column,&width)) || width <= 0 || handler.calls != 1 || FAILED(IFrameworkElement_get_ActualWidth(framework,&width)) || width <= 0) return 8;
    get_render_size = (void *)((void **)ui->lpVtbl)[23];
    if (FAILED(get_render_size(ui, &render_size)) || render_size.Width != width || render_size.Height <= 0) return 11;
    if (FAILED(IFrameworkElement_remove_LayoutUpdated(framework,token)) || handler.refs != 1 || FAILED(draw(grid_object,dc,&bounds)) || handler.calls != 1) return 9;
    SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc); IInspectable_Release(ui); IElementVector_Release(vector); IInspectable_Release(children); IInspectable_Release(column_vector); IInspectable_Release(columns); IFrameworkElement_Release(framework); ITextBlock_Release(text); IColumnDefinition_Release(column); IPanel_Release(panel); IGrid_Release(grid); IInspectable_Release(text_object); IInspectable_Release(column_object); IInspectable_Release(grid_object); RoUninitialize(); return 0;
}
