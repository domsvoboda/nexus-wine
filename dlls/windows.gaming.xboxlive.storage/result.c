/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

/* The four result classes have the same status/value prefix. The operation
 * result exposes only status; its extra private slot is never queried. */
struct result;
struct result_vtbl
{
    HRESULT (WINAPI *query)(struct result *,REFIID,void **);
    ULONG (WINAPI *addref)(struct result *);
    ULONG (WINAPI *release)(struct result *);
    HRESULT (WINAPI *iids)(struct result *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct result *,HSTRING *);
    HRESULT (WINAPI *trust)(struct result *,TrustLevel *);
    HRESULT (WINAPI *status)(struct result *,GameSaveErrorStatus *);
    HRESULT (WINAPI *value)(struct result *,IInspectable **);
};
struct result {const struct result_vtbl *vtbl;LONG ref;IID iid;const WCHAR *name;GameSaveErrorStatus status;IInspectable *value;};
static HRESULT WINAPI result_query(struct result *object,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(!IsEqualGUID(iid,&IID_IUnknown) && !IsEqualGUID(iid,&IID_IInspectable) &&
       !IsEqualGUID(iid,&IID_IAgileObject) && !IsEqualGUID(iid,&object->iid)) return E_NOINTERFACE;
    *out=object;IInspectable_AddRef((IInspectable *)object);return S_OK;
}
static ULONG WINAPI result_addref(struct result *object) {return InterlockedIncrement(&object->ref);}
static ULONG WINAPI result_release(struct result *object)
{
    ULONG ref=InterlockedDecrement(&object->ref);
    if(!ref) {if(object->value) IInspectable_Release(object->value);free(object);}return ref;
}
static HRESULT WINAPI result_iids(struct result *object,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out=object->iid;*count=1;return S_OK;
}
static HRESULT WINAPI result_name(struct result *object,HSTRING *out)
{if(!out) return E_POINTER;return WindowsCreateString(object->name,wcslen(object->name),out);}
static HRESULT WINAPI result_trust(struct result *object,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI result_status(struct result *object,GameSaveErrorStatus *out)
{if(!out) return E_POINTER;*out=object->status;return S_OK;}
static HRESULT WINAPI result_value(struct result *object,IInspectable **out)
{if(!out) return E_POINTER;*out=object->value;if(*out) IInspectable_AddRef(*out);return S_OK;}
static const struct result_vtbl result_vtbl={result_query,result_addref,result_release,result_iids,result_name,
    result_trust,result_status,result_value};
HRESULT save_result_create(REFIID iid,const WCHAR *name,HRESULT status,IInspectable *value,IInspectable **out)
{
    struct result *object;
    if(!out) return E_POINTER;*out=NULL;
    if(status==E_OUTOFMEMORY) return status;
    if(status==S_OK && !value && !IsEqualGUID(iid,&IID_IGameSaveOperationResult)) return E_UNEXPECTED;
    if(!(object=calloc(1,sizeof(*object)))) return E_OUTOFMEMORY;
    object->vtbl=&result_vtbl;object->ref=1;object->iid=*iid;object->name=name;
    object->status=status==S_OK ? GameSaveErrorStatus_Ok : status==E_ABORT ? GameSaveErrorStatus_Abort :
        status==E_ACCESSDENIED ? GameSaveErrorStatus_NoAccess :
        ((UINT32)status&0xffff0000u)==0x80830000u ? (GameSaveErrorStatus)status : GameSaveErrorStatus_ContainerSyncFailed;
    if(SUCCEEDED(status) && value) {object->value=value;IInspectable_AddRef(value);}
    *out=(IInspectable *)object;return S_OK;
}
