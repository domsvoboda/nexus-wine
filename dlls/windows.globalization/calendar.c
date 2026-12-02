/* System calendar time for Windows.Globalization.Calendar. */
#include "private.h"
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(globalization);
static const IID calendar_iid={0xca30221d,0x86d9,0x40fb,{0xa2,0x6b,0xd4,0x4e,0xb7,0xcf,0x08,0xea}};
struct calendar { IInspectable iface; LONG ref; INT64 ticks; };
struct calendar_vtable { IInspectableVtbl inspectable; void *methods[98]; };
static struct calendar *impl(IInspectable *iface) { return CONTAINING_RECORD(iface,struct calendar,iface); }
static HRESULT WINAPI cal_query(IInspectable *iface,REFIID iid,void **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&calendar_iid))
    { *out=iface; IInspectable_AddRef(iface); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cal_addref(IInspectable *iface) { return InterlockedIncrement(&impl(iface)->ref); }
static ULONG WINAPI cal_release(IInspectable *iface) { struct calendar *c=impl(iface); ULONG ref=InterlockedDecrement(&c->ref); if (!ref) free(c); return ref; }
static HRESULT WINAPI cal_iids(IInspectable *iface,ULONG *count,IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI cal_name(IInspectable *iface,HSTRING *out) { static const WCHAR name[]=L"Windows.Globalization.Calendar"; return WindowsCreateString(name,ARRAY_SIZE(name)-1,out); }
static HRESULT WINAPI cal_trust(IInspectable *iface,TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI cal_stub(IInspectable *iface) { FIXME("Calendar operation is not implemented.\n"); return E_NOTIMPL; }
static HRESULT WINAPI cal_get_datetime(IInspectable *iface,DateTime *out) { if (!out) return E_POINTER; out->UniversalTime=impl(iface)->ticks; return S_OK; }
static HRESULT WINAPI cal_set_datetime(IInspectable *iface,DateTime value) { impl(iface)->ticks=value.UniversalTime; return S_OK; }
static HRESULT WINAPI cal_set_now(IInspectable *iface) { FILETIME ft; GetSystemTimeAsFileTime(&ft); impl(iface)->ticks=((UINT64)ft.dwHighDateTime<<32)|ft.dwLowDateTime; return S_OK; }
static const struct calendar_vtable cal_vtbl={
    {cal_query,cal_addref,cal_release,cal_iids,cal_name,cal_trust},
    { [0 ... 97]=(void *)cal_stub, [10]=(void *)cal_get_datetime, [11]=(void *)cal_set_datetime, [12]=(void *)cal_set_now }
};
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IActivationFactory) || IsEqualGUID(iid,&IID_IAgileObject))
    { *out=iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface,IInspectable **out)
{
    struct calendar *calendar;
    if (!out) return E_POINTER; *out=NULL;
    if (!(calendar=calloc(1,sizeof(*calendar)))) return E_OUTOFMEMORY;
    calendar->iface.lpVtbl=&cal_vtbl.inspectable; calendar->ref=1; cal_set_now(&calendar->iface); *out=&calendar->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_ref,factory_ref,factory_iids,factory_name,factory_trust,factory_activate};
static IActivationFactory factory={&factory_vtbl};
IActivationFactory *calendar_factory=&factory;
