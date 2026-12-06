/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Shared typed WinRT async prefix. The negotiated IID and result kind determine
 * the exact GetResults ABI; no unrelated generic interface is exposed. */
#include "private.h"
struct operation;
struct operation_vtbl
{
    HRESULT (WINAPI *query)(struct operation *,REFIID,void **);
    ULONG (WINAPI *addref)(struct operation *);
    ULONG (WINAPI *release)(struct operation *);
    HRESULT (WINAPI *iids)(struct operation *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct operation *,HSTRING *);
    HRESULT (WINAPI *trust)(struct operation *,TrustLevel *);
    HRESULT (WINAPI *put_completed)(struct operation *,IUnknown *);
    HRESULT (WINAPI *get_completed)(struct operation *,IUnknown **);
    HRESULT (WINAPI *results)(struct operation *,void *);
};
struct operation
{
    const struct operation_vtbl *vtbl;
    IAsyncInfo info;
    LONG ref;
    SRWLOCK lock;
    IID iid;
    UINT32 id;
    enum save_value_kind kind;
    AsyncStatus status;
    HRESULT error;
    BOOL closed,assigned,notified;
    IUnknown *handler;
    struct save_value value;
    save_work work;
    void *context;
    void (*destroy)(void *);
};
static void value_clear(enum save_value_kind kind,struct save_value *value)
{if(kind==SAVE_OBJECT && value->object) IInspectable_Release(value->object);memset(value,0,sizeof(*value));}
static ULONG WINAPI operation_addref(struct operation *op) {return InterlockedIncrement(&op->ref);}
static ULONG WINAPI operation_release(struct operation *op)
{
    ULONG ref=InterlockedDecrement(&op->ref);
    if(!ref)
    {
        if(op->handler) IUnknown_Release(op->handler);
        value_clear(op->kind,&op->value);
        if(op->destroy) op->destroy(op->context);
        free(op);
    }
    return ref;
}
static HRESULT WINAPI operation_query(struct operation *op,REFIID iid,void **out)
{
    if(!out) return E_POINTER;*out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
       IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&op->iid)) *out=op;
    else if(IsEqualGUID(iid,&IID_IAsyncInfo)) *out=&op->info;
    else return E_NOINTERFACE;
    operation_addref(op);return S_OK;
}
static HRESULT WINAPI operation_iids(struct operation *op,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(2*sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0]=op->iid;(*out)[1]=IID_IAsyncInfo;*count=2;return S_OK;
}
static HRESULT WINAPI operation_name(struct operation *op,HSTRING *out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI operation_trust(struct operation *op,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
/* The handler and operation receive temporary references under the lock. */
static IUnknown *claim_handler(struct operation *op,AsyncStatus *status)
{
    if(op->closed || op->notified || !op->handler || op->status==Started) return NULL;
    op->notified=TRUE;*status=op->status;
    IUnknown_AddRef(op->handler);operation_addref(op);return op->handler;
}
static void invoke_handler(struct operation *op,IUnknown *handler,AsyncStatus status)
{
    if(!handler) return;
    IAsyncOperationCompletedHandler_IInspectable_Invoke((IAsyncOperationCompletedHandler_IInspectable *)handler,
        (IAsyncOperation_IInspectable *)op,status);
    IUnknown_Release(handler);operation_release(op);
}
static HRESULT WINAPI operation_put_completed(struct operation *op,IUnknown *handler)
{
    IUnknown *notify=NULL;
    AsyncStatus status=Started;
    HRESULT hr=S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;
    else if(op->assigned) hr=E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        op->assigned=TRUE;op->handler=handler;if(handler) IUnknown_AddRef(handler);
        notify=claim_handler(op,&status);
    }
    ReleaseSRWLockExclusive(&op->lock);
    invoke_handler(op,notify,status);return hr;
}
static HRESULT WINAPI operation_get_completed(struct operation *op,IUnknown **out)
{
    HRESULT hr=S_OK;
    if(!out) return E_POINTER;*out=NULL;
    AcquireSRWLockShared(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;
    else if((*out=op->handler)) IUnknown_AddRef(*out);
    ReleaseSRWLockShared(&op->lock);return hr;
}
static HRESULT WINAPI operation_results(struct operation *op,void *out)
{
    HRESULT hr=S_OK;
    if(!out) return E_POINTER;
    if(op->kind==SAVE_UINT32) *(UINT32 *)out=0;
    else if(op->kind==SAVE_INT64) *(INT64 *)out=0;
    else *(IInspectable **)out=NULL;
    AcquireSRWLockShared(&op->lock);
    if(op->closed || op->status==Started) hr=E_ILLEGAL_METHOD_CALL;
    else if(op->status==Canceled) hr=E_ABORT;
    else if(op->status==Error) hr=op->error;
    else if(op->kind==SAVE_UINT32) *(UINT32 *)out=op->value.u32;
    else if(op->kind==SAVE_INT64) *(INT64 *)out=op->value.i64;
    else if((*(IInspectable **)out=op->value.object)) IInspectable_AddRef(op->value.object);
    ReleaseSRWLockShared(&op->lock);return hr;
}
static const struct operation_vtbl operation_vtbl={operation_query,operation_addref,operation_release,
    operation_iids,operation_name,operation_trust,operation_put_completed,operation_get_completed,operation_results};
static struct operation *from_info(IAsyncInfo *iface) {return CONTAINING_RECORD(iface,struct operation,info);}
static HRESULT WINAPI info_query(IAsyncInfo *iface,REFIID iid,void **out) {return operation_query(from_info(iface),iid,out);}
static ULONG WINAPI info_addref(IAsyncInfo *iface) {return operation_addref(from_info(iface));}
static ULONG WINAPI info_release(IAsyncInfo *iface) {return operation_release(from_info(iface));}
static HRESULT WINAPI info_iids(IAsyncInfo *iface,ULONG *count,IID **out) {return operation_iids(from_info(iface),count,out);}
static HRESULT WINAPI info_name(IAsyncInfo *iface,HSTRING *out) {return operation_name(from_info(iface),out);}
static HRESULT WINAPI info_trust(IAsyncInfo *iface,TrustLevel *out) {return operation_trust(from_info(iface),out);}
static HRESULT WINAPI info_id(IAsyncInfo *iface,UINT32 *out)
{
    struct operation *op=from_info(iface);HRESULT hr=S_OK;
    if(!out) return E_POINTER;*out=0;AcquireSRWLockShared(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;else *out=op->id;
    ReleaseSRWLockShared(&op->lock);return hr;
}
static HRESULT WINAPI info_status(IAsyncInfo *iface,AsyncStatus *out)
{
    struct operation *op=from_info(iface);HRESULT hr=S_OK;
    if(!out) return E_POINTER;*out=Started;AcquireSRWLockShared(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;else *out=op->status;
    ReleaseSRWLockShared(&op->lock);return hr;
}
static HRESULT WINAPI info_error(IAsyncInfo *iface,HRESULT *out)
{
    struct operation *op=from_info(iface);HRESULT hr=S_OK;
    if(!out) return E_POINTER;*out=S_OK;AcquireSRWLockShared(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;else *out=op->error;
    ReleaseSRWLockShared(&op->lock);return hr;
}
static HRESULT WINAPI info_cancel(IAsyncInfo *iface)
{
    struct operation *op=from_info(iface);
    IUnknown *handler=NULL;AsyncStatus status=Started;HRESULT hr=S_OK;
    AcquireSRWLockExclusive(&op->lock);
    if(op->closed) hr=E_ILLEGAL_METHOD_CALL;
    else if(op->status==Started) {op->status=Canceled;op->error=E_ABORT;handler=claim_handler(op,&status);}
    ReleaseSRWLockExclusive(&op->lock);invoke_handler(op,handler,status);return hr;
}
static HRESULT WINAPI info_close(IAsyncInfo *iface)
{
    struct operation *op=from_info(iface);
    IUnknown *handler;struct save_value value;
    AcquireSRWLockExclusive(&op->lock);
    op->closed=TRUE;if(op->status==Started) {op->status=Canceled;op->error=E_ABORT;}
    handler=op->handler;op->handler=NULL;value=op->value;memset(&op->value,0,sizeof(op->value));
    ReleaseSRWLockExclusive(&op->lock);
    if(handler) IUnknown_Release(handler);value_clear(op->kind,&value);return S_OK;
}
static const IAsyncInfoVtbl info_vtbl={info_query,info_addref,info_release,info_iids,info_name,info_trust,
    info_id,info_status,info_error,info_cancel,info_close};
static void CALLBACK operation_worker(TP_CALLBACK_INSTANCE *instance,void *context)
{
    struct operation *op=context;
    struct save_value value={0};
    IUnknown *handler;
    AsyncStatus status=Started;
    HRESULT hr,com;
    BOOL run;
    AcquireSRWLockShared(&op->lock);run=!op->closed && op->status==Started;ReleaseSRWLockShared(&op->lock);
    com=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    hr=run ? (SUCCEEDED(com) ? op->work(op->context,&value) : com) : E_ABORT;
    AcquireSRWLockExclusive(&op->lock);
    if(!op->closed && op->status==Started)
    {
        op->error=hr;op->status=SUCCEEDED(hr) ? Completed : Error;
        if(SUCCEEDED(hr)) {op->value=value;memset(&value,0,sizeof(value));}
    }
    handler=claim_handler(op,&status);
    ReleaseSRWLockExclusive(&op->lock);
    value_clear(op->kind,&value);invoke_handler(op,handler,status);
    if(SUCCEEDED(com)) CoUninitialize();operation_release(op);
}
HRESULT save_async_create(REFIID iid,enum save_value_kind kind,save_work work,void *context,
                          void (*destroy)(void *),void **out)
{
    static LONG next_id;
    struct operation *op;
    if(!out) {if(destroy) destroy(context);return E_POINTER;}*out=NULL;
    if(!(op=calloc(1,sizeof(*op)))) {if(destroy) destroy(context);return E_OUTOFMEMORY;}
    op->vtbl=&operation_vtbl;op->info.lpVtbl=&info_vtbl;op->ref=2;op->iid=*iid;op->id=InterlockedIncrement(&next_id);
    op->kind=kind;op->status=Started;op->work=work;op->context=context;op->destroy=destroy;
    if(!TrySubmitThreadpoolCallback(operation_worker,op,NULL))
    {
        HRESULT hr=HRESULT_FROM_WIN32(GetLastError());op->ref=1;operation_release(op);return hr;
    }
    *out=op;return S_OK;
}
