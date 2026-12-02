/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Foundation
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.foundation.h>
#include <windows.storage.streams.h>
#include "wine/test.h"
static const GUID iid_socket={0xf877396f,0x99b1,0x4e18,{0xbc,0x08,0x85,0x0c,0x9a,0xdf,0x15,0x6e}};
struct socket;struct socket_vtbl {IInspectableVtbl base;HRESULT(WINAPI *output)(struct socket *,void **);HRESULT(WINAPI *connect)(struct socket *,IUriRuntimeClass *,IAsyncAction **);};
struct socket{const struct socket_vtbl *lpVtbl;};
START_TEST(message_websocket)
{
 HRESULT(WINAPI *get_factory)(HSTRING,void **);HMODULE module;IActivationFactory *factory=NULL,*uri_factory_base;IInspectable *object;struct socket *socket;IOutputStream *output=NULL;IAsyncAction *action;IAsyncInfo *info;IUriRuntimeClassFactory *uri_factory;IUriRuntimeClass *uri;HSTRING name;HRESULT hr,error;AsyncStatus status=Started;int i;
 RoInitialize(RO_INIT_MULTITHREADED);
 module=LoadLibraryW(L"windows.networking.dll");ok(module!=NULL,"Load socket module\n");if(!module)return;
 get_factory=(void *)GetProcAddress(module,"DllGetActivationFactory");
 WindowsCreateString(L"Windows.Networking.Sockets.MessageWebSocket",wcslen(L"Windows.Networking.Sockets.MessageWebSocket"),&name);
 hr=get_factory(name,(void **)&factory);WindowsDeleteString(name);ok(hr==S_OK&&factory,"MessageWebSocket activation factory: %#lx\n",hr);if(FAILED(hr))return;
 hr=IActivationFactory_ActivateInstance(factory,&object);ok(hr==S_OK,"Activate socket: %#lx\n",hr);if(FAILED(hr))return;
 hr=IInspectable_QueryInterface(object,&iid_socket,(void **)&socket);ok(hr==S_OK,"WebSocket interface: %#lx\n",hr);if(FAILED(hr))return;
 hr=socket->lpVtbl->output(socket,(void **)&output);ok(hr==S_OK&&output,"Socket output stream: %#lx\n",hr);
 if(SUCCEEDED(hr)) {
     IAsyncOperationWithProgress_UINT32_UINT32 *write=(void *)0xdeadbeef;
     hr=IOutputStream_WriteAsync(output,NULL,&write);ok(hr==E_INVALIDARG&&!write,"Disconnected null write: %#lx\n",hr);
     IOutputStream_Release(output);
 }
 WindowsCreateString(L"Windows.Foundation.Uri",wcslen(L"Windows.Foundation.Uri"),&name);RoGetActivationFactory(name,&IID_IActivationFactory,(void **)&uri_factory_base);WindowsDeleteString(name);
 IActivationFactory_QueryInterface(uri_factory_base,&IID_IUriRuntimeClassFactory,(void **)&uri_factory);
 WindowsCreateString(L"wss://example.invalid/",wcslen(L"wss://example.invalid/"),&name);IUriRuntimeClassFactory_CreateUri(uri_factory,name,&uri);WindowsDeleteString(name);
 hr=socket->lpVtbl->connect(socket,uri,&action);ok(hr==S_OK&&action,"ConnectAsync should return an action: %#lx\n",hr);
 if(SUCCEEDED(hr)){
 IAsyncAction_QueryInterface(action,&IID_IAsyncInfo,(void **)&info);
 for(i=0;i<100;i++){IAsyncInfo_get_Status(info,&status);if(status!=Started)break;Sleep(10);}
 ok(status==Error,"Unsupported transport must fail, not claim a connection: %u\n",status);
 IAsyncInfo_get_ErrorCode(info,&error);ok(error==HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED),"Connection error %#lx\n",error);
 hr=IAsyncAction_GetResults(action);ok(hr==error,"GetResults mismatch %#lx\n",hr);
 IAsyncInfo_Release(info);IAsyncAction_Release(action);
 }
 IUriRuntimeClass_Release(uri);IUriRuntimeClassFactory_Release(uri_factory);IActivationFactory_Release(uri_factory_base);
 IInspectable_Release((IInspectable *)socket);IInspectable_Release(object);IActivationFactory_Release(factory);FreeLibrary(module);RoUninitialize();
}
