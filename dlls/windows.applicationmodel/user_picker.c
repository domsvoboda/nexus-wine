/* Windows.System.UserPicker capability for a single-user desktop session.
 * No multi-user picker or controller/account pairing UI is provided.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define WIDL_using_Windows_System
#include "private.h"
struct picker_factory { IActivationFactory activation; IUserPickerStatics statics; LONG ref; };
static struct picker_factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface,struct picker_factory,activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{
    struct picker_factory *factory=from_factory(iface); if (!out) return E_POINTER; *out=NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IActivationFactory)) *out=&factory->activation;
    else if (IsEqualGUID(iid,&IID_IUserPickerStatics)) *out=&factory->statics;
    else return E_NOINTERFACE;
    IUnknown_AddRef((IUnknown *)*out); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out)
{ if (!count || !out) return E_POINTER; *count=0; *out=CoTaskMemAlloc(sizeof(**out)); if (!*out) return E_OUTOFMEMORY; **out=IID_IUserPickerStatics; *count=1; return S_OK; }
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out)
{ const WCHAR name[]=L"Windows.System.UserPicker"; if (!out) return E_POINTER; return WindowsCreateString(name,ARRAY_SIZE(name)-1,out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface,IInspectable **out)
{
    if (!out) return E_POINTER;
    *out=NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_addref,factory_release,factory_iids,factory_name,factory_trust,factory_activate};
DEFINE_IINSPECTABLE_(statics,IUserPickerStatics,struct picker_factory,from_statics,statics,&impl->activation)
static HRESULT WINAPI statics_supported(IUserPickerStatics *iface,boolean *out) { if (!out) return E_POINTER; *out=FALSE; return S_OK; }
static const IUserPickerStaticsVtbl statics_vtbl={statics_QueryInterface,statics_AddRef,statics_Release,statics_GetIids,statics_GetRuntimeClassName,statics_GetTrustLevel,statics_supported};
static struct picker_factory factory={{&factory_vtbl},{&statics_vtbl},1};
IActivationFactory *user_picker_factory=&factory.activation;
