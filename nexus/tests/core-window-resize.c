/* CoreWindow4 resize ABI, dispatch and delegate lifetime regression.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define COBJMACROS
#include <windows.h>
#include <roapi.h>
#include <stdio.h>
static const GUID iid_window4={0x35caf0d0,0x47f0,0x436c,{0xaf,0x97,0x0d,0xd8,0x8f,0x6f,0x5f,0x02}};
typedef struct Resize Resize;
typedef struct {
 HRESULT (WINAPI *query)(Resize *,REFIID,void **);
 ULONG (WINAPI *addref)(Resize *);
 ULONG (WINAPI *release)(Resize *);
 void *ids,*name,*trust;
 HRESULT (WINAPI *add_started)(Resize *,IUnknown *,INT64 *);
 HRESULT (WINAPI *remove_started)(Resize *,INT64);
 HRESULT (WINAPI *add_completed)(Resize *,IUnknown *,INT64 *);
 HRESULT (WINAPI *remove_completed)(Resize *,INT64);
} ResizeVtbl;
struct Resize {const ResizeVtbl *lpVtbl;};
typedef struct Handler Handler;
typedef struct {HRESULT (WINAPI *query)(Handler *,REFIID,void **);ULONG (WINAPI *addref)(Handler *);ULONG (WINAPI *release)(Handler *);HRESULT (WINAPI *invoke)(Handler *,IUnknown *,IUnknown *);} HandlerVtbl;
struct Handler {const HandlerVtbl *lpVtbl; LONG refs,calls; IUnknown *expected;};
static unsigned int checks,failures;
#define CHECK(c) do {++checks;if(!(c)){++failures;printf("FAIL line %u\n",__LINE__);}}while(0)
static ULONG WINAPI addref(Handler *h){return InterlockedIncrement(&h->refs);}
static ULONG WINAPI release(Handler *h){return InterlockedDecrement(&h->refs);}
static HRESULT WINAPI query(Handler *h,REFIID iid,void **out){*out=h;addref(h);return S_OK;}
static HRESULT WINAPI invoke(Handler *h,IUnknown *sender,IUnknown *args){CHECK(sender==h->expected);CHECK(args==NULL);++h->calls;return S_OK;}
static const HandlerVtbl handler_vtbl={query,addref,release,invoke};
static BOOL CALLBACK find_window(HWND candidate,LPARAM result)
{
 WCHAR name[64];GetClassNameW(candidate,name,64);
 if(!lstrcmpW(name,L"WineUwpCoreWindow")){*(HWND*)result=candidate;return FALSE;}
 return TRUE;
}
int main(void){
 HMODULE module;void (WINAPI *detach)(IUnknown *);HRESULT (WINAPI *create)(IUnknown **);IUnknown *window=NULL,*identity=NULL;Resize *resize=NULL;HRESULT hr;HWND hwnd;RECT rect={0,0,800,600};INT64 a=0,b=0;Handler started={&handler_vtbl,1},completed={&handler_vtbl,1};
 RoInitialize(RO_INIT_SINGLETHREADED);module=LoadLibraryW(L"windows.ui.dll");create=(void*)GetProcAddress(module,"__wine_create_core_window");CHECK(create!=NULL);if(!create)return 1;
 hr=create(&window);CHECK(hr==S_OK);if(FAILED(hr))return 1;
 hr=IUnknown_QueryInterface(window,&iid_window4,(void**)&resize);CHECK(hr==S_OK && resize);if(FAILED(hr)){puts("FAIL missing ICoreWindow4");return 1;}
 hr=resize->lpVtbl->query(resize,&IID_IUnknown,(void**)&identity);CHECK(hr==S_OK && identity==window);IUnknown_Release(identity);
 started.expected=completed.expected=window;
 CHECK(resize->lpVtbl->add_started(resize,NULL,&a)==E_POINTER);
 CHECK(resize->lpVtbl->add_completed(resize,(IUnknown*)&completed,NULL)==E_POINTER);
 CHECK(resize->lpVtbl->add_started(resize,(IUnknown*)&started,&a)==S_OK);
 CHECK(resize->lpVtbl->add_completed(resize,(IUnknown*)&completed,&b)==S_OK);
 CHECK(a && b && a!=b && started.refs==2 && completed.refs==2);
 hwnd=NULL;EnumThreadWindows(GetCurrentThreadId(),find_window,(LPARAM)&hwnd);CHECK(hwnd!=NULL);
 SendMessageW(hwnd,WM_ENTERSIZEMOVE,0,0);
 SendMessageW(hwnd,WM_EXITSIZEMOVE,0,0);CHECK(started.calls==0 && completed.calls==0);
 SendMessageW(hwnd,WM_ENTERSIZEMOVE,0,0);
 SendMessageW(hwnd,WM_SIZING,WMSZ_RIGHT,(LPARAM)&rect);CHECK(started.calls==1 && completed.calls==0);
 SendMessageW(hwnd,WM_SIZING,WMSZ_RIGHT,(LPARAM)&rect);CHECK(started.calls==1);
 SendMessageW(hwnd,WM_EXITSIZEMOVE,0,0);CHECK(started.calls==1 && completed.calls==1);
 CHECK(resize->lpVtbl->remove_started(resize,a)==S_OK && started.refs==1);
 CHECK(resize->lpVtbl->remove_completed(resize,a)==S_OK && completed.refs==2);
 SendMessageW(hwnd,WM_SIZING,WMSZ_RIGHT,(LPARAM)&rect);CHECK(started.calls==1);
 CHECK(resize->lpVtbl->remove_completed(resize,b)==S_OK && completed.refs==1);
 SendMessageW(hwnd,WM_EXITSIZEMOVE,0,0);CHECK(completed.calls==1);
 CHECK(resize->lpVtbl->add_started(resize,(IUnknown*)&started,&a)==S_OK && started.refs==2);
 resize->lpVtbl->release(resize);detach=(void*)GetProcAddress(module,"__wine_detach_core_window");CHECK(detach!=NULL);detach(window);IUnknown_Release(window);CHECK(started.refs==1);
 RoUninitialize();printf("CHECKS %u FAILURES %u\n",checks,failures);return failures!=0;
}
