/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Native regression: CoreApplication startup subscription and delegate lifetime. */
#define COBJMACROS
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <stdio.h>
static const GUID iid_unhandled = {0xf0e24ab0,0xdd09,0x42e1,{0xb0,0xbc,0xe0,0xe1,0x31,0xf7,0x8d,0x7e}};
typedef struct EventSource EventSource;
typedef struct { void *query, *addref, *release, *getiids, *classname, *trust;
 HRESULT (WINAPI *add)(EventSource *, IUnknown *, INT64 *);
 HRESULT (WINAPI *remove)(EventSource *, INT64);
} EventSourceVtbl;
struct EventSource { const EventSourceVtbl *lpVtbl; };
static LONG refs=1;
static HRESULT WINAPI query(IUnknown *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out=iface; IUnknown_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IUnknown *iface) { return InterlockedIncrement(&refs); }
static ULONG WINAPI release(IUnknown *iface) { return InterlockedDecrement(&refs); }
static IUnknownVtbl delegate_vtbl={query,addref,release};
static IUnknown delegate={&delegate_vtbl};
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s (hr=%08lx refs=%ld)\n",__LINE__,#c,hr,refs); return 1; } } while(0)
int main(void) {
 HSTRING name; EventSource *events=NULL; IUnknown *identity=NULL,*again=NULL; INT64 a=0,b=0; HRESULT hr;
 const WCHAR cls[]=L"Windows.ApplicationModel.Core.CoreApplication";
 hr=RoInitialize(RO_INIT_MULTITHREADED); CHECK(SUCCEEDED(hr));
 hr=WindowsCreateString(cls,ARRAYSIZE(cls)-1,&name); CHECK(SUCCEEDED(hr));
 hr=RoGetActivationFactory(name,&iid_unhandled,(void**)&events); WindowsDeleteString(name); CHECK(hr==S_OK && events);
 hr=IUnknown_QueryInterface((IUnknown*)events,&IID_IUnknown,(void**)&identity); CHECK(hr==S_OK);
 hr=IUnknown_QueryInterface(identity,&iid_unhandled,(void**)&again); CHECK(hr==S_OK && again==(IUnknown*)events); IUnknown_Release(again); IUnknown_Release(identity);
 hr=events->lpVtbl->add(events,NULL,&a); CHECK(hr==E_POINTER && refs==1);
 hr=events->lpVtbl->add(events,&delegate,NULL); CHECK(hr==E_POINTER && refs==1);
 hr=events->lpVtbl->add(events,&delegate,&a); CHECK(hr==S_OK && refs==2 && a);
 hr=events->lpVtbl->add(events,&delegate,&b); CHECK(hr==S_OK && refs==3 && b && b!=a);
 hr=events->lpVtbl->remove(events,a); CHECK(hr==S_OK && refs==2);
 hr=events->lpVtbl->remove(events,a); CHECK(hr==S_OK && refs==2);
 hr=events->lpVtbl->remove(events,b); CHECK(hr==S_OK && refs==1);
 IUnknown_Release((IUnknown*)events); RoUninitialize(); puts("PASS CoreApplication unhandled-error subscriptions"); return 0;
}
