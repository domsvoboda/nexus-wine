/* SPDX-License-Identifier: LGPL-2.1-or-later
 * MessageWebSocket activation and asynchronous unsupported-transport reporting.
 * Configuration is local; no connection or message delivery is claimed.
 */
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Wine_Internal
#include "private.h"
#include <stdlib.h>
#include <stdint.h>
#include "windows.storage.streams.h"
WINE_DEFAULT_DEBUG_CHANNEL(winsock);

const GUID IID_IAsyncInfoImpl = {0xd81ab70d,0x82e0,0x481c,{0x98,0x3d,0x40,0x12,0x25,0xd9,0x8a,0x2c}};

static const GUID iid_message = {0x33727d08,0x34d5,0x4746,{0xad,0x7b,0x8d,0xde,0x5b,0xc2,0xef,0x88}};
static const GUID iid_socket = {0xf877396f,0x99b1,0x4e18,{0xbc,0x08,0x85,0x0c,0x9a,0xdf,0x15,0x6e}};
static const GUID iid_control = {0x8118388a,0xc629,0x4f0a,{0x80,0xfb,0x81,0xfc,0x05,0x53,0x88,0x62}};
static const GUID iid_webcontrol = {0x2ec4bdc3,0xd9a5,0x455a,{0x98,0x11,0xde,0x24,0xd4,0x53,0x37,0xe9}};
static const WCHAR class_name[] = L"Windows.Networking.Sockets.MessageWebSocket";
struct socket;
struct iface {const void *lpVtbl; struct socket *owner;};
struct subscription {struct subscription *next; IUnknown *handler; INT64 token; BOOL closed;};
struct socket
{
    struct iface message, socket, control, webcontrol, closable, output;
    LONG refs;
    SRWLOCK lock;
    BOOL closed, connecting;
    UINT32 max_size, outbound, type;
    INT64 next_token;
    struct subscription *handlers;
};
#define BASE(t) \
    HRESULT (WINAPI *QueryInterface)(t *,REFIID,void **); \
    ULONG (WINAPI *AddRef)(t *); ULONG (WINAPI *Release)(t *); \
    HRESULT (WINAPI *GetIids)(t *,ULONG *,IID **); \
    HRESULT (WINAPI *GetRuntimeClassName)(t *,HSTRING *); \
    HRESULT (WINAPI *GetTrustLevel)(t *,TrustLevel *)
static ULONG WINAPI addref(struct iface *iface) {return InterlockedIncrement(&iface->owner->refs);}
static HRESULT WINAPI query(struct iface *iface,REFIID iid,void **out)
{
    struct socket *s=iface->owner;
    if(!out) return E_POINTER; *out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown)||IsEqualGUID(iid,&IID_IInspectable)||IsEqualGUID(iid,&IID_IAgileObject)||IsEqualGUID(iid,&iid_message)) *out=&s->message;
    else if(IsEqualGUID(iid,&iid_socket)) *out=&s->socket;
    else if(IsEqualGUID(iid,&iid_control)) *out=&s->control;
    else if(IsEqualGUID(iid,&iid_webcontrol)) *out=&s->webcontrol;
    else if(IsEqualGUID(iid,&IID_IOutputStream)) *out=&s->output;
    else if(IsEqualGUID(iid,&IID_IClosable)) *out=&s->closable;
    else {TRACE("Unsupported socket interface %s\n",debugstr_guid(iid));return E_NOINTERFACE;}
    addref(iface);return S_OK;
}
static ULONG WINAPI release(struct iface *iface)
{
    struct socket *s=iface->owner; LONG refs=InterlockedDecrement(&s->refs);
    if(!refs) {struct subscription *e=s->handlers,*next;while(e){next=e->next;IUnknown_Release(e->handler);free(e);e=next;} free(s);}
    return refs;
}
static HRESULT WINAPI iids(struct iface *iface,ULONG *count,IID **out)
{
    if(!count||!out) return E_POINTER; *count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(6*sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0]=iid_message;(*out)[1]=iid_socket;(*out)[2]=iid_control;(*out)[3]=iid_webcontrol;(*out)[4]=IID_IClosable;(*out)[5]=IID_IOutputStream;*count=6;return S_OK;
}
static HRESULT WINAPI name(struct iface *iface,HSTRING *out) {if(!out)return E_POINTER;return WindowsCreateString(class_name,ARRAY_SIZE(class_name)-1,out);}
static HRESULT WINAPI trust(struct iface *iface,TrustLevel *out) {if(!out)return E_POINTER;*out=BaseTrust;return S_OK;}
#define BASE_IMPL query,addref,release,iids,name,trust
static HRESULT WINAPI get_control(struct iface *iface,struct iface **out)
{if(!out)return E_POINTER;*out=&iface->owner->control;addref(iface);return S_OK;}
static HRESULT WINAPI unsupported_object(struct iface *iface,void **out) {if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI get_output(struct iface *iface,void **out)
{
    struct socket *s=iface->owner;
    if(!out)return E_POINTER;*out=NULL;
    AcquireSRWLockShared(&s->lock);
    if(s->closed){ReleaseSRWLockShared(&s->lock);return RO_E_CLOSED;}
    *out=&s->output;addref(iface);ReleaseSRWLockShared(&s->lock);return S_OK;
}
static HRESULT WINAPI output_write(struct iface *iface,IBuffer *buffer,IAsyncOperationWithProgress_UINT32_UINT32 **out)
{
    if(!out)return E_POINTER;*out=NULL;if(!buffer)return E_INVALIDARG;
    return E_ILLEGAL_METHOD_CALL; /* No established transport to write to. */
}
static HRESULT WINAPI output_flush(struct iface *iface,IAsyncOperation_boolean **out)
{if(!out)return E_POINTER;*out=NULL;return E_ILLEGAL_METHOD_CALL;}
static const struct {BASE(struct iface);HRESULT(WINAPI *write)(struct iface *,IBuffer *,IAsyncOperationWithProgress_UINT32_UINT32 **);HRESULT(WINAPI *flush)(struct iface *,IAsyncOperation_boolean **);} output_vtbl={BASE_IMPL,output_write,output_flush};
static HRESULT event_add(struct iface *iface,IUnknown *handler,EventRegistrationToken *token,BOOL closed)
{
    struct socket *s=iface->owner;struct subscription *e;
    if(!handler||!token)return E_POINTER;token->value=0;
    if(!(e=calloc(1,sizeof(*e))))return E_OUTOFMEMORY;
    IUnknown_AddRef(handler);e->handler=handler;e->closed=closed;
    AcquireSRWLockExclusive(&s->lock);
    if(s->closed){ReleaseSRWLockExclusive(&s->lock);IUnknown_Release(handler);free(e);return RO_E_CLOSED;}
    e->token=++s->next_token;e->next=s->handlers;s->handlers=e;token->value=e->token;
    ReleaseSRWLockExclusive(&s->lock);return S_OK;
}
static HRESULT event_remove(struct iface *iface,EventRegistrationToken token,BOOL closed)
{
    struct socket *s=iface->owner;struct subscription **p,*e=NULL;
    AcquireSRWLockExclusive(&s->lock);
    for(p=&s->handlers;*p;p=&(*p)->next)if((*p)->token==token.value&&(*p)->closed==closed){e=*p;*p=e->next;break;}
    ReleaseSRWLockExclusive(&s->lock);if(e){IUnknown_Release(e->handler);free(e);}return S_OK;
}
static HRESULT WINAPI add_message(struct iface *s,IUnknown *h,EventRegistrationToken *t){return event_add(s,h,t,FALSE);}
static HRESULT WINAPI remove_message(struct iface *s,EventRegistrationToken t){return event_remove(s,t,FALSE);}
static HRESULT WINAPI add_closed(struct iface *s,IUnknown *h,EventRegistrationToken *t){return event_add(s,h,t,TRUE);}
static HRESULT WINAPI remove_closed(struct iface *s,EventRegistrationToken t){return event_remove(s,t,TRUE);}
static HRESULT unsupported_connect(IUnknown *invoker,IUnknown *param,PROPVARIANT *result,BOOL called_async)
{
    /* This platform has no MessageWebSocket transport yet. A completed error
     * action lets clients handle an unavailable optional connection normally. */
    struct socket *s=((struct iface *)invoker)->owner;
    HRESULT hr;
    AcquireSRWLockShared(&s->lock);
    hr=s->closed?RO_E_CLOSED:HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    ReleaseSRWLockShared(&s->lock);
    return hr;
}
static HRESULT WINAPI connect_async(struct iface *iface,IUriRuntimeClass *uri,IAsyncAction **out)
{
    struct socket *s=iface->owner;HSTRING scheme;const WCHAR *raw;HRESULT hr;
    if(!out)return E_POINTER;*out=NULL;if(!uri)return E_INVALIDARG;
    if(FAILED(hr=IUriRuntimeClass_get_SchemeName(uri,&scheme)))return hr;
    raw=WindowsGetStringRawBuffer(scheme,NULL);
    hr=lstrcmpiW(raw,L"ws")&&lstrcmpiW(raw,L"wss")?E_INVALIDARG:S_OK;
    WindowsDeleteString(scheme);if(FAILED(hr))return hr;
    AcquireSRWLockExclusive(&s->lock);
    if(s->closed)hr=RO_E_CLOSED;
    else if(s->connecting)hr=E_ILLEGAL_METHOD_CALL;
    else s->connecting=TRUE;
    ReleaseSRWLockExclusive(&s->lock);
    if(FAILED(hr))return hr;
    hr=async_action_create((IUnknown *)&s->message,unsupported_connect,out);
    if(FAILED(hr)){AcquireSRWLockExclusive(&s->lock);s->connecting=FALSE;ReleaseSRWLockExclusive(&s->lock);}
    return hr;
}
static HRESULT WINAPI set_header(struct iface *iface,HSTRING key,HSTRING value)
{
    struct socket *s=iface->owner;const WCHAR *k=WindowsGetStringRawBuffer(key,NULL),*v=WindowsGetStringRawBuffer(value,NULL);HRESULT hr=S_OK;
    if(!*k||wcschr(k,L'\r')||wcschr(k,L'\n')||wcschr(k,L':')||wcschr(v,L'\r')||wcschr(v,L'\n'))return E_INVALIDARG;
    AcquireSRWLockShared(&s->lock);if(s->closed)hr=RO_E_CLOSED;else if(s->connecting)hr=E_ILLEGAL_METHOD_CALL;ReleaseSRWLockShared(&s->lock);
    /* No header is transmitted while the transport is unsupported. */
    return hr;
}
static HRESULT WINAPI close_socket(struct iface *iface)
{
    struct socket *s=iface->owner;
    struct subscription *entry,*next;
    AcquireSRWLockExclusive(&s->lock);
    s->closed=TRUE;entry=s->handlers;s->handlers=NULL;
    ReleaseSRWLockExclusive(&s->lock);
    while(entry){next=entry->next;IUnknown_Release(entry->handler);free(entry);entry=next;}
    return S_OK;
}
static HRESULT WINAPI close_status(struct iface *iface,USHORT code,HSTRING reason){return close_socket(iface);}
#define PROPERTY(n,field) \
static HRESULT WINAPI get_##n(struct iface *i,UINT32 *v){if(!v)return E_POINTER;AcquireSRWLockShared(&i->owner->lock);*v=i->owner->field;ReleaseSRWLockShared(&i->owner->lock);return S_OK;} \
static HRESULT WINAPI put_##n(struct iface *i,UINT32 v){HRESULT h=S_OK;AcquireSRWLockExclusive(&i->owner->lock);if(i->owner->closed)h=RO_E_CLOSED;else if(i->owner->connecting)h=E_ILLEGAL_METHOD_CALL;else i->owner->field=v;ReleaseSRWLockExclusive(&i->owner->lock);return h;}
PROPERTY(max,max_size)
PROPERTY(outbound,outbound)
PROPERTY(type,type)
static HRESULT WINAPI put_message_type(struct iface *i,UINT32 v){if(v>1)return E_INVALIDARG;return put_type(i,v);}
static HRESULT WINAPI get_credential(struct iface *i,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return S_OK;}
static HRESULT WINAPI put_credential(struct iface *i,IInspectable *v){return E_NOTIMPL;}
static const struct {BASE(struct iface);HRESULT(WINAPI *control)(struct iface *,struct iface **);HRESULT(WINAPI *information)(struct iface *,void **);HRESULT(WINAPI *add)(struct iface *,IUnknown *,EventRegistrationToken *);HRESULT(WINAPI *remove)(struct iface *,EventRegistrationToken);} message_vtbl={BASE_IMPL,get_control,unsupported_object,add_message,remove_message};
static const struct {BASE(struct iface);HRESULT(WINAPI *output)(struct iface *,void **);HRESULT(WINAPI *connect)(struct iface *,IUriRuntimeClass *,IAsyncAction **);HRESULT(WINAPI *header)(struct iface *,HSTRING,HSTRING);HRESULT(WINAPI *add)(struct iface *,IUnknown *,EventRegistrationToken *);HRESULT(WINAPI *remove)(struct iface *,EventRegistrationToken);HRESULT(WINAPI *close)(struct iface *,USHORT,HSTRING);} socket_vtbl={BASE_IMPL,get_output,connect_async,set_header,add_closed,remove_closed,close_status};
static const struct {BASE(struct iface);HRESULT(WINAPI *get_max)(struct iface *,UINT32 *);HRESULT(WINAPI *put_max)(struct iface *,UINT32);HRESULT(WINAPI *get_type)(struct iface *,UINT32 *);HRESULT(WINAPI *put_type)(struct iface *,UINT32);} control_vtbl={BASE_IMPL,get_max,put_max,get_type,put_message_type};
static const struct {BASE(struct iface);HRESULT(WINAPI *get_buffer)(struct iface *,UINT32 *);HRESULT(WINAPI *put_buffer)(struct iface *,UINT32);HRESULT(WINAPI *get_server)(struct iface *,IInspectable **);HRESULT(WINAPI *put_server)(struct iface *,IInspectable *);HRESULT(WINAPI *get_proxy)(struct iface *,IInspectable **);HRESULT(WINAPI *put_proxy)(struct iface *,IInspectable *);HRESULT(WINAPI *protocols)(struct iface *,void **);} webcontrol_vtbl={BASE_IMPL,get_outbound,put_outbound,get_credential,put_credential,get_credential,put_credential,unsupported_object};
static const struct {BASE(struct iface);HRESULT(WINAPI *close)(struct iface *);} closable_vtbl={BASE_IMPL,close_socket};
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{if(!out)return E_POINTER;*out=NULL;if(!IsEqualGUID(iid,&IID_IUnknown)&&!IsEqualGUID(iid,&IID_IInspectable)&&!IsEqualGUID(iid,&IID_IAgileObject)&&!IsEqualGUID(iid,&IID_IActivationFactory))return E_NOINTERFACE;*out=iface;return S_OK;}
static ULONG WINAPI factory_ref(IActivationFactory *i){return 2;}
static ULONG WINAPI factory_release(IActivationFactory *i){return 1;}
static HRESULT WINAPI factory_iids(IActivationFactory *i,ULONG *count,IID **out){if(!count||!out)return E_POINTER;*count=0;*out=NULL;if(!(*out=CoTaskMemAlloc(sizeof(**out))))return E_OUTOFMEMORY;**out=IID_IActivationFactory;*count=1;return S_OK;}
static HRESULT WINAPI factory_name(IActivationFactory *i,HSTRING *out){return name(NULL,out);}
static HRESULT WINAPI factory_trust(IActivationFactory *i,TrustLevel *out){return trust(NULL,out);}
static HRESULT WINAPI activate(IActivationFactory *factory,IInspectable **out)
{
    struct socket *s;if(!out)return E_POINTER;*out=NULL;if(!(s=calloc(1,sizeof(*s))))return E_OUTOFMEMORY;
    s->message.lpVtbl=&message_vtbl;s->socket.lpVtbl=&socket_vtbl;s->control.lpVtbl=&control_vtbl;s->webcontrol.lpVtbl=&webcontrol_vtbl;s->closable.lpVtbl=&closable_vtbl;s->output.lpVtbl=&output_vtbl;
    s->message.owner=s->socket.owner=s->control.owner=s->webcontrol.owner=s->closable.owner=s->output.owner=s;
    s->refs=1;s->max_size=UINT32_MAX;s->outbound=65536;s->type=0;
    *out=(IInspectable *)&s->message;return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_ref,factory_release,factory_iids,factory_name,factory_trust,activate};
static IActivationFactory factory={&factory_vtbl};
HRESULT message_websocket_factory(HSTRING name,void **out)
{
    if(wcscmp(WindowsGetStringRawBuffer(name,NULL),class_name))return CLASS_E_CLASSNOTAVAILABLE;
    return factory_query(&factory,&IID_IActivationFactory,out);
}
