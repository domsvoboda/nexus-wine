/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "private.h"

struct factory
{
    IActivationFactory activation;
    IGameSaveProviderStatics statics;
    LONG ref;
};
static const WCHAR class_name[] = L"Windows.Gaming.XboxLive.Storage.GameSaveProvider";
static struct factory factory;
HRESULT save_provider_create_async(IUser *, HSTRING, BOOL, IAsyncOperation_GameSaveProviderGetResult **);
static HRESULT WINAPI activation_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
        IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IActivationFactory)) *out=&factory.activation;
    else if (IsEqualGUID(iid,&IID_IGameSaveProviderStatics)) *out=&factory.statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(&factory.activation); return S_OK;
}
static ULONG WINAPI activation_addref(IActivationFactory *iface) { return InterlockedIncrement(&factory.ref); }
static ULONG WINAPI activation_release(IActivationFactory *iface) { return InterlockedDecrement(&factory.ref); }
static HRESULT WINAPI activation_iids(IActivationFactory *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count=0; *out=NULL;
    if (!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=IID_IGameSaveProviderStatics; *count=1; return S_OK;
}
static HRESULT WINAPI activation_name(IActivationFactory *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsCreateString(class_name,ARRAY_SIZE(class_name)-1,out); }
static HRESULT WINAPI activation_trust(IActivationFactory *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI activation_create(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out=NULL; return E_ILLEGAL_METHOD_CALL; }
static const IActivationFactoryVtbl activation_vtbl={activation_query,activation_addref,activation_release,
    activation_iids,activation_name,activation_trust,activation_create};
static HRESULT WINAPI statics_query(IGameSaveProviderStatics *iface, REFIID iid, void **out)
{ return activation_query(&factory.activation,iid,out); }
static ULONG WINAPI statics_addref(IGameSaveProviderStatics *iface) { return activation_addref(&factory.activation); }
static ULONG WINAPI statics_release(IGameSaveProviderStatics *iface) { return activation_release(&factory.activation); }
static HRESULT WINAPI statics_iids(IGameSaveProviderStatics *iface, ULONG *count, IID **out)
{ return activation_iids(&factory.activation,count,out); }
static HRESULT WINAPI statics_name(IGameSaveProviderStatics *iface, HSTRING *out)
{ return activation_name(&factory.activation,out); }
static HRESULT WINAPI statics_trust(IGameSaveProviderStatics *iface, TrustLevel *out)
{ return activation_trust(&factory.activation,out); }
static HRESULT WINAPI statics_get(IGameSaveProviderStatics *iface, IUser *user, HSTRING scid,
                                 IAsyncOperation_GameSaveProviderGetResult **out)
{ return save_provider_create_async(user,scid,FALSE,out); }
static HRESULT WINAPI statics_sync(IGameSaveProviderStatics *iface, IUser *user, HSTRING scid,
                                  IAsyncOperation_GameSaveProviderGetResult **out)
{ return save_provider_create_async(user,scid,TRUE,out); }
static const IGameSaveProviderStaticsVtbl statics_vtbl={statics_query,statics_addref,statics_release,
    statics_iids,statics_name,statics_trust,statics_get,statics_sync};
static struct factory factory={{&activation_vtbl},{&statics_vtbl},1};
HRESULT WINAPI DllGetActivationFactory(HSTRING name, IActivationFactory **out)
{
    if (!out) return E_POINTER;
    *out=NULL;
    if (wcscmp(WindowsGetStringRawBuffer(name,NULL),class_name)) return CLASS_E_CLASSNOTAVAILABLE;
    *out=&factory.activation; IActivationFactory_AddRef(*out); return S_OK;
}
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }
