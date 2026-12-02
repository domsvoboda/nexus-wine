/* Local DNS hostname snapshot. LGPL-2.1-or-later. */
#include "private.h"
#include "objbase.h"
#include "roapi.h"
#include <stdlib.h>
#include <wchar.h>

struct host_name { IHostName iface; LONG ref; HSTRING name; };
static struct host_name *impl_from_IHostName(IHostName *iface) { return CONTAINING_RECORD(iface, struct host_name, iface); }
static HRESULT WINAPI host_name_QueryInterface(IHostName *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IHostName)) return E_NOINTERFACE;
    *out = iface; IHostName_AddRef(iface); return S_OK;
}
static ULONG WINAPI host_name_AddRef(IHostName *iface) { return InterlockedIncrement(&impl_from_IHostName(iface)->ref); }
static ULONG WINAPI host_name_Release(IHostName *iface)
{
    struct host_name *host = impl_from_IHostName(iface);
    ULONG ref = InterlockedDecrement(&host->ref);
    if (!ref) { WindowsDeleteString(host->name); free(host); }
    return ref;
}
static HRESULT WINAPI host_name_GetIids(IHostName *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IHostName; *count = 1; return S_OK;
}
static HRESULT WINAPI host_name_GetRuntimeClassName(IHostName *iface, HSTRING *name)
{ static const WCHAR str[] = L"Windows.Networking.HostName"; return WindowsCreateString(str, ARRAY_SIZE(str)-1, name); }
static HRESULT WINAPI host_name_GetTrustLevel(IHostName *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI host_name_get_IPInformation(IHostName *iface, IIPInformation **out)
{ if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI host_name_get_RawName(IHostName *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(impl_from_IHostName(iface)->name, out); }
/* A local DNS name needs no address or display-name normalization. */
static HRESULT WINAPI host_name_get_DisplayName(IHostName *iface, HSTRING *out)
{
    return host_name_get_RawName(iface, out);
}
static HRESULT WINAPI host_name_get_CanonicalName(IHostName *iface, HSTRING *out)
{
    return host_name_get_RawName(iface, out);
}
static HRESULT WINAPI host_name_get_Type(IHostName *iface, HostNameType *out)
{ if (!out) return E_POINTER; *out = HostNameType_DomainName; return S_OK; }
static HRESULT WINAPI host_name_IsEqual(IHostName *iface, IHostName *other, boolean *out)
{
    HSTRING name; HRESULT hr;
    if (!other || !out) return E_POINTER;
    if (FAILED(hr = IHostName_get_CanonicalName(other, &name))) return hr;
    *out = !wcsicmp(WindowsGetStringRawBuffer(impl_from_IHostName(iface)->name, NULL), WindowsGetStringRawBuffer(name, NULL));
    WindowsDeleteString(name); return S_OK;
}
static const IHostNameVtbl host_name_vtbl =
{
    host_name_QueryInterface,
    host_name_AddRef,
    host_name_Release,
    host_name_GetIids,
    host_name_GetRuntimeClassName,
    host_name_GetTrustLevel,
    host_name_get_IPInformation,
    host_name_get_RawName,
    host_name_get_DisplayName,
    host_name_get_CanonicalName,
    host_name_get_Type,
    host_name_IsEqual,
};

struct host_names { IVectorView_HostName view; IIterable_HostName iterable; LONG ref; IHostName *host; };
struct host_iterator { IIterator_HostName iface; LONG ref; struct host_names *names; UINT32 index; };
static struct host_names *impl_from_IVectorView_HostName(IVectorView_HostName *iface) { return CONTAINING_RECORD(iface, struct host_names, view); }
static HRESULT WINAPI host_names_QueryInterface(IVectorView_HostName *iface, REFIID iid, void **out)
{
    struct host_names *names = impl_from_IVectorView_HostName(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_HostName)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_HostName)) *out = &names->iterable;
    else return E_NOINTERFACE;
    IVectorView_HostName_AddRef(iface); return S_OK;
}
static ULONG WINAPI host_names_AddRef(IVectorView_HostName *iface) { return InterlockedIncrement(&impl_from_IVectorView_HostName(iface)->ref); }
static ULONG WINAPI host_names_Release(IVectorView_HostName *iface)
{
    struct host_names *names = impl_from_IVectorView_HostName(iface); ULONG ref = InterlockedDecrement(&names->ref);
    if (!ref) { if (names->host) IHostName_Release(names->host); free(names); } return ref;
}
static HRESULT WINAPI host_names_GetIids(IVectorView_HostName *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count=0; if (!(*iids=CoTaskMemAlloc(2*sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0]=IID_IVectorView_HostName; (*iids)[1]=IID_IIterable_HostName; *count=2; return S_OK;
}
static HRESULT WINAPI host_names_GetRuntimeClassName(IVectorView_HostName *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI host_names_GetTrustLevel(IVectorView_HostName *iface, TrustLevel *level) { if (!level) return E_POINTER; *level=BaseTrust; return S_OK; }
static HRESULT WINAPI host_names_GetAt(IVectorView_HostName *iface, UINT32 index, IHostName **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (index || !impl_from_IVectorView_HostName(iface)->host) return E_BOUNDS;
    *out=impl_from_IVectorView_HostName(iface)->host; IHostName_AddRef(*out); return S_OK;
}
static HRESULT WINAPI host_names_get_Size(IVectorView_HostName *iface, UINT32 *out) { if (!out) return E_POINTER; *out=!!impl_from_IVectorView_HostName(iface)->host; return S_OK; }
static HRESULT WINAPI host_names_IndexOf(IVectorView_HostName *iface, IHostName *value, UINT32 *index, boolean *found)
{ if (!index || !found) return E_POINTER; *index=0; *found=value && value==impl_from_IVectorView_HostName(iface)->host; return S_OK; }
static HRESULT WINAPI host_names_GetMany(IVectorView_HostName *iface, UINT32 start, UINT32 count, IHostName **out, UINT32 *actual)
{
    UINT32 size=!!impl_from_IVectorView_HostName(iface)->host;
    if (!actual || (count && !out)) return E_POINTER;
    *actual=0; if (start>size) return E_BOUNDS;
    if (start<size && count) { host_names_GetAt(iface,start,out); *actual=1; } return S_OK;
}
static const IVectorView_HostNameVtbl host_names_vtbl =
{
    host_names_QueryInterface,
    host_names_AddRef,
    host_names_Release,
    host_names_GetIids,
    host_names_GetRuntimeClassName,
    host_names_GetTrustLevel,
    host_names_GetAt,
    host_names_get_Size,
    host_names_IndexOf,
    host_names_GetMany,
};
static struct host_iterator *impl_from_IIterator_HostName(IIterator_HostName *iface) { return CONTAINING_RECORD(iface,struct host_iterator,iface); }
static HRESULT WINAPI host_iterator_QueryInterface(IIterator_HostName *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) && !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&IID_IIterator_HostName)) return E_NOINTERFACE;
    *out=iface; IIterator_HostName_AddRef(iface); return S_OK;
}
static ULONG WINAPI host_iterator_AddRef(IIterator_HostName *iface) { return InterlockedIncrement(&impl_from_IIterator_HostName(iface)->ref); }
static ULONG WINAPI host_iterator_Release(IIterator_HostName *iface)
{ struct host_iterator *iter=impl_from_IIterator_HostName(iface); ULONG ref=InterlockedDecrement(&iter->ref); if (!ref) {host_names_Release(&iter->names->view); free(iter);} return ref; }
static HRESULT WINAPI host_iterator_GetIids(IIterator_HostName *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count=0; if (!(*iids=CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY; **iids=IID_IIterator_HostName; *count=1; return S_OK; }
static HRESULT WINAPI host_iterator_GetRuntimeClassName(IIterator_HostName *iface,HSTRING *name) {return E_NOTIMPL;}
static HRESULT WINAPI host_iterator_GetTrustLevel(IIterator_HostName *iface,TrustLevel *level) {if (!level) return E_POINTER; *level=BaseTrust; return S_OK;}
static HRESULT WINAPI host_iterator_get_Current(IIterator_HostName *iface,IHostName **out) {struct host_iterator *iter=impl_from_IIterator_HostName(iface); return host_names_GetAt(&iter->names->view,iter->index,out);}
static HRESULT WINAPI host_iterator_get_HasCurrent(IIterator_HostName *iface,boolean *out) {struct host_iterator *iter=impl_from_IIterator_HostName(iface); if (!out) return E_POINTER; *out=!iter->index && !!iter->names->host; return S_OK;}
static HRESULT WINAPI host_iterator_MoveNext(IIterator_HostName *iface,boolean *out) {if (!out) return E_POINTER; impl_from_IIterator_HostName(iface)->index=1; *out=FALSE; return S_OK;}
static HRESULT WINAPI host_iterator_GetMany(IIterator_HostName *iface,UINT32 count,IHostName **out,UINT32 *actual) {struct host_iterator *iter=impl_from_IIterator_HostName(iface); HRESULT hr=host_names_GetMany(&iter->names->view,iter->index,count,out,actual); if (SUCCEEDED(hr)) iter->index+=*actual; return hr;}
static const IIterator_HostNameVtbl host_iterator_vtbl =
{
    host_iterator_QueryInterface,
    host_iterator_AddRef,
    host_iterator_Release,
    host_iterator_GetIids,
    host_iterator_GetRuntimeClassName,
    host_iterator_GetTrustLevel,
    host_iterator_get_Current,
    host_iterator_get_HasCurrent,
    host_iterator_MoveNext,
    host_iterator_GetMany,
};
static struct host_names *impl_from_IIterable_HostName(IIterable_HostName *iface) {return CONTAINING_RECORD(iface,struct host_names,iterable);}
static HRESULT WINAPI host_iterable_QueryInterface(IIterable_HostName *iface,REFIID iid,void **out) {return host_names_QueryInterface(&impl_from_IIterable_HostName(iface)->view,iid,out);}
static ULONG WINAPI host_iterable_AddRef(IIterable_HostName *iface) {return host_names_AddRef(&impl_from_IIterable_HostName(iface)->view);}
static ULONG WINAPI host_iterable_Release(IIterable_HostName *iface) {return host_names_Release(&impl_from_IIterable_HostName(iface)->view);}
static HRESULT WINAPI host_iterable_GetIids(IIterable_HostName *iface,ULONG *count,IID **iids) {return host_names_GetIids(&impl_from_IIterable_HostName(iface)->view,count,iids);}
static HRESULT WINAPI host_iterable_GetRuntimeClassName(IIterable_HostName *iface,HSTRING *name) {return host_names_GetRuntimeClassName(&impl_from_IIterable_HostName(iface)->view,name);}
static HRESULT WINAPI host_iterable_GetTrustLevel(IIterable_HostName *iface,TrustLevel *level) {return host_names_GetTrustLevel(&impl_from_IIterable_HostName(iface)->view,level);}
static HRESULT WINAPI host_iterable_First(IIterable_HostName *iface,IIterator_HostName **out)
{
    struct host_iterator *iter;
    if (!out) return E_POINTER; *out=NULL;
    if (!(iter=calloc(1,sizeof(*iter)))) return E_OUTOFMEMORY;
    iter->iface.lpVtbl=&host_iterator_vtbl; iter->ref=1; iter->names=impl_from_IIterable_HostName(iface); host_names_AddRef(&iter->names->view); *out=&iter->iface; return S_OK;
}
static const IIterable_HostNameVtbl host_iterable_vtbl =
{
    host_iterable_QueryInterface,
    host_iterable_AddRef,
    host_iterable_Release,
    host_iterable_GetIids,
    host_iterable_GetRuntimeClassName,
    host_iterable_GetTrustLevel,
    host_iterable_First,
};
HRESULT local_host_names_create(IVectorView_HostName **out)
{
    WCHAR name[256]; DWORD count=ARRAY_SIZE(name); struct host_names *names; struct host_name *host; HRESULT hr;
    if (!out) return E_POINTER; *out=NULL;
    if (!GetComputerNameExW(ComputerNameDnsHostname,name,&count)) return HRESULT_FROM_WIN32(GetLastError());
    if (!(host=calloc(1,sizeof(*host)))) return E_OUTOFMEMORY;
    host->iface.lpVtbl=&host_name_vtbl; host->ref=1;
    if (FAILED(hr=WindowsCreateString(name,count,&host->name))) {free(host); return hr;}
    if (!(names=calloc(1,sizeof(*names)))) {host_name_Release(&host->iface); return E_OUTOFMEMORY;}
    names->view.lpVtbl=&host_names_vtbl; names->iterable.lpVtbl=&host_iterable_vtbl; names->ref=1; names->host=&host->iface; *out=&names->view; return S_OK;
}
