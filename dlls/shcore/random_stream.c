/* IStream adapter for a WinRT random access stream. */
#include <stdarg.h>
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#define WIDL_using_Windows_Storage_Streams
#include "robuffer.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"

struct stream_adapter { IStream iface; LONG ref; IRandomAccessStream *stream; };
static struct stream_adapter *impl(IStream *iface) { return CONTAINING_RECORD(iface, struct stream_adapter, iface); }
static HRESULT WINAPI stream_query(IStream *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualIID(iid,&IID_IUnknown) || IsEqualIID(iid,&IID_ISequentialStream) || IsEqualIID(iid,&IID_IStream))
    { *out=iface; IStream_AddRef(iface); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI stream_addref(IStream *iface) { return InterlockedIncrement(&impl(iface)->ref); }
static ULONG WINAPI stream_release(IStream *iface)
{
    struct stream_adapter *s=impl(iface); ULONG ref=InterlockedDecrement(&s->ref);
    if (!ref) { IRandomAccessStream_Release(s->stream); free(s); }
    return ref;
}
static HRESULT wait_async(IUnknown *op)
{
    IAsyncInfo *info;
    AsyncStatus status;
    HRESULT hr;
    if (FAILED(hr=IUnknown_QueryInterface(op,&IID_IAsyncInfo,(void **)&info))) return hr;
    do
    {
        hr=IAsyncInfo_get_Status(info,&status);
        if (FAILED(hr) || status != Started) break;
        Sleep(1);
    } while (1);
    if (SUCCEEDED(hr) && status == Error) IAsyncInfo_get_ErrorCode(info,&hr);
    else if (SUCCEEDED(hr) && status == Canceled) hr=E_ABORT;
    IAsyncInfo_Release(info);
    return hr;
}
static HRESULT WINAPI stream_read(IStream *iface, void *data, ULONG count, ULONG *read)
{
    static const WCHAR class_name[]=L"Windows.Storage.Streams.Buffer";
    IAsyncOperationWithProgress_IBuffer_UINT32 *op;
    IBufferFactory *factory;
    IBufferByteAccess *access;
    IBuffer *buffer, *result;
    IInputStream *input;
    HSTRING_HEADER header;
    HSTRING name;
    BYTE *bytes;
    UINT32 length;
    HRESULT hr;
    if (read) *read=0;
    if (!data && count) return STG_E_INVALIDPOINTER;
    if (!count) return S_OK;
    WindowsCreateStringReference(class_name,ARRAY_SIZE(class_name)-1,&header,&name);
    if (FAILED(hr=RoGetActivationFactory(name,&IID_IBufferFactory,(void **)&factory))) return hr;
    hr=IBufferFactory_Create(factory,count,&buffer);
    IBufferFactory_Release(factory);
    if (FAILED(hr)) return hr;
    hr=IRandomAccessStream_QueryInterface(impl(iface)->stream,&IID_IInputStream,(void **)&input);
    if (SUCCEEDED(hr))
    {
        hr=IInputStream_ReadAsync(input,buffer,count,InputStreamOptions_None,&op);
        IInputStream_Release(input);
        if (SUCCEEDED(hr))
        {
            hr=wait_async((IUnknown *)op);
            if (SUCCEEDED(hr)) hr=IAsyncOperationWithProgress_IBuffer_UINT32_GetResults(op,&result);
            IAsyncOperationWithProgress_IBuffer_UINT32_Release(op);
            if (SUCCEEDED(hr))
            {
                if (SUCCEEDED(hr=IBuffer_get_Length(result,&length)) && SUCCEEDED(hr=IBuffer_QueryInterface(result,&IID_IBufferByteAccess,(void **)&access)))
                {
                    hr=IBufferByteAccess_Buffer(access,&bytes);
                    if (SUCCEEDED(hr)) { memcpy(data,bytes,length); if (read) *read=length; hr=length==count ? S_OK : S_FALSE; }
                    IBufferByteAccess_Release(access);
                }
                IBuffer_Release(result);
            }
        }
    }
    IBuffer_Release(buffer);
    return hr;
}
static HRESULT WINAPI stream_write(IStream *iface,const void *data,ULONG count,ULONG *written) { if (written) *written=0; return STG_E_ACCESSDENIED; }
static HRESULT WINAPI stream_seek(IStream *iface,LARGE_INTEGER move,DWORD origin,ULARGE_INTEGER *position)
{
    UINT64 base=0; HRESULT hr;
    if (origin==STREAM_SEEK_CUR) { if (FAILED(hr=IRandomAccessStream_get_Position(impl(iface)->stream,&base))) return hr; }
    else if (origin==STREAM_SEEK_END) { if (FAILED(hr=IRandomAccessStream_get_Size(impl(iface)->stream,&base))) return hr; }
    else if (origin!=STREAM_SEEK_SET) return STG_E_INVALIDFUNCTION;
    if (move.QuadPart < 0 && (UINT64)(-(move.QuadPart+1))+1 > base) return STG_E_INVALIDFUNCTION;
    base += move.QuadPart;
    if (FAILED(hr=IRandomAccessStream_Seek(impl(iface)->stream,base))) return hr;
    if (position) position->QuadPart=base;
    return S_OK;
}
static HRESULT WINAPI stream_size(IStream *iface,ULARGE_INTEGER size) { return STG_E_ACCESSDENIED; }
static HRESULT WINAPI stream_copy(IStream *iface,IStream *dest,ULARGE_INTEGER count,ULARGE_INTEGER *read,ULARGE_INTEGER *written) { return E_NOTIMPL; }
static HRESULT WINAPI stream_commit(IStream *iface,DWORD flags) { return S_OK; }
static HRESULT WINAPI stream_revert(IStream *iface) { return STG_E_REVERTED; }
static HRESULT WINAPI stream_lock(IStream *iface,ULARGE_INTEGER offset,ULARGE_INTEGER count,DWORD type) { return STG_E_INVALIDFUNCTION; }
static HRESULT WINAPI stream_unlock(IStream *iface,ULARGE_INTEGER offset,ULARGE_INTEGER count,DWORD type) { return STG_E_INVALIDFUNCTION; }
static HRESULT WINAPI stream_stat(IStream *iface,STATSTG *stat,DWORD flags)
{
    HRESULT hr; UINT64 size; if (!stat) return STG_E_INVALIDPOINTER;
    memset(stat,0,sizeof(*stat));
    if (FAILED(hr=IRandomAccessStream_get_Size(impl(iface)->stream,&size))) return hr;
    stat->type=STGTY_STREAM; stat->cbSize.QuadPart=size; stat->grfMode=STGM_READ; return S_OK;
}
static HRESULT WINAPI stream_clone(IStream *iface,IStream **out) { if (out) *out=NULL; return E_NOTIMPL; }
static const IStreamVtbl vtbl={stream_query,stream_addref,stream_release,stream_read,stream_write,stream_seek,stream_size,stream_copy,stream_commit,stream_revert,stream_lock,stream_unlock,stream_stat,stream_clone};
HRESULT WINAPI CreateStreamOverRandomAccessStream(IUnknown *object, REFIID iid, void **out)
{
    struct stream_adapter *s;
    HRESULT hr;
    if (!object || !iid || !out) return E_INVALIDARG;
    *out=NULL;
    if (!(s=calloc(1,sizeof(*s)))) return E_OUTOFMEMORY;
    s->iface.lpVtbl=&vtbl; s->ref=1;
    if (FAILED(hr=IUnknown_QueryInterface(object,&IID_IRandomAccessStream,(void **)&s->stream))) { free(s); return hr; }
    hr=IStream_QueryInterface(&s->iface,iid,out);
    IStream_Release(&s->iface);
    return hr;
}
