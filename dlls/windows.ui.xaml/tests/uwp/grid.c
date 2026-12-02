#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "weakreference.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include <stdio.h>
static const GUID row_vector = {0x62225981,0x7a0d,0x5d38,{0x80,0x88,0x7c,0x6b,0xb6,0xd9,0x59,0xbe}};
static const GUID iterable_iid = {0xabef522a,0x7378,0x504f,{0x94,0x06,0x97,0xd9,0xf4,0x26,0x43,0xa7}};
struct view_vtbl { IInspectableVtbl base; HRESULT (WINAPI *get)(IInspectable *,UINT32,IInspectable **); HRESULT (WINAPI *size)(IInspectable *,UINT32 *); HRESULT (WINAPI *index)(IInspectable *,IInspectable *,UINT32 *,boolean *); HRESULT (WINAPI *many)(IInspectable *,UINT32,UINT32,IInspectable **,UINT32 *); };
struct iterable_vtbl { IInspectableVtbl base; HRESULT (WINAPI *first)(IInspectable *,IInspectable **); };
struct iterator_vtbl { IInspectableVtbl base; HRESULT (WINAPI *current)(IInspectable *,IInspectable **); HRESULT (WINAPI *has)(IInspectable *,boolean *); HRESULT (WINAPI *next)(IInspectable *,boolean *); HRESULT (WINAPI *many)(IInspectable *,UINT32,IInspectable **,UINT32 *); };
struct vector_vtbl { IInspectableVtbl base; HRESULT (WINAPI *get)(IInspectable *,UINT32,IInspectable **); HRESULT (WINAPI *size)(IInspectable *,UINT32 *); HRESULT (WINAPI *view)(IInspectable *,IInspectable **); HRESULT (WINAPI *index)(IInspectable *,IInspectable *,UINT32 *,boolean *); HRESULT (WINAPI *set)(IInspectable *,UINT32,IInspectable *); HRESULT (WINAPI *insert)(IInspectable *,UINT32,IInspectable *); HRESULT (WINAPI *remove)(IInspectable *,UINT32); HRESULT (WINAPI *append)(IInspectable *,IInspectable *); HRESULT (WINAPI *pop)(IInspectable *); HRESULT (WINAPI *clear)(IInspectable *); HRESULT (WINAPI *many)(IInspectable *,UINT32,UINT32,IInspectable **,UINT32 *); HRESULT (WINAPI *replace)(IInspectable *,UINT32,IInspectable **); };
static HRESULT activate(const WCHAR *s,IInspectable **out) { HSTRING h; HRESULT hr; WindowsCreateString(s,wcslen(s),&h); hr=RoActivateInstance(h,out); WindowsDeleteString(h); return hr; }
int main(void) {
 IInspectable *gridobj=NULL,*rows=NULL,*vec=NULL,*row1=NULL,*row2=NULL,*col=NULL,*out=NULL,*values[2],*view=NULL,*iterable=NULL,*iterator=NULL; IGrid *grid=NULL; const struct vector_vtbl *v; UINT32 count,idx; boolean found; HRESULT hr;
 RoInitialize(RO_INIT_MULTITHREADED);
 if(FAILED(activate(L"Windows.UI.Xaml.Controls.Grid",&gridobj)) || FAILED(IInspectable_QueryInterface(gridobj,&IID_IGrid,(void **)&grid))) return 1;
 if(FAILED(IGrid_get_RowDefinitions(grid,&rows)) || FAILED(IInspectable_QueryInterface(rows,&row_vector,(void **)&vec))) return 2;
 if(FAILED(activate(L"Windows.UI.Xaml.Controls.RowDefinition",&row1)) || FAILED(activate(L"Windows.UI.Xaml.Controls.RowDefinition",&row2)) || FAILED(activate(L"Windows.UI.Xaml.Controls.ColumnDefinition",&col))) return 3;
 {
  const GUID dependency_iid = {0x5c526665,0xf60e,0x4912,{0xaf,0x59,0x5f,0xe0,0x68,0x0f,0x08,0x9d}};
  IWeakReferenceSource *source; IWeakReference *weak; IInspectable *resolved = NULL, *dependency;
  if (FAILED(IInspectable_QueryInterface(row1,&dependency_iid,(void **)&dependency)) ||
      FAILED(IInspectable_QueryInterface(row1,&IID_IWeakReferenceSource,(void **)&source))) return 16;
  if (FAILED(IWeakReferenceSource_GetWeakReference(source,&weak)) ||
      FAILED(IWeakReference_Resolve(weak,&IID_IInspectable,&resolved)) || resolved != row1) return 17;
  IInspectable_Release(resolved); IWeakReference_Release(weak); IWeakReferenceSource_Release(source); IInspectable_Release(dependency);
 }
 v=(const struct vector_vtbl *)vec->lpVtbl;
 if(FAILED(v->append(vec,row1)) || FAILED(v->insert(vec,0,row2)) || v->append(vec,col)!=E_INVALIDARG) return 4;
 if(FAILED(v->size(vec,&count)) || count!=2 || FAILED(v->index(vec,row1,&idx,&found)) || !found || idx!=1) return 5;
 if(FAILED(v->get(vec,0,&out)) || out!=row2) return 6; IInspectable_Release(out);
 values[0]=row1; values[1]=row2; if(FAILED(v->replace(vec,2,values))) return 7;
 if(FAILED(v->many(vec,0,2,values,&count)) || count!=2 || values[0]!=row1 || values[1]!=row2) return 8; IInspectable_Release(values[0]); IInspectable_Release(values[1]);
 if(FAILED(v->view(vec,&view)) || FAILED(((const struct view_vtbl *)view->lpVtbl)->size(view,&count)) || count!=2) return 10;
 if(FAILED(IInspectable_QueryInterface(vec,&iterable_iid,(void **)&iterable)) || FAILED(((const struct iterable_vtbl *)iterable->lpVtbl)->first(iterable,&iterator))) return 11;
 if(FAILED(((const struct iterator_vtbl *)iterator->lpVtbl)->current(iterator,&out)) || out!=row1) return 12; IInspectable_Release(out);
 if(FAILED(((const struct iterator_vtbl *)iterator->lpVtbl)->next(iterator,&found)) || !found) return 13;
 if(FAILED(v->pop(vec)) || ((const struct iterator_vtbl *)iterator->lpVtbl)->has(iterator,&found)!=E_CHANGED_STATE) return 14;
 IInspectable_Release(iterator); IInspectable_Release(iterable); IInspectable_Release(view);
 if(FAILED(v->append(vec,row2))) return 15;
 IGrid_Release(grid); IInspectable_Release(gridobj); IInspectable_Release(rows);
 if(FAILED(v->pop(vec)) || FAILED(v->size(vec,&count)) || count!=1 || FAILED(v->clear(vec)) || v->pop(vec)!=E_BOUNDS) return 9;
 IInspectable_Release(vec); IInspectable_Release(row1); IInspectable_Release(row2); IInspectable_Release(col); RoUninitialize(); puts("Grid definition vector operations and detached lifetime passed"); return 0;
}
