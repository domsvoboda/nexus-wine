/* WinRT DataReader for buffers and input streams.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
#include "robuffer.h"
#include "winternl.h"

struct reader
{
    IDataReader IDataReader_iface;
    IClosable IClosable_iface;
    LONG ref;
    IBuffer *buffer;
    IInputStream *stream;
    SRWLOCK lock;
    BYTE *data;
    UINT32 length, position;
    UnicodeEncoding encoding;
    ByteOrder order;
    InputStreamOptions options;
    BOOL loading;
    BOOL closed;
};
static struct reader *from_reader(IDataReader *iface)
{return CONTAINING_RECORD(iface,struct reader,IDataReader_iface);}
static HRESULT WINAPI reader_query(IDataReader *iface,REFIID iid,void **out)
{
    struct reader *reader=from_reader(iface);
    if(!out) return E_POINTER;*out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
       IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IDataReader)) *out=iface;
    else if(IsEqualGUID(iid,&IID_IClosable)) *out=&reader->IClosable_iface;
    else return E_NOINTERFACE;
    IDataReader_AddRef(iface);return S_OK;
}
static ULONG WINAPI reader_addref(IDataReader *iface)
{return InterlockedIncrement(&from_reader(iface)->ref);}
static ULONG WINAPI reader_release(IDataReader *iface)
{
    struct reader *reader=from_reader(iface);ULONG ref=InterlockedDecrement(&reader->ref);
    if (!ref)
    {
        if (reader->stream) IInputStream_Release(reader->stream);
        if (reader->buffer) IBuffer_Release(reader->buffer);
        free(reader);
    }
    return ref;
}
static HRESULT WINAPI reader_iids(IDataReader *iface,ULONG *count,IID **out)
{
    if(!count || !out) return E_POINTER;*count=0;*out=NULL;
    if(!(*out=CoTaskMemAlloc(2*sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0]=IID_IDataReader;(*out)[1]=IID_IClosable;*count=2;return S_OK;
}
static HRESULT WINAPI reader_name(IDataReader *iface,HSTRING *out)
{
    static const WCHAR name[]=L"Windows.Storage.Streams.DataReader";
    if(!out) return E_POINTER;return WindowsCreateString(name,ARRAY_SIZE(name)-1,out);
}
static HRESULT WINAPI reader_trust(IDataReader *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI reader_remaining(IDataReader *iface,UINT32 *out)
{
    struct reader *reader=from_reader(iface);
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = 0;
    AcquireSRWLockShared(&reader->lock);
    if (reader->closed) hr = RO_E_CLOSED;
    else *out = reader->length - reader->position;
    ReleaseSRWLockShared(&reader->lock);
    return hr;
}

static HRESULT WINAPI reader_encoding(IDataReader *iface, UnicodeEncoding *out)
{
    struct reader *reader = from_reader(iface);

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&reader->lock);
    *out = reader->encoding;
    ReleaseSRWLockShared(&reader->lock);
    return S_OK;
}

static HRESULT WINAPI reader_set_encoding(IDataReader *iface, UnicodeEncoding value)
{
    struct reader *reader = from_reader(iface);

    if (value != UnicodeEncoding_Utf8 && value != UnicodeEncoding_Utf16LE && value != UnicodeEncoding_Utf16BE)
        return E_INVALIDARG;
    AcquireSRWLockExclusive(&reader->lock);
    reader->encoding = value;
    ReleaseSRWLockExclusive(&reader->lock);
    return S_OK;
}

static HRESULT reader_check(struct reader *reader,UINT32 size)
{
    if(reader->closed) return RO_E_CLOSED;
    return size>reader->length-reader->position ? E_BOUNDS : S_OK;
}
static HRESULT reader_buffer_data(IBuffer *buffer, BYTE **data, UINT32 *length)
{
    IBufferByteAccess *access;
    HRESULT hr;

    if (!buffer) return E_UNEXPECTED;
    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access))) return hr;
    hr = IBufferByteAccess_Buffer(access, data);
    IBufferByteAccess_Release(access);
    return SUCCEEDED(hr) ? IBuffer_get_Length(buffer, length) : hr;
}

/* The lock is held while replacing the reader's buffer. */
static HRESULT reader_append(struct reader *reader, const BYTE *data, UINT32 size)
{
    UINT32 remaining = reader->length - reader->position, length;
    IBuffer *buffer;
    BYTE *bytes;
    HRESULT hr;

    if (!size) return S_OK;
    if (size > MAXDWORD - remaining) return E_OUTOFMEMORY;
    if (FAILED(hr = storage_buffer_create(remaining + size, &buffer))) return hr;
    if (SUCCEEDED(hr = reader_buffer_data(buffer, &bytes, &length)))
    {
        if (remaining) memcpy(bytes, reader->data + reader->position, remaining);
        memcpy(bytes + remaining, data, size);
        hr = IBuffer_put_Length(buffer, remaining + size);
    }
    if (FAILED(hr))
    {
        IBuffer_Release(buffer);
        return hr;
    }
    if (reader->buffer) IBuffer_Release(reader->buffer);
    reader->buffer = buffer;
    reader->data = bytes;
    reader->length = remaining + size;
    reader->position = 0;
    return S_OK;
}

static HRESULT reader_copy(struct reader *reader, UINT32 size, BYTE *out, BOOL number)
{
    HRESULT hr;

    AcquireSRWLockExclusive(&reader->lock);
    if (SUCCEEDED(hr = reader_check(reader, size)) && size)
    {
        const BYTE *source = reader->data + reader->position;

        if (number && reader->order == ByteOrder_BigEndian)
            for (UINT32 i = 0; i < size; ++i) out[i] = source[size - i - 1];
        else memcpy(out, source, size);
        reader->position += size;
    }
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

static HRESULT WINAPI reader_bytes(IDataReader *iface, UINT32 size, BYTE *out)
{
    if (size && !out) return E_POINTER;
    return reader_copy(from_reader(iface), size, out, FALSE);
}

#define DEFINE_READ_NUMBER(name, type) \
static HRESULT WINAPI reader_##name(IDataReader *iface, type *out) \
{ \
    if (!out) return E_POINTER; \
    return reader_copy(from_reader(iface), sizeof(*out), (BYTE *)out, TRUE); \
}

DEFINE_READ_NUMBER(byte, BYTE)
DEFINE_READ_NUMBER(i16, INT16)
DEFINE_READ_NUMBER(i32, INT32)
DEFINE_READ_NUMBER(i64, INT64)
DEFINE_READ_NUMBER(u16, UINT16)
DEFINE_READ_NUMBER(u32, UINT32)
DEFINE_READ_NUMBER(u64, UINT64)
DEFINE_READ_NUMBER(single, FLOAT)
DEFINE_READ_NUMBER(double, DOUBLE)
DEFINE_READ_NUMBER(datetime, DateTime)
DEFINE_READ_NUMBER(timespan, TimeSpan)
#undef DEFINE_READ_NUMBER

static HRESULT WINAPI reader_boolean(IDataReader *iface, boolean *out)
{
    BYTE value;
    HRESULT hr;

    if (!out) return E_POINTER;
    if (SUCCEEDED(hr = reader_byte(iface, &value))) *out = value != 0;
    return hr;
}

static HRESULT WINAPI reader_guid(IDataReader *iface, GUID *out)
{
    struct reader *reader = from_reader(iface);
    HRESULT hr;

    if (!out) return E_POINTER;
    AcquireSRWLockExclusive(&reader->lock);
    if (SUCCEEDED(hr = reader_check(reader, sizeof(*out))))
    {
        memcpy(out, reader->data + reader->position, sizeof(*out));
        if (reader->order == ByteOrder_BigEndian)
        {
            out->Data1 = RtlUlongByteSwap(out->Data1);
            out->Data2 = RtlUshortByteSwap(out->Data2);
            out->Data3 = RtlUshortByteSwap(out->Data3);
        }
        reader->position += sizeof(*out);
    }
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

static HRESULT WINAPI reader_order(IDataReader *iface, ByteOrder *out)
{
    struct reader *reader = from_reader(iface);

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&reader->lock);
    *out = reader->order;
    ReleaseSRWLockShared(&reader->lock);
    return S_OK;
}

static HRESULT WINAPI reader_set_order(IDataReader *iface, ByteOrder value)
{
    struct reader *reader = from_reader(iface);

    if (value != ByteOrder_LittleEndian && value != ByteOrder_BigEndian) return E_INVALIDARG;
    AcquireSRWLockExclusive(&reader->lock);
    reader->order = value;
    ReleaseSRWLockExclusive(&reader->lock);
    return S_OK;
}

static HRESULT WINAPI reader_options(IDataReader *iface, InputStreamOptions *out)
{
    struct reader *reader = from_reader(iface);

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&reader->lock);
    *out = reader->options;
    ReleaseSRWLockShared(&reader->lock);
    return S_OK;
}

static HRESULT WINAPI reader_set_options(IDataReader *iface, InputStreamOptions value)
{
    struct reader *reader = from_reader(iface);

    if (value & ~(InputStreamOptions_Partial | InputStreamOptions_ReadAhead)) return E_INVALIDARG;
    AcquireSRWLockExclusive(&reader->lock);
    reader->options = value;
    ReleaseSRWLockExclusive(&reader->lock);
    return S_OK;
}

/* Copy the unread portion so the returned buffer has its own position and capacity. */
static HRESULT reader_take_buffer(struct reader *reader, UINT32 count, IBuffer **out)
{
    IBuffer *buffer;
    BYTE *bytes;
    UINT32 length;
    HRESULT hr;

    if (FAILED(hr = reader_check(reader, count))) return hr;
    if (FAILED(hr = storage_buffer_create(count, &buffer))) return hr;
    if (SUCCEEDED(hr = reader_buffer_data(buffer, &bytes, &length)))
    {
        if (count) memcpy(bytes, reader->data + reader->position, count);
        hr = IBuffer_put_Length(buffer, count);
    }
    if (FAILED(hr)) IBuffer_Release(buffer);
    else
    {
        reader->position += count;
        *out = buffer;
    }
    return hr;
}

static HRESULT WINAPI reader_buffer(IDataReader *iface, UINT32 count, IBuffer **out)
{
    struct reader *reader = from_reader(iface);
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockExclusive(&reader->lock);
    hr = reader_take_buffer(reader, count, out);
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

static HRESULT WINAPI reader_detach_buffer(IDataReader *iface, IBuffer **out)
{
    struct reader *reader = from_reader(iface);
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockExclusive(&reader->lock);
    hr = reader_take_buffer(reader, reader->length - reader->position, out);
    if (SUCCEEDED(hr) && reader->buffer)
    {
        IBuffer_Release(reader->buffer);
        reader->buffer = NULL;
        reader->data = NULL;
        reader->length = reader->position = 0;
    }
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

static HRESULT WINAPI reader_detach_stream(IDataReader *iface, IInputStream **out)
{
    struct reader *reader = from_reader(iface);
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockExclusive(&reader->lock);
    if (reader->closed) hr = RO_E_CLOSED;
    else if (reader->loading) hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        *out = reader->stream;
        reader->stream = NULL;
    }
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

static HRESULT reader_string_locked(struct reader *reader, UINT32 count, HSTRING *out)
{
    UINT32 size,i;int length;WCHAR *wide;HRESULT hr;
    if(!out) return E_POINTER;*out=NULL;
    if(reader->encoding!=UnicodeEncoding_Utf8 && count>MAXDWORD/sizeof(WCHAR)) return E_BOUNDS;
    size=reader->encoding==UnicodeEncoding_Utf8 ? count : count*sizeof(WCHAR);
    if(FAILED(hr=reader_check(reader,size))) return hr;
    if(!size) return S_OK;
    if(reader->encoding==UnicodeEncoding_Utf8)
    {
        if(size>INT_MAX) return E_BOUNDS;
        length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char *)reader->data+reader->position,size,NULL,0);
        if(!length) return HRESULT_FROM_WIN32(GetLastError());
    }
    else length=count;
    if(!(wide=malloc((SIZE_T)length*sizeof(*wide)))) return E_OUTOFMEMORY;
    if(reader->encoding==UnicodeEncoding_Utf8)
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char *)reader->data+reader->position,size,wide,length);
    else if(reader->encoding==UnicodeEncoding_Utf16LE) memcpy(wide,reader->data+reader->position,size);
    else for(i=0;i<count;++i)
        wide[i]=(reader->data[reader->position+i*2]<<8)|reader->data[reader->position+i*2+1];
    hr=WindowsCreateString(wide,length,out);free(wide);
    if(SUCCEEDED(hr)) reader->position+=size;
    return hr;
}
static HRESULT WINAPI reader_string(IDataReader *iface, UINT32 count, HSTRING *out)
{
    struct reader *reader = from_reader(iface);
    HRESULT hr;

    AcquireSRWLockExclusive(&reader->lock);
    hr = reader_string_locked(reader, count, out);
    ReleaseSRWLockExclusive(&reader->lock);
    return hr;
}

struct reader_load
{
    IAsyncOperation_UINT32 IAsyncOperation_UINT32_iface;
    IAsyncInfo info;
    IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 handler;
    IAsyncInfo *inner;
    IAsyncOperationCompletedHandler_UINT32 *completed;
    struct reader *reader;
    SRWLOCK lock;
    LONG ref;
    AsyncStatus status;
    HRESULT error;
    UINT32 id;
    UINT32 loaded;
    BOOL assigned;
    BOOL closed;
};

static struct reader_load *from_load(IAsyncOperation_UINT32 *iface)
{
    return CONTAINING_RECORD(iface, struct reader_load, IAsyncOperation_UINT32_iface);
}

static HRESULT WINAPI load_QueryInterface(IAsyncOperation_UINT32 *iface, REFIID iid, void **out)
{
    struct reader_load *load = from_load(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        IAsyncOperation_UINT32_AddRef(iface);
        *out = &load->info;
        return S_OK;
    }
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IAsyncOperation_UINT32))
        return E_NOINTERFACE;
    IAsyncOperation_UINT32_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI load_AddRef(IAsyncOperation_UINT32 *iface)
{
    return InterlockedIncrement(&from_load(iface)->ref);
}

static ULONG WINAPI load_Release(IAsyncOperation_UINT32 *iface)
{
    struct reader_load *load = from_load(iface);
    ULONG ref = InterlockedDecrement(&load->ref);

    if (!ref)
    {
        if (load->completed) IAsyncOperationCompletedHandler_UINT32_Release(load->completed);
        if (load->inner) IAsyncInfo_Release(load->inner);
        IDataReader_Release(&load->reader->IDataReader_iface);
        free(load);
    }
    return ref;
}

static HRESULT WINAPI load_GetIids(IAsyncOperation_UINT32 *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = NULL;
    if (!(*out = CoTaskMemAlloc(2 * sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0] = IID_IAsyncOperation_UINT32;
    (*out)[1] = IID_IAsyncInfo;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI load_GetRuntimeClassName(IAsyncOperation_UINT32 *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataReaderLoadOperation";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}

static HRESULT WINAPI load_GetTrustLevel(IAsyncOperation_UINT32 *iface, TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI load_put_Completed(IAsyncOperation_UINT32 *iface, IAsyncOperationCompletedHandler_UINT32 *handler)
{
    struct reader_load *load = from_load(iface);
    AsyncStatus status;
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&load->lock);
    status = load->status;
    if (load->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (load->assigned) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        load->assigned = TRUE;
        if (status == Started && (load->completed = handler))
            IAsyncOperationCompletedHandler_UINT32_AddRef(handler);
    }
    ReleaseSRWLockExclusive(&load->lock);
    if (SUCCEEDED(hr) && handler && status != Started)
        IAsyncOperationCompletedHandler_UINT32_Invoke(handler, iface, status);
    return hr;
}

static HRESULT WINAPI load_get_Completed(IAsyncOperation_UINT32 *iface, IAsyncOperationCompletedHandler_UINT32 **out)
{
    struct reader_load *load = from_load(iface);

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&load->lock);
    if ((*out = load->completed)) IAsyncOperationCompletedHandler_UINT32_AddRef(*out);
    ReleaseSRWLockShared(&load->lock);
    return S_OK;
}

static HRESULT WINAPI load_GetResults(IAsyncOperation_UINT32 *iface, UINT32 *out)
{
    struct reader_load *load = from_load(iface);
    HRESULT hr;

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&load->lock);
    *out = load->loaded;
    hr = load->closed || load->status == Started ? E_ILLEGAL_METHOD_CALL : load->error;
    ReleaseSRWLockShared(&load->lock);
    return hr;
}

static const IAsyncOperation_UINT32Vtbl load_vtbl =
{
    load_QueryInterface, load_AddRef, load_Release, load_GetIids, load_GetRuntimeClassName, load_GetTrustLevel,
    load_put_Completed, load_get_Completed, load_GetResults,
};

DEFINE_IINSPECTABLE_(load_info, IAsyncInfo, struct reader_load, from_load_info, info, &impl->IAsyncOperation_UINT32_iface)

static HRESULT WINAPI load_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    if (!id) return E_POINTER;
    *id = from_load_info(iface)->id;
    return S_OK;
}

static HRESULT WINAPI load_info_get_Status(IAsyncInfo *iface, AsyncStatus *out)
{
    struct reader_load *load = from_load_info(iface);
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&load->lock);
    if (load->closed) hr = E_ILLEGAL_METHOD_CALL;
    else *out = load->status;
    ReleaseSRWLockShared(&load->lock);
    return hr;
}

static HRESULT WINAPI load_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *out)
{
    struct reader_load *load = from_load_info(iface);
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    AcquireSRWLockShared(&load->lock);
    if (load->closed) hr = E_ILLEGAL_METHOD_CALL;
    else *out = load->error;
    ReleaseSRWLockShared(&load->lock);
    return hr;
}

static HRESULT WINAPI load_info_Cancel(IAsyncInfo *iface)
{
    struct reader_load *load = from_load_info(iface);
    IAsyncInfo *inner;
    HRESULT hr = S_OK;

    AcquireSRWLockShared(&load->lock);
    if (load->closed) hr = E_ILLEGAL_METHOD_CALL;
    inner = load->inner;
    if (inner) IAsyncInfo_AddRef(inner);
    ReleaseSRWLockShared(&load->lock);

    if (inner)
    {
        if (SUCCEEDED(hr)) hr = IAsyncInfo_Cancel(inner);
        IAsyncInfo_Release(inner);
    }
    return hr;
}

static HRESULT WINAPI load_info_Close(IAsyncInfo *iface)
{
    struct reader_load *load = from_load_info(iface);
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&load->lock);
    if (!load->closed)
    {
        if (load->status == Started) hr = E_ILLEGAL_STATE_CHANGE;
        else load->closed = TRUE;
    }
    ReleaseSRWLockExclusive(&load->lock);
    return hr;
}

static const IAsyncInfoVtbl load_info_vtbl =
{
    load_info_QueryInterface, load_info_AddRef, load_info_Release, load_info_GetIids,
    load_info_GetRuntimeClassName, load_info_GetTrustLevel, load_info_get_Id, load_info_get_Status,
    load_info_get_ErrorCode, load_info_Cancel, load_info_Close,
};

static struct reader_load *from_load_handler(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    return CONTAINING_RECORD(iface, struct reader_load, handler);
}

static HRESULT WINAPI load_handler_QueryInterface(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface,
        REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IAgileObject) &&
        !IsEqualGUID(iid, &IID_IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32))
        return E_NOINTERFACE;
    IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI load_handler_AddRef(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    return load_AddRef(&from_load_handler(iface)->IAsyncOperation_UINT32_iface);
}

static ULONG WINAPI load_handler_Release(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    return load_Release(&from_load_handler(iface)->IAsyncOperation_UINT32_iface);
}

static HRESULT WINAPI load_handler_Invoke(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface,
        IAsyncOperationWithProgress_IBuffer_UINT32 *operation, AsyncStatus status)
{
    struct reader_load *load = from_load_handler(iface);
    IAsyncOperationCompletedHandler_UINT32 *completed;
    struct reader *reader = load->reader;
    IAsyncInfo *inner;
    IBuffer *buffer = NULL;
    BYTE *data = NULL;
    UINT32 length = 0;
    HRESULT hr;

    if (status == Completed)
    {
        if (SUCCEEDED(hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults(operation, &buffer)))
            hr = reader_buffer_data(buffer, &data, &length);
    }
    else if (status == Canceled) hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
    else if (FAILED(IAsyncInfo_get_ErrorCode(load->inner, &hr)) || SUCCEEDED(hr)) hr = E_FAIL;

    AcquireSRWLockExclusive(&reader->lock);
    if (SUCCEEDED(hr)) hr = reader->closed ? RO_E_CLOSED : reader_append(reader, data, length);
    reader->loading = FALSE;
    ReleaseSRWLockExclusive(&reader->lock);
    if (buffer) IBuffer_Release(buffer);

    if (FAILED(hr) && status != Canceled) status = Error;
    AcquireSRWLockExclusive(&load->lock);
    load->status = status;
    load->error = hr;
    load->loaded = SUCCEEDED(hr) ? length : 0;
    completed = load->completed;
    load->completed = NULL;
    inner = load->inner;
    load->inner = NULL;
    ReleaseSRWLockExclusive(&load->lock);

    /* Either operation can be owned by its completion delegate. */
    IAsyncInfo_Release(inner);
    if (completed)
    {
        IAsyncOperationCompletedHandler_UINT32_Invoke(completed, &load->IAsyncOperation_UINT32_iface, status);
        IAsyncOperationCompletedHandler_UINT32_Release(completed);
    }
    return S_OK;
}

static const IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32Vtbl load_handler_vtbl =
{
    load_handler_QueryInterface, load_handler_AddRef, load_handler_Release, load_handler_Invoke,
};

static HRESULT WINAPI reader_load(IDataReader *iface, UINT32 count, IAsyncOperation_UINT32 **out)
{
    IAsyncOperationWithProgress_IBuffer_UINT32 *operation;
    struct reader *reader = from_reader(iface);
    struct reader_load *load;
    InputStreamOptions options;
    IInputStream *stream;
    IBuffer *buffer = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(load = calloc(1, sizeof(*load)))) return E_OUTOFMEMORY;
    load->IAsyncOperation_UINT32_iface.lpVtbl = &load_vtbl;
    load->info.lpVtbl = &load_info_vtbl;
    load->handler.lpVtbl = &load_handler_vtbl;
    load->ref = 1;
    load->reader = reader;
    load->status = Started;
    InitializeSRWLock(&load->lock);
    IDataReader_AddRef(iface);

    AcquireSRWLockExclusive(&reader->lock);
    if (reader->closed) hr = RO_E_CLOSED;
    else if (reader->loading) hr = E_ILLEGAL_METHOD_CALL;
    else if (!reader->stream) hr = HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);
    else
    {
        stream = reader->stream;
        IInputStream_AddRef(stream);
        options = reader->options;
        reader->loading = TRUE;
        hr = S_OK;
    }
    ReleaseSRWLockExclusive(&reader->lock);

    if (SUCCEEDED(hr))
    {
        if (SUCCEEDED(hr = storage_buffer_create(count, &buffer)))
        {
            hr = IInputStream_ReadAsync(stream, buffer, count, options, &operation);
            IBuffer_Release(buffer);
            if (SUCCEEDED(hr))
            {
                hr = IAsyncOperationWithProgress_IBuffer_UINT32_QueryInterface(operation, &IID_IAsyncInfo, (void **)&load->inner);
                if (SUCCEEDED(hr) && SUCCEEDED(hr = IAsyncInfo_get_Id(load->inner, &load->id)))
                    hr = IAsyncOperationWithProgress_IBuffer_UINT32_put_Completed(operation, &load->handler);
                IAsyncOperationWithProgress_IBuffer_UINT32_Release(operation);
            }
        }
        IInputStream_Release(stream);
        if (FAILED(hr))
        {
            AcquireSRWLockExclusive(&reader->lock);
            reader->loading = FALSE;
            ReleaseSRWLockExclusive(&reader->lock);
        }
    }

    if (FAILED(hr)) load_Release(&load->IAsyncOperation_UINT32_iface);
    else *out = &load->IAsyncOperation_UINT32_iface;
    return hr;
}

static const IDataReaderVtbl reader_vtbl={reader_query,reader_addref,reader_release,reader_iids,reader_name,reader_trust,
    reader_remaining,reader_encoding,reader_set_encoding,reader_order,reader_set_order,reader_options,reader_set_options,
    reader_byte,reader_bytes,reader_buffer,reader_boolean,reader_guid,reader_i16,reader_i32,reader_i64,reader_u16,reader_u32,
    reader_u64,reader_single,reader_double,reader_string,reader_datetime,reader_timespan,reader_load,reader_detach_buffer,reader_detach_stream};
DEFINE_IINSPECTABLE(closable,IClosable,struct reader,IDataReader_iface)
static HRESULT WINAPI closable_Close(IClosable *iface)
{
    struct reader *reader = impl_from_IClosable(iface);
    IInputStream *stream;
    IBuffer *buffer;
    IClosable *closable;

    AcquireSRWLockExclusive(&reader->lock);
    reader->closed = TRUE;
    stream = reader->stream;
    buffer = reader->buffer;
    reader->stream = NULL;
    reader->buffer = NULL;
    reader->data = NULL;
    reader->length = reader->position = 0;
    ReleaseSRWLockExclusive(&reader->lock);

    if (buffer) IBuffer_Release(buffer);
    if (stream)
    {
        if (SUCCEEDED(IInputStream_QueryInterface(stream, &IID_IClosable, (void **)&closable)))
        {
            IClosable_Close(closable);
            IClosable_Release(closable);
        }
        IInputStream_Release(stream);
    }
    return S_OK;
}
static const IClosableVtbl closable_vtbl={closable_QueryInterface,closable_AddRef,closable_Release,
    closable_GetIids,closable_GetRuntimeClassName,closable_GetTrustLevel,closable_Close};

struct reader_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataReaderStatics IDataReaderStatics_iface;
    IDataReaderFactory IDataReaderFactory_iface;
};
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{
    struct reader_factory *factory=CONTAINING_RECORD(iface,struct reader_factory,IActivationFactory_iface);
    if(!out) return E_POINTER;*out=NULL;
    if(IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) ||
       IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IActivationFactory)) *out=iface;
    else if(IsEqualGUID(iid,&IID_IDataReaderStatics)) *out=&factory->IDataReaderStatics_iface;
    else if (IsEqualGUID(iid, &IID_IDataReaderFactory)) *out = &factory->IDataReaderFactory_iface;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) {return 2;}
static ULONG WINAPI factory_release(IActivationFactory *iface) {return 1;}
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out)
{if(!count || !out) return E_POINTER;*count=0;*out=NULL;return E_NOTIMPL;}
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out)
{if(!out) return E_POINTER;return WindowsCreateString(L"Windows.Storage.Streams.DataReader",33,out);}
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out)
{if(!out) return E_POINTER;*out=BaseTrust;return S_OK;}
static HRESULT WINAPI factory_activate(IActivationFactory *iface,IInspectable **out)
{if(!out) return E_POINTER;*out=NULL;return E_NOTIMPL;}
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_addref,factory_release,factory_iids,
    factory_name,factory_trust,factory_activate};
DEFINE_IINSPECTABLE(statics,IDataReaderStatics,struct reader_factory,IActivationFactory_iface)
static struct reader *reader_create(void)
{
    struct reader *reader;

    if (!(reader = calloc(1, sizeof(*reader)))) return NULL;
    reader->IDataReader_iface.lpVtbl = &reader_vtbl;
    reader->IClosable_iface.lpVtbl = &closable_vtbl;
    reader->ref = 1;
    InitializeSRWLock(&reader->lock);
    return reader;
}

static HRESULT WINAPI statics_FromBuffer(IDataReaderStatics *iface, IBuffer *buffer, IDataReader **out)
{
    struct reader *reader;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!buffer) return E_POINTER;
    if (!(reader = reader_create())) return E_OUTOFMEMORY;
    if (FAILED(hr = reader_buffer_data(buffer, &reader->data, &reader->length)))
    {
        IDataReader_Release(&reader->IDataReader_iface);
        return hr;
    }
    reader->buffer = buffer;
    IBuffer_AddRef(buffer);
    *out = &reader->IDataReader_iface;
    return S_OK;
}

DEFINE_IINSPECTABLE(factory_reader, IDataReaderFactory, struct reader_factory, IActivationFactory_iface)

static HRESULT WINAPI factory_reader_CreateDataReader(IDataReaderFactory *iface, IInputStream *stream, IDataReader **out)
{
    struct reader *reader;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!stream) return E_POINTER;
    if (!(reader = reader_create())) return E_OUTOFMEMORY;
    reader->stream = stream;
    IInputStream_AddRef(stream);
    *out = &reader->IDataReader_iface;
    return S_OK;
}

static const IDataReaderFactoryVtbl reader_factory_vtbl =
{
    factory_reader_QueryInterface, factory_reader_AddRef, factory_reader_Release, factory_reader_GetIids,
    factory_reader_GetRuntimeClassName, factory_reader_GetTrustLevel, factory_reader_CreateDataReader,
};

static const IDataReaderStaticsVtbl statics_vtbl={statics_QueryInterface,statics_AddRef,statics_Release,
    statics_GetIids,statics_GetRuntimeClassName,statics_GetTrustLevel,statics_FromBuffer};
static struct reader_factory factory = {{&factory_vtbl}, {&statics_vtbl}, {&reader_factory_vtbl}};
IActivationFactory *data_reader_activation_factory=&factory.IActivationFactory_iface;
