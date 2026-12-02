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
static const GUID iterable_iid = {0xeaf20635,0xa462,0x5397,{0xbe,0xe1,0xf7,0xa0,0x95,0x04,0x65,0x3b}};
struct iterable_vtbl { IInspectableVtbl base; HRESULT (WINAPI *first)(IInspectable *,IInspectable **); };
struct iterator_vtbl { IInspectableVtbl base; HRESULT (WINAPI *current)(IInspectable *,IInspectable **); HRESULT (WINAPI *has)(IInspectable *,boolean *); HRESULT (WINAPI *next)(IInspectable *,boolean *); HRESULT (WINAPI *many)(IInspectable *,UINT32,IInspectable **,UINT32 *); };
static HRESULT activate(const WCHAR *s,IInspectable **out) { HSTRING h; HRESULT hr; WindowsCreateString(s,wcslen(s),&h); hr=RoActivateInstance(h,out); WindowsDeleteString(h); return hr; }
int main(void) {
 IInspectable *root=NULL,*child=NULL,*other=NULL,*first=NULL,*second=NULL,*key=NULL,*found=NULL,*merged=NULL; IResourceDictionary *dict=NULL; IResourceDictionaryVector *vector=NULL; IMap_IInspectable_IInspectable *map=NULL,*root_map=NULL,*child_map=NULL,*other_map=NULL; IPropertyValueStatics *statics=NULL; HSTRING name=NULL; UINT32 size; boolean replaced; HRESULT hr;
 RoInitialize(RO_INIT_MULTITHREADED);
 if(FAILED(activate(L"Windows.UI.Xaml.ResourceDictionary",&root)) || FAILED(activate(L"Windows.UI.Xaml.ResourceDictionary",&child))) return 1;
 if(FAILED(IInspectable_QueryInterface(root,&IID_IResourceDictionary,(void **)&dict))) return 2;
 if(FAILED(IResourceDictionary_get_ThemeDictionaries(dict,&first)) || FAILED(IResourceDictionary_get_ThemeDictionaries(dict,&second)) || first!=second) return 3;
 if(FAILED(IInspectable_QueryInterface(first,&IID_IMap_IInspectable_IInspectable,(void **)&map))) return 4;
 WindowsCreateString(L"Windows.Foundation.PropertyValue",32,&name); hr=RoGetActivationFactory(name,&IID_IPropertyValueStatics,(void **)&statics); WindowsDeleteString(name); if(FAILED(hr)) return 5;
 WindowsCreateString(L"Light",5,&name); hr=IPropertyValueStatics_CreateString(statics,name,&key); WindowsDeleteString(name); if(FAILED(hr)) return 6;
 if(FAILED(IMap_IInspectable_IInspectable_Insert(map,key,child,&replaced)) || replaced) return 7;
 if(FAILED(IMap_IInspectable_IInspectable_get_Size(map,&size)) || size!=1) return 8;
 if(FAILED(IMap_IInspectable_IInspectable_Lookup(map,key,&found)) || found!=child) return 9;
 IInspectable_Release(found); found=NULL;
 {
  IInspectable *default_key=NULL,*resource_key=NULL;
  WindowsCreateString(L"Default",7,&name); hr=IPropertyValueStatics_CreateString(statics,name,&default_key); WindowsDeleteString(name);
  if(FAILED(hr) || FAILED(IMap_IInspectable_IInspectable_Insert(map,default_key,child,&replaced)) ||
     FAILED(IInspectable_QueryInterface(root,&IID_IMap_IInspectable_IInspectable,(void **)&root_map)) ||
     FAILED(IInspectable_QueryInterface(child,&IID_IMap_IInspectable_IInspectable,(void **)&child_map))) return 21;
  WindowsCreateString(L"local-theme-value",17,&name); hr=IPropertyValueStatics_CreateString(statics,name,&resource_key); WindowsDeleteString(name);
  if(FAILED(hr) || FAILED(IMap_IInspectable_IInspectable_Insert(child_map,resource_key,resource_key,&replaced)) ||
     FAILED(IMap_IInspectable_IInspectable_Lookup(root_map,resource_key,&found)) || found!=resource_key) return 22;
  if(FAILED(IMap_IInspectable_IInspectable_Clear(map))) return 23;
  IInspectable_Release(found); found=NULL; IInspectable_Release(resource_key); IInspectable_Release(default_key);
  IMap_IInspectable_IInspectable_Release(root_map); root_map=NULL; IMap_IInspectable_IInspectable_Release(child_map); child_map=NULL;
 }
 if(FAILED(IResourceDictionary_get_MergedDictionaries(dict,&merged)) ||
    FAILED(IInspectable_QueryInterface(merged,&IID_IResourceDictionaryVector,(void **)&vector)) ||
    FAILED(IResourceDictionaryVector_Append(vector,child)) ||
    FAILED(IResourceDictionaryVector_get_Size(vector,&size)) || size!=1 ||
    FAILED(IResourceDictionaryVector_GetAt(vector,0,&found)) || found!=child) return 10;
 IInspectable_Release(found); found=NULL;
 {
  IInspectable *view=NULL,*iterable=NULL,*iterator=NULL;
  boolean has;
  if(FAILED(IResourceDictionaryVector_GetView(vector,&view)) ||
     FAILED(IInspectable_QueryInterface(view,&iterable_iid,(void **)&iterable)) ||
     FAILED(((const struct iterable_vtbl *)iterable->lpVtbl)->first(iterable,&iterator)) ||
     FAILED(((const struct iterator_vtbl *)iterator->lpVtbl)->current(iterator,&found)) || found!=child) return 19;
  IInspectable_Release(found); found=NULL;
  if(FAILED(IResourceDictionaryVector_Append(vector,child)) ||
     ((const struct iterator_vtbl *)iterator->lpVtbl)->has(iterator,&has)!=E_CHANGED_STATE ||
     FAILED(IResourceDictionaryVector_RemoveAtEnd(vector))) return 20;
  IInspectable_Release(iterator); IInspectable_Release(iterable); IInspectable_Release(view);
 }
 {
  IResourceDictionary *child_dict=NULL; IResourceDictionaryVector *child_vector=NULL;
  IInspectable *child_merged=NULL,*missing=NULL; IMap_IInspectable_IInspectable *cycle_map=NULL;
  if(FAILED(IInspectable_QueryInterface(child,&IID_IResourceDictionary,(void **)&child_dict)) ||
     FAILED(IResourceDictionary_get_MergedDictionaries(child_dict,&child_merged)) ||
     FAILED(IInspectable_QueryInterface(child_merged,&IID_IResourceDictionaryVector,(void **)&child_vector)) ||
     FAILED(IResourceDictionaryVector_Append(child_vector,root)) ||
     FAILED(IInspectable_QueryInterface(root,&IID_IMap_IInspectable_IInspectable,(void **)&cycle_map))) return 16;
  WindowsCreateString(L"missing",7,&name); hr=IPropertyValueStatics_CreateString(statics,name,&missing); WindowsDeleteString(name);
  if(FAILED(hr) || IMap_IInspectable_IInspectable_Lookup(cycle_map,missing,&found)!=E_BOUNDS) return 17;
  IInspectable_Release(missing); IMap_IInspectable_IInspectable_Release(cycle_map);
  if(FAILED(IResourceDictionaryVector_Clear(child_vector))) return 18;
  IResourceDictionaryVector_Release(child_vector); IInspectable_Release(child_merged); IResourceDictionary_Release(child_dict);
 }
 if(FAILED(IInspectable_QueryInterface(root,&IID_IMap_IInspectable_IInspectable,(void **)&root_map)) ||
    FAILED(IInspectable_QueryInterface(child,&IID_IMap_IInspectable_IInspectable,(void **)&child_map)) ||
    FAILED(IMap_IInspectable_IInspectable_Insert(child_map,key,key,&replaced)) ||
    FAILED(IMap_IInspectable_IInspectable_Lookup(root_map,key,&found)) || found!=key) return 12;
 IInspectable_Release(found); found=NULL;
 if(FAILED(activate(L"Windows.UI.Xaml.ResourceDictionary",&other)) ||
    FAILED(IInspectable_QueryInterface(other,&IID_IMap_IInspectable_IInspectable,(void **)&other_map)) ||
    FAILED(IMap_IInspectable_IInspectable_Insert(other_map,key,second,&replaced)) ||
    FAILED(IResourceDictionaryVector_Append(vector,other)) ||
    FAILED(IMap_IInspectable_IInspectable_Lookup(root_map,key,&found)) || found!=second) return 14;
 IInspectable_Release(found); found=NULL;
 if(FAILED(IResourceDictionaryVector_RemoveAtEnd(vector))) return 15;
 IMap_IInspectable_IInspectable_Release(other_map); IInspectable_Release(other);
 if(FAILED(IMap_IInspectable_IInspectable_Insert(root_map,key,second,&replaced)) ||
    FAILED(IMap_IInspectable_IInspectable_Lookup(root_map,key,&found)) || found!=second) return 13;
 IInspectable_Release(found); found=NULL;
 IMap_IInspectable_IInspectable_Release(root_map); IMap_IInspectable_IInspectable_Release(child_map);
 if(FAILED(IResourceDictionaryVector_Clear(vector)) || FAILED(IResourceDictionaryVector_get_Size(vector,&size)) || size) return 11;
 IResourceDictionaryVector_Release(vector); IInspectable_Release(merged);
 IInspectable_Release(key); IPropertyValueStatics_Release(statics); IMap_IInspectable_IInspectable_Release(map); IInspectable_Release(second); IInspectable_Release(first); IResourceDictionary_Release(dict); IInspectable_Release(child); IInspectable_Release(root); RoUninitialize(); puts("ResourceDictionary theme map and merged vector passed"); return 0;
}
