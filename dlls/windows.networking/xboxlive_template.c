/* Package-declared Xbox networking templates without a secure peer transport.
 * Metadata and empty local endpoint collections are available offline. Creating
 * a peer association returns NETWORK_UNREACHABLE; no secure connection is faked.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define COBJMACROS
#include <stdarg.h>
#include <stdlib.h>
#include <wchar.h>
#include <windef.h>
#include <winbase.h>
#include <winstring.h>
#include <roapi.h>
#include <appmodel.h>
#include <objidl.h>
#include <oaidl.h>
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include <windows.foundation.h>
#include <initguid.h>
#include <xmllite.h>

static const GUID iid_template={0x6b286ecf,0x3457,0x40ce,{0xb9,0xa1,0xc0,0xcf,0xe0,0x21,0x3e,0xa7}};
static const GUID iid_statics={0x1e13137b,0x737b,0x4a23,{0xbc,0x64,0x08,0x70,0xf7,0x56,0x55,0xba}};
static const GUID iid_pairs={0xc88caa17,0xae4a,0x5e4c,{0x84,0x35,0xd6,0xdb,0x6b,0x12,0x04,0x64}};
static const GUID iid_pairs_iterable={0x7fcaf666,0xddc0,0x50dc,{0xa7,0x6f,0x9b,0xb6,0x05,0x8b,0xe3,0xc9}};
static const WCHAR class_name[]=L"Windows.Networking.XboxLive.XboxLiveEndpointPairTemplate";
struct endpoint_template;
struct template_vtbl
{
    HRESULT (WINAPI *query)(struct endpoint_template *,REFIID,void **);
    ULONG (WINAPI *addref)(struct endpoint_template *);
    ULONG (WINAPI *release)(struct endpoint_template *);
    HRESULT (WINAPI *ids)(struct endpoint_template *,ULONG *,IID **);
    HRESULT (WINAPI *name)(struct endpoint_template *,HSTRING *);
    HRESULT (WINAPI *trust)(struct endpoint_template *,TrustLevel *);
    HRESULT (WINAPI *add_created)(struct endpoint_template *,IUnknown *,EventRegistrationToken *);
    HRESULT (WINAPI *remove_created)(struct endpoint_template *,EventRegistrationToken);
    HRESULT (WINAPI *create)(struct endpoint_template *,IInspectable *,IInspectable **);
    HRESULT (WINAPI *create_behavior)(struct endpoint_template *,IInspectable *,INT32,IInspectable **);
    HRESULT (WINAPI *create_ports)(struct endpoint_template *,IInspectable *,HSTRING,HSTRING,IInspectable **);
    HRESULT (WINAPI *create_ports_behavior)(struct endpoint_template *,IInspectable *,HSTRING,HSTRING,INT32,IInspectable **);
    HRESULT (WINAPI *get_name)(struct endpoint_template *,HSTRING *);
    HRESULT (WINAPI *get_kind)(struct endpoint_template *,INT32 *);
    HRESULT (WINAPI *initiator_lower)(struct endpoint_template *,UINT16 *);
    HRESULT (WINAPI *initiator_upper)(struct endpoint_template *,UINT16 *);
    HRESULT (WINAPI *acceptor_lower)(struct endpoint_template *,UINT16 *);
    HRESULT (WINAPI *acceptor_upper)(struct endpoint_template *,UINT16 *);
    HRESULT (WINAPI *pairs)(struct endpoint_template *,IVectorView_IInspectable **);
};
struct subscription { struct subscription *next; IUnknown *handler; INT64 token; };
struct endpoint_template { const struct template_vtbl *lpVtbl; LONG ref; HSTRING name; INT32 kind; UINT16 initiator,acceptor; SRWLOCK lock; struct subscription *handlers; INT64 next_token; };
struct socket_description { WCHAR name[128]; UINT16 port; INT32 kind; };
struct template_description { WCHAR name[128],initiator[128],acceptor[128]; };
static HRESULT attribute(IXmlReader *reader,const WCHAR *name,WCHAR *out,UINT32 capacity)
{
    const WCHAR *value;UINT length;HRESULT hr;
    out[0]=0;
    hr=IXmlReader_MoveToAttributeByName(reader,name,NULL);
    if(hr!=S_OK) return HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    hr=IXmlReader_GetValue(reader,&value,&length);
    if(SUCCEEDED(hr)) { if(length>=capacity) hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);else {memcpy(out,value,length*sizeof(*out));out[length]=0;} }
    IXmlReader_MoveToElement(reader);return hr;
}
static HRESULT read_templates(const WCHAR *requested,UINT32 requested_length,struct endpoint_template **out)
{
    struct socket_description *sockets=NULL;
    struct template_description *templates=NULL;
    struct endpoint_template *result=NULL;
    UINT32 length=0,ns=0,nt=0,i,j;WCHAR *file=NULL,port[16],protocol[16];
    const WCHAR *local;UINT local_length;XmlNodeType node;IXmlReader *reader=NULL;IStream *stream=NULL;
    HANDLE handle=INVALID_HANDLE_VALUE;HGLOBAL memory=NULL;void *bytes;DWORD size,got,error;HRESULT hr;UINT32 number;
    *out=NULL;error=GetCurrentPackagePath(&length,NULL);
    if(error!=ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32(error);
    if(!(file=malloc((length+32)*sizeof(*file)))) return E_OUTOFMEMORY;
    if((error=GetCurrentPackagePath(&length,file))) {hr=HRESULT_FROM_WIN32(error);goto done;}
    wcscat(file,L"\\networkmanifest.xml");
    handle=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(handle==INVALID_HANDLE_VALUE) {hr=HRESULT_FROM_WIN32(GetLastError());goto done;}
    size=GetFileSize(handle,NULL);
    if(!size || size>1024*1024) {hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);goto done;}
    if(!(memory=GlobalAlloc(GMEM_MOVEABLE,size))) {hr=E_OUTOFMEMORY;goto done;}
    bytes=GlobalLock(memory);error=ReadFile(handle,bytes,size,&got,NULL)?ERROR_SUCCESS:GetLastError();GlobalUnlock(memory);
    if(error || got!=size) {hr=HRESULT_FROM_WIN32(error?error:ERROR_INVALID_DATA);goto done;}
    hr=CreateStreamOnHGlobal(memory,TRUE,&stream);if(FAILED(hr)) goto done;memory=NULL;
    if(FAILED(hr=CreateXmlReader(&IID_IXmlReader,(void **)&reader,NULL)) || FAILED(hr=IXmlReader_SetInput(reader,(IUnknown *)stream))) goto done;
    if(!(sockets=calloc(64,sizeof(*sockets))) || !(templates=calloc(64,sizeof(*templates)))) {hr=E_OUTOFMEMORY;goto done;}
    while((hr=IXmlReader_Read(reader,&node))==S_OK)
    {
        if(node!=XmlNodeType_Element) continue;
        if(FAILED(hr=IXmlReader_GetLocalName(reader,&local,&local_length))) goto done;
        if(local_length==17 && !wmemcmp(local,L"SocketDescription",17))
        {
            if(ns==64) {hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);goto done;}
            if(FAILED(hr=attribute(reader,L"Name",sockets[ns].name,128)) || FAILED(hr=attribute(reader,L"SecureIpProtocol",protocol,16)) || FAILED(hr=attribute(reader,L"BoundPort",port,16))) goto done;
            if(!wcscmp(protocol,L"Udp")) sockets[ns].kind=1;else if(!wcscmp(protocol,L"Tcp")) sockets[ns].kind=2;else {hr=E_NOTIMPL;goto done;}
            number=0;if(!*port) {hr=E_INVALIDARG;goto done;}
            for(i=0;port[i];i++) {if(port[i]<'0' || port[i]>'9' || number>(65535-(port[i]-'0'))/10) {hr=E_INVALIDARG;goto done;}number=number*10+port[i]-'0';}
            sockets[ns++].port=number;
        }
        else if(local_length==31 && !wmemcmp(local,L"SecureDeviceAssociationTemplate",31))
        {
            if(nt==64) {hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);goto done;}
            if(FAILED(hr=attribute(reader,L"Name",templates[nt].name,128)) || FAILED(hr=attribute(reader,L"InitiatorSocketDescription",templates[nt].initiator,128)) || FAILED(hr=attribute(reader,L"AcceptorSocketDescription",templates[nt].acceptor,128))) goto done;
            nt++;
        }
    }
    if(hr!=S_FALSE) goto done;
    hr=E_INVALIDARG;
    for(i=0;i<nt;i++) if(wcslen(templates[i].name)==requested_length && !wmemcmp(templates[i].name,requested,requested_length))
    {
        struct socket_description *initiator=NULL,*acceptor=NULL;
        if(result) {hr=HRESULT_FROM_WIN32(ERROR_INVALID_DATA);goto done;}
        for(j=0;j<ns;j++) {if(!wcscmp(sockets[j].name,templates[i].initiator)) initiator=&sockets[j];if(!wcscmp(sockets[j].name,templates[i].acceptor)) acceptor=&sockets[j];}
        if(!initiator || !acceptor || initiator->kind!=acceptor->kind) {hr=E_INVALIDARG;goto done;}
        if(!(result=calloc(1,sizeof(*result)))) {hr=E_OUTOFMEMORY;goto done;}
        hr=WindowsCreateString(requested,requested_length,&result->name);if(FAILED(hr)) goto done;
        result->kind=initiator->kind;result->initiator=initiator->port;result->acceptor=acceptor->port;result->ref=1;InitializeSRWLock(&result->lock);hr=S_OK;
    }
    if(SUCCEEDED(hr)) {*out=result;result=NULL;}
done:
    if(result) {WindowsDeleteString(result->name);free(result);}
    if(reader) IXmlReader_Release(reader);if(stream) IStream_Release(stream);if(memory) GlobalFree(memory);
    if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle);free(file);free(sockets);free(templates);return hr;
}
static HRESULT WINAPI template_query(struct endpoint_template *self,REFIID iid,void **out)
{if(!out)return E_POINTER;*out=NULL;if(!IsEqualGUID(iid,&IID_IUnknown)&&!IsEqualGUID(iid,&IID_IInspectable)&&!IsEqualGUID(iid,&IID_IAgileObject)&&!IsEqualGUID(iid,&iid_template))return E_NOINTERFACE;*out=self;self->lpVtbl->addref(self);return S_OK;}
static ULONG WINAPI template_addref(struct endpoint_template *self){return InterlockedIncrement(&self->ref);}
static ULONG WINAPI template_release(struct endpoint_template *self)
{ULONG ref=InterlockedDecrement(&self->ref);if(!ref){struct subscription *entry,*next;for(entry=self->handlers;entry;entry=next){next=entry->next;IUnknown_Release(entry->handler);free(entry);}WindowsDeleteString(self->name);free(self);}return ref;}
static HRESULT WINAPI template_ids(struct endpoint_template *self,ULONG *count,IID **out)
{if(!count||!out)return E_POINTER;*count=0;*out=CoTaskMemAlloc(sizeof(**out));if(!*out)return E_OUTOFMEMORY;**out=iid_template;*count=1;return S_OK;}
static HRESULT WINAPI template_name(struct endpoint_template *self,HSTRING *out){if(!out)return E_POINTER;return WindowsCreateString(class_name,ARRAY_SIZE(class_name)-1,out);}
static HRESULT WINAPI template_trust(struct endpoint_template *self,TrustLevel *out){if(!out)return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI template_add(struct endpoint_template *self,IUnknown *handler,EventRegistrationToken *token)
{struct subscription *entry;if(!handler||!token)return E_POINTER;if(!(entry=calloc(1,sizeof(*entry))))return E_OUTOFMEMORY;entry->handler=handler;IUnknown_AddRef(handler);AcquireSRWLockExclusive(&self->lock);entry->token=++self->next_token;entry->next=self->handlers;self->handlers=entry;token->value=entry->token;ReleaseSRWLockExclusive(&self->lock);return S_OK;}
static HRESULT WINAPI template_remove(struct endpoint_template *self,EventRegistrationToken token)
{struct subscription **cursor,*entry=NULL;AcquireSRWLockExclusive(&self->lock);for(cursor=&self->handlers;*cursor;cursor=&(*cursor)->next)if((*cursor)->token==token.value){entry=*cursor;*cursor=entry->next;break;}ReleaseSRWLockExclusive(&self->lock);if(entry){IUnknown_Release(entry->handler);free(entry);}return S_OK;}
static HRESULT WINAPI template_create(struct endpoint_template *self,IInspectable *address,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return HRESULT_FROM_WIN32(ERROR_NETWORK_UNREACHABLE);}
static HRESULT WINAPI template_create_behavior(struct endpoint_template *self,IInspectable *address,INT32 behavior,IInspectable **out){return template_create(self,address,out);}
static HRESULT WINAPI template_create_ports(struct endpoint_template *self,IInspectable *address,HSTRING a,HSTRING b,IInspectable **out){return template_create(self,address,out);}
static HRESULT WINAPI template_create_ports_behavior(struct endpoint_template *self,IInspectable *address,HSTRING a,HSTRING b,INT32 behavior,IInspectable **out){return template_create(self,address,out);}
static HRESULT WINAPI template_get_name(struct endpoint_template *self,HSTRING *out){if(!out)return E_POINTER;return WindowsDuplicateString(self->name,out);}
static HRESULT WINAPI template_kind(struct endpoint_template *self,INT32 *out){if(!out)return E_POINTER;*out=self->kind;return S_OK;}
static HRESULT WINAPI template_initiator(struct endpoint_template *self,UINT16 *out){if(!out)return E_POINTER;*out=self->initiator;return S_OK;}
static HRESULT WINAPI template_acceptor(struct endpoint_template *self,UINT16 *out){if(!out)return E_POINTER;*out=self->acceptor;return S_OK;}
/* A fresh template has no live peer associations. IVectorView<IInspectable>'s
 * layout is identical to the typed endpoint-pair collection ABI. */
static IVectorView_IInspectable pairs;
static HRESULT WINAPI pairs_query(IVectorView_IInspectable *,REFIID,void **);
static const GUID iid_pairs_iterator={0xe796a96b,0x98a0,0x52a2,{0xbb,0x54,0x9d,0xba,0x5b,0xb6,0x4f,0xc4}};
static HRESULT WINAPI iterator_query(IIterator_IInspectable *self,REFIID iid,void **out)
{if(!out)return E_POINTER;*out=NULL;if(!IsEqualGUID(iid,&IID_IUnknown)&&!IsEqualGUID(iid,&IID_IInspectable)&&!IsEqualGUID(iid,&IID_IAgileObject)&&!IsEqualGUID(iid,&iid_pairs_iterator))return E_NOINTERFACE;*out=self;return S_OK;}
static ULONG WINAPI iterator_ref(IIterator_IInspectable *self){return 2;}
static HRESULT WINAPI iterator_ids(IIterator_IInspectable *self,ULONG *count,IID **out){if(!count||!out)return E_POINTER;*count=0;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI iterator_name(IIterator_IInspectable *self,HSTRING *out){if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI iterator_trust(IIterator_IInspectable *self,TrustLevel *out){if(!out)return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI iterator_current(IIterator_IInspectable *self,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return E_BOUNDS;}
static HRESULT WINAPI iterator_false(IIterator_IInspectable *self,boolean *out){if(!out)return E_POINTER;*out=FALSE;return S_OK;}
static HRESULT WINAPI iterator_many(IIterator_IInspectable *self,UINT32 capacity,IInspectable **items,UINT32 *out){if(!out||(capacity&&!items))return E_POINTER;*out=0;return S_OK;}
static const IIterator_IInspectableVtbl iterator_vtbl={iterator_query,iterator_ref,iterator_ref,iterator_ids,iterator_name,iterator_trust,iterator_current,iterator_false,iterator_false,iterator_many};
static IIterator_IInspectable empty_iterator={&iterator_vtbl};
static HRESULT WINAPI iterable_query(IIterable_IInspectable *self,REFIID iid,void **out){return pairs_query(&pairs,iid,out);}
static ULONG WINAPI iterable_ref(IIterable_IInspectable *self){return 2;}
static HRESULT WINAPI iterable_ids(IIterable_IInspectable *self,ULONG *count,IID **out){if(!count||!out)return E_POINTER;*count=0;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI iterable_name(IIterable_IInspectable *self,HSTRING *out){if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI iterable_trust(IIterable_IInspectable *self,TrustLevel *out){if(!out)return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI iterable_first(IIterable_IInspectable *self,IIterator_IInspectable **out){if(!out)return E_POINTER;*out=&empty_iterator;return S_OK;}
static const IIterable_IInspectableVtbl iterable_vtbl={iterable_query,iterable_ref,iterable_ref,iterable_ids,iterable_name,iterable_trust,iterable_first};
static IIterable_IInspectable empty_iterable={&iterable_vtbl};
static HRESULT WINAPI pairs_query(IVectorView_IInspectable *self,REFIID iid,void **out)
{if(!out)return E_POINTER;*out=NULL;if(IsEqualGUID(iid,&iid_pairs_iterable)){*out=&empty_iterable;return S_OK;}if(!IsEqualGUID(iid,&IID_IUnknown)&&!IsEqualGUID(iid,&IID_IInspectable)&&!IsEqualGUID(iid,&IID_IAgileObject)&&!IsEqualGUID(iid,&iid_pairs))return E_NOINTERFACE;*out=self;return S_OK;}
static ULONG WINAPI pairs_ref(IVectorView_IInspectable *self){return 2;}
static HRESULT WINAPI pairs_ids(IVectorView_IInspectable *self,ULONG *count,IID **out){if(!count||!out)return E_POINTER;*count=0;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI pairs_name(IVectorView_IInspectable *self,HSTRING *out){if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI pairs_trust(IVectorView_IInspectable *self,TrustLevel *out){if(!out)return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI pairs_at(IVectorView_IInspectable *self,UINT32 index,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return E_BOUNDS;}
static HRESULT WINAPI pairs_size(IVectorView_IInspectable *self,UINT32 *out){if(!out)return E_POINTER;*out=0;return S_OK;}
static HRESULT WINAPI pairs_index(IVectorView_IInspectable *self,IInspectable *value,UINT32 *index,boolean *found){if(!index||!found)return E_POINTER;*index=0;*found=FALSE;return S_OK;}
static HRESULT WINAPI pairs_many(IVectorView_IInspectable *self,UINT32 start,UINT32 capacity,IInspectable **items,UINT32 *out){if(!out||(capacity&&!items))return E_POINTER;*out=0;return start?E_BOUNDS:S_OK;}
static const IVectorView_IInspectableVtbl pairs_vtbl={pairs_query,pairs_ref,pairs_ref,pairs_ids,pairs_name,pairs_trust,pairs_at,pairs_size,pairs_index,pairs_many};
static IVectorView_IInspectable pairs={&pairs_vtbl};
static HRESULT WINAPI template_pairs(struct endpoint_template *self,IVectorView_IInspectable **out){if(!out)return E_POINTER;*out=&pairs;return S_OK;}
static const struct template_vtbl template_vtbl={template_query,template_addref,template_release,template_ids,template_name,template_trust,template_add,template_remove,template_create,template_create_behavior,template_create_ports,template_create_ports_behavior,template_get_name,template_kind,template_initiator,template_initiator,template_acceptor,template_acceptor,template_pairs};
struct template_statics;
struct statics_vtbl {HRESULT(WINAPI *query)(struct template_statics *,REFIID,void **);ULONG(WINAPI *addref)(struct template_statics *);ULONG(WINAPI *release)(struct template_statics *);HRESULT(WINAPI *ids)(struct template_statics *,ULONG *,IID **);HRESULT(WINAPI *name)(struct template_statics *,HSTRING *);HRESULT(WINAPI *trust)(struct template_statics *,TrustLevel *);HRESULT(WINAPI *get)(struct template_statics *,HSTRING,struct endpoint_template **);HRESULT(WINAPI *templates)(struct template_statics *,IInspectable **);};
struct template_statics {const struct statics_vtbl *lpVtbl;};
static HRESULT WINAPI factory_query(IActivationFactory *,REFIID,void **);
static HRESULT WINAPI statics_query(struct template_statics *self,REFIID iid,void **out);
static ULONG WINAPI statics_ref(struct template_statics *self){return 2;}
static HRESULT WINAPI statics_ids(struct template_statics *self,ULONG *count,IID **out){if(!count||!out)return E_POINTER;*count=0;*out=CoTaskMemAlloc(sizeof(**out));if(!*out)return E_OUTOFMEMORY;**out=iid_statics;*count=1;return S_OK;}
static HRESULT WINAPI statics_name(struct template_statics *self,HSTRING *out){return template_name(NULL,out);}
static HRESULT WINAPI statics_trust(struct template_statics *self,TrustLevel *out){return template_trust(NULL,out);}
static HRESULT WINAPI statics_get(struct template_statics *self,HSTRING name,struct endpoint_template **out)
{UINT32 length;const WCHAR *text;HRESULT hr;if(!out)return E_POINTER;*out=NULL;text=WindowsGetStringRawBuffer(name,&length);if(!length||length>=128)return E_INVALIDARG;hr=read_templates(text,length,out);if(SUCCEEDED(hr))(*out)->lpVtbl=&template_vtbl;return hr;}
static HRESULT WINAPI statics_templates(struct template_statics *self,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static const struct statics_vtbl statics_vtbl={statics_query,statics_ref,statics_ref,statics_ids,statics_name,statics_trust,statics_get,statics_templates};
static struct template_statics statics={&statics_vtbl};
static ULONG WINAPI factory_ref(IActivationFactory *self){return 2;}
static HRESULT WINAPI factory_ids(IActivationFactory *self,ULONG *count,IID **out){return statics_ids(NULL,count,out);}
static HRESULT WINAPI factory_name(IActivationFactory *self,HSTRING *out){return template_name(NULL,out);}
static HRESULT WINAPI factory_trust(IActivationFactory *self,TrustLevel *out){return template_trust(NULL,out);}
static HRESULT WINAPI factory_activate(IActivationFactory *self,IInspectable **out){if(!out)return E_POINTER;*out=NULL;return E_NOTIMPL;}
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_ref,factory_ref,factory_ids,factory_name,factory_trust,factory_activate};
static IActivationFactory factory={&factory_vtbl};
static HRESULT WINAPI factory_query(IActivationFactory *self,REFIID iid,void **out)
{if(!out)return E_POINTER;*out=NULL;if(IsEqualGUID(iid,&iid_statics))*out=&statics;else if(IsEqualGUID(iid,&IID_IUnknown)||IsEqualGUID(iid,&IID_IInspectable)||IsEqualGUID(iid,&IID_IAgileObject)||IsEqualGUID(iid,&IID_IActivationFactory))*out=&factory;else return E_NOINTERFACE;return S_OK;}
static HRESULT WINAPI statics_query(struct template_statics *self,REFIID iid,void **out){return factory_query(&factory,iid,out);}
HRESULT xboxlive_template_factory(HSTRING name,void **out)
{UINT32 length;const WCHAR *text;if(!out)return E_POINTER;*out=NULL;text=WindowsGetStringRawBuffer(name,&length);if(length!=ARRAY_SIZE(class_name)-1||wmemcmp(text,class_name,length))return CLASS_E_CLASSNOTAVAILABLE;*out=&factory;return S_OK;}
