/* WinRT Windows.Storage.Streams Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
 * Copyright 2026 Conor McCarthy for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <assert.h>
#include "private.h"
#include "objidl.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

struct random_access_stream_reference_statics
{
    IActivationFactory IActivationFactory_iface;
    IRandomAccessStreamReferenceStatics IRandomAccessStreamReferenceStatics_iface;
    LONG ref;
};

static inline struct random_access_stream_reference_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct random_access_stream_reference_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IRandomAccessStreamReferenceStatics ))
    {
        *out = &impl->IRandomAccessStreamReferenceStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    FIXME( "iface %p, instance %p stub!\n", iface, instance );
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( random_access_stream_reference_statics, IRandomAccessStreamReferenceStatics, struct random_access_stream_reference_statics, IActivationFactory_iface )

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromFile( IRandomAccessStreamReferenceStatics *iface, IStorageFile *file,
                                                                             IRandomAccessStreamReference **stream_reference )
{
    FIXME( "iface %p, file %p, stream_reference %p stub!\n", iface, file, stream_reference );
    return E_NOTIMPL;
}

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromUri( IRandomAccessStreamReferenceStatics *iface, IUriRuntimeClass *uri,
                                                                            IRandomAccessStreamReference **stream_reference )
{
    FIXME( "iface %p, uri %p, stream_reference %p stub!\n", iface, uri, stream_reference );
    return E_NOTIMPL;
}

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromStream( IRandomAccessStreamReferenceStatics *iface, IRandomAccessStream *stream,
                                                                               IRandomAccessStreamReference **stream_reference )
{
    FIXME( "iface %p, stream %p, stream_reference %p stub!\n", iface, stream, stream_reference );

    *stream_reference = NULL;

    if (!stream) return E_POINTER;
    return E_NOTIMPL;
}

static const struct IRandomAccessStreamReferenceStaticsVtbl random_access_stream_reference_statics_vtbl =
{
    random_access_stream_reference_statics_QueryInterface,
    random_access_stream_reference_statics_AddRef,
    random_access_stream_reference_statics_Release,
    /* IInspectable methods */
    random_access_stream_reference_statics_GetIids,
    random_access_stream_reference_statics_GetRuntimeClassName,
    random_access_stream_reference_statics_GetTrustLevel,
    /* IRandomAccessStreamReferenceStatics methods */
    random_access_stream_reference_statics_CreateFromFile,
    random_access_stream_reference_statics_CreateFromUri,
    random_access_stream_reference_statics_CreateFromStream,
};

static struct random_access_stream_reference_statics random_access_stream_reference_statics =
{
    {&factory_vtbl},
    {&random_access_stream_reference_statics_vtbl},
    0,
};

IActivationFactory *random_access_stream_reference_factory = &random_access_stream_reference_statics.IActivationFactory_iface;

/*
 * InMemoryRandomAccessStream
 */

struct memory_stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IContentTypeProvider IContentTypeProvider_iface;
    IStream IStream_iface;
    IUnknown *marshaler;
    LONG ref;

    BYTE *buffer;
    size_t capacity;
    size_t size;
    UINT64 pos;
    HANDLE file;
    SRWLOCK file_lock;
    BOOL file_backed;
    BOOL closed;
    BOOL read_only;
};

static HRESULT file_stream_transfer( struct memory_stream *impl, BYTE *data, DWORD count, BOOL write,
                                      DWORD *transferred )
{
    LARGE_INTEGER offset;
    HRESULT hr = S_OK;
    BOOL success;

    *transferred = 0;
    AcquireSRWLockExclusive( &impl->file_lock );
    if (!impl->file)
        hr = RO_E_CLOSED;
    else if (impl->pos > MAXLONGLONG)
        hr = E_INVALIDARG;
    else if (count)
    {
        offset.QuadPart = impl->pos;
        if (!SetFilePointerEx( impl->file, offset, NULL, FILE_BEGIN ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
        else
        {
            success = write ? WriteFile(impl->file, data, count, transferred, NULL)
                            : ReadFile(impl->file, data, count, transferred, NULL);
            if (!success) hr = HRESULT_FROM_WIN32( GetLastError() );
            impl->pos += *transferred;
        }
    }
    ReleaseSRWLockExclusive( &impl->file_lock );
    return hr;
}

static BOOL stream_is_closed( struct memory_stream *impl )
{
    BOOL closed;

    if (!impl->file_backed) return impl->closed;
    AcquireSRWLockShared( &impl->file_lock );
    closed = !impl->file;
    ReleaseSRWLockShared( &impl->file_lock );
    return closed;
}

static BOOL file_stream_can_use_worker( struct memory_stream *impl, IBuffer *buffer )
{
    IAgileObject *agile;

    if (!impl->file_backed ||
        FAILED(IBuffer_QueryInterface(buffer, &IID_IAgileObject, (void **)&agile))) return FALSE;
    IAgileObject_Release( agile );
    return TRUE;
}

static HRESULT memory_stream_read( struct memory_stream *impl, IBuffer *buffer, UINT32 count )
{
    IBufferByteAccess *access;
    DWORD received;
    BYTE *data;
    HRESULT hr;

    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access))) return hr;
    hr = IBufferByteAccess_Buffer( access, &data );
    if (SUCCEEDED(hr))
    {
        if (impl->file_backed)
            hr = file_stream_transfer( impl, data, count, FALSE, &received );
        else
        {
            received = impl->size >= impl->pos ? min(count, impl->size - impl->pos) : 0;
            if (received) memcpy( data, &impl->buffer[impl->pos], received );
            impl->pos += received;
        }
        if (SUCCEEDED(hr)) hr = IBuffer_put_Length( buffer, received );
    }
    IBufferByteAccess_Release( access );
    return hr;
}

static HRESULT memory_stream_require_capacity( struct memory_stream *impl, size_t capacity )
{
    BYTE *new_buffer;

    if (capacity <= impl->capacity)
        return S_OK;

    capacity = max( capacity, impl->capacity + impl->capacity / 2u );
    capacity = max( capacity, 0x1000 );
    new_buffer = realloc( impl->buffer, capacity );

    if (!new_buffer)
        return HRESULT_FROM_WIN32( ERROR_DISK_FULL );

    /* Zero memory for security and to silence address sanitisers */
    memset( &new_buffer[impl->capacity], 0, capacity - impl->capacity );
    impl->capacity = capacity;
    impl->buffer = new_buffer;

    return S_OK;
}

static inline struct memory_stream *impl_from_IRandomAccessStream( IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_random_access_QueryInterface( IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown )
            || IsEqualGUID( iid, &IID_IInspectable )
            || ((impl->read_only || impl->file_backed) && IsEqualGUID(iid, &IID_IAgileObject))
            || IsEqualGUID( iid, &IID_IRandomAccessStream )
            || (impl->read_only && IsEqualGUID( iid, &IID_IRandomAccessStreamWithContentType )))
    {
        *out = iface;
    }
    else if (impl->file_backed && (IsEqualGUID(iid, &IID_IStream) || IsEqualGUID(iid, &IID_ISequentialStream)))
    {
        *out = &impl->IStream_iface;
    }
    else if (impl->marshaler && IsEqualGUID(iid, &IID_IMarshal))
    {
        return IUnknown_QueryInterface(impl->marshaler, iid, out);
    }
    else if (impl->read_only && IsEqualGUID(iid, &IID_IContentTypeProvider))
    {
        *out = &impl->IContentTypeProvider_iface;
    }
    else if (IsEqualGUID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
    }
    else if (IsEqualGUID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
    }
    else if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
    }
    else
    {
        WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ));
        *out = NULL;
        return E_NOINTERFACE;
    }

    IRandomAccessStream_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI memory_stream_random_access_AddRef( IRandomAccessStream *iface )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI memory_stream_random_access_Release( IRandomAccessStream *iface )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        if (impl->marshaler) IUnknown_Release(impl->marshaler);
        if (impl->file) CloseHandle( impl->file );
        free( impl->buffer );
        free( impl );
    }

    return ref;
}

static HRESULT WINAPI memory_stream_random_access_GetIids( IRandomAccessStream *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_random_access_GetRuntimeClassName( IRandomAccessStream *iface, HSTRING *class_name )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    const WCHAR *name = (impl->read_only || impl->file_backed)
        ? L"Windows.Storage.Streams.FileRandomAccessStream"
        : L"Windows.Storage.Streams.InMemoryRandomAccessStream";
    if (!class_name) return E_POINTER;
    return WindowsCreateString(name, wcslen(name), class_name);
}

static HRESULT WINAPI memory_stream_random_access_GetTrustLevel( IRandomAccessStream *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_random_access_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    LARGE_INTEGER size;
    HRESULT hr = S_OK;

    TRACE( "iface %p, value %p.\n", iface, value );

    if (!value) return E_POINTER;
    *value = 0;
    if (impl->file_backed)
    {
        AcquireSRWLockShared( &impl->file_lock );
        if (!impl->file) hr = RO_E_CLOSED;
        else if (!GetFileSizeEx(impl->file, &size)) hr = HRESULT_FROM_WIN32( GetLastError() );
        else *value = size.QuadPart;
        ReleaseSRWLockShared( &impl->file_lock );
    }
    else if (impl->closed)
        hr = RO_E_CLOSED;
    else
        *value = impl->size;
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    LARGE_INTEGER offset;
    HRESULT hr = S_OK;

    TRACE( "iface %p, value %I64u.\n", iface, value );

    if (impl->read_only) return E_ACCESSDENIED;
    if (impl->file_backed)
    {
        if (value > MAXLONGLONG) return E_INVALIDARG;
        offset.QuadPart = value;
        AcquireSRWLockExclusive( &impl->file_lock );
        if (!impl->file) hr = RO_E_CLOSED;
        else if (!SetFilePointerEx(impl->file, offset, NULL, FILE_BEGIN) || !SetEndOfFile(impl->file))
            hr = HRESULT_FROM_WIN32( GetLastError() );
        ReleaseSRWLockExclusive( &impl->file_lock );
        return hr;
    }

    if (impl->closed) return RO_E_CLOSED;
    if (value > SIZE_MAX) return E_OUTOFMEMORY;
    if (FAILED(hr = memory_stream_require_capacity( impl, value ))) return hr;
    impl->size = value;
    return S_OK;
}

static HRESULT reopen_file_stream( struct memory_stream *impl, UINT64 position, IRandomAccessStream **out )
{
    HANDLE handle;
    HRESULT hr;

    *out = NULL;
    if (!impl->file_backed) return E_NOTIMPL;
    if (position > MAXLONGLONG) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->file_lock );
    if (!impl->file) hr = RO_E_CLOSED;
    else if ((handle = ReOpenFile(impl->file, GENERIC_READ | (impl->read_only ? 0 : GENERIC_WRITE),
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0)) == INVALID_HANDLE_VALUE)
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else
        hr = S_OK;
    ReleaseSRWLockShared( &impl->file_lock );
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(hr = file_stream_create(handle, !impl->read_only, out)))
        impl_from_IRandomAccessStream(*out)->pos = position;
    else
        CloseHandle( handle );
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position,
        IInputStream **stream )
{
    IRandomAccessStream *copy;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (FAILED(hr = reopen_file_stream(impl_from_IRandomAccessStream(iface), position, &copy))) return hr;
    hr = IRandomAccessStream_QueryInterface( copy, &IID_IInputStream, (void **)stream );
    IRandomAccessStream_Release( copy );
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position,
        IOutputStream **stream )
{
    IRandomAccessStream *copy;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (impl_from_IRandomAccessStream(iface)->read_only) return E_ACCESSDENIED;
    if (FAILED(hr = reopen_file_stream(impl_from_IRandomAccessStream(iface), position, &copy))) return hr;
    hr = IRandomAccessStream_QueryInterface( copy, &IID_IOutputStream, (void **)stream );
    IRandomAccessStream_Release( copy );
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    HRESULT hr;

    if (!value) return E_POINTER;
    if (impl->file_backed) AcquireSRWLockShared( &impl->file_lock );
    *value = impl->pos;
    hr = impl->closed ? RO_E_CLOSED : S_OK;
    if (impl->file_backed) ReleaseSRWLockShared( &impl->file_lock );
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct memory_stream *impl = impl_from_IRandomAccessStream( iface );
    HRESULT hr = S_OK;

    if (impl->file_backed) AcquireSRWLockExclusive( &impl->file_lock );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->file_backed && position > MAXLONGLONG) hr = E_INVALIDARG;
    else impl->pos = position;
    if (impl->file_backed) ReleaseSRWLockExclusive( &impl->file_lock );
    return hr;
}

static HRESULT WINAPI memory_stream_random_access_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **stream )
{
    UINT64 position;
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;
    if (FAILED(hr = memory_stream_random_access_get_Position(iface, &position))) return hr;
    return reopen_file_stream( impl_from_IRandomAccessStream(iface), position, stream );
}

static HRESULT WINAPI memory_stream_random_access_get_CanRead( IRandomAccessStream *iface, BOOLEAN *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );

    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI memory_stream_random_access_get_CanWrite( IRandomAccessStream *iface, BOOLEAN *value )
{
    TRACE( "iface %p, value %p.\n", iface, value );

    *value = !impl_from_IRandomAccessStream( iface )->read_only;
    return S_OK;
}

static const struct IRandomAccessStreamVtbl memory_stream_random_access_vtbl =
{
    /* IUnknown methods */
    memory_stream_random_access_QueryInterface,
    memory_stream_random_access_AddRef,
    memory_stream_random_access_Release,
    /* IInspectable methods */
    memory_stream_random_access_GetIids,
    memory_stream_random_access_GetRuntimeClassName,
    memory_stream_random_access_GetTrustLevel,
    /* IRandomAccessStream methods */
    memory_stream_random_access_get_Size,
    memory_stream_random_access_put_Size,
    memory_stream_random_access_GetInputStreamAt,
    memory_stream_random_access_GetOutputStreamAt,
    memory_stream_random_access_get_Position,
    memory_stream_random_access_Seek,
    memory_stream_random_access_CloneStream,
    memory_stream_random_access_get_CanRead,
    memory_stream_random_access_get_CanWrite,
};

DEFINE_IINSPECTABLE( memory_stream_closable, IClosable, struct memory_stream, IRandomAccessStream_iface )

static HRESULT WINAPI memory_stream_closable_Close( IClosable *iface )
{
    struct memory_stream *impl = CONTAINING_RECORD( iface, struct memory_stream, IClosable_iface );

    TRACE( "iface %p.\n", iface );

    if (impl->file_backed) AcquireSRWLockExclusive( &impl->file_lock );
    impl->closed = TRUE;
    if (impl->file)
    {
        CloseHandle( impl->file );
        impl->file = NULL;
    }
    if (impl->file_backed) ReleaseSRWLockExclusive( &impl->file_lock );
    return S_OK;
}

static const struct IClosableVtbl memory_stream_closable_vtbl =
{
    /* IUnknown methods */
    memory_stream_closable_QueryInterface,
    memory_stream_closable_AddRef,
    memory_stream_closable_Release,
    /* IInspectable methods */
    memory_stream_closable_GetIids,
    memory_stream_closable_GetRuntimeClassName,
    memory_stream_closable_GetTrustLevel,
    /* IClosable methods */
    memory_stream_closable_Close,
};

struct read_async_params
{
    IUnknown IUnknown_iface;
    LONG ref;

    IBuffer *buffer;
    UINT32 count;
};

static void read_async_params_destroy( struct read_async_params *params )
{
    IBuffer_Release( params->buffer );
}

DEFINE_ASYNC_PARAMS( read_async_params )

static inline struct memory_stream *impl_from_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IInputStream_iface );
}

static HRESULT WINAPI memory_stream_input_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_IInputStream( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI memory_stream_input_AddRef( IInputStream *iface )
{
    struct memory_stream *impl = impl_from_IInputStream( iface );
    TRACE( "iface %p.\n", iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI memory_stream_input_Release( IInputStream *iface )
{
    struct memory_stream *impl = impl_from_IInputStream( iface );
    TRACE( "iface %p.\n", iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_input_GetIids( IInputStream *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_input_GetRuntimeClassName( IInputStream *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_input_GetTrustLevel( IInputStream *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT memory_stream_input_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct memory_stream *impl = impl_from_IInputStream( (IInputStream *)invoker );
    struct read_async_params *params = read_async_params_from_IUnknown( param );
    UINT32 capacity;
    HRESULT hr;

    /* Keep apartment-bound buffers on the caller thread. */
    if (!called_async && file_stream_can_use_worker(impl, params->buffer)) return STATUS_PENDING;

    if (FAILED(hr = IBuffer_get_Capacity( params->buffer, &capacity )))
        return hr;

    if (capacity < params->count)
        return E_INVALIDARG;

    if (FAILED(hr = memory_stream_read(impl, params->buffer, params->count))) return hr;
    result->vt = VT_UNKNOWN;
    IBuffer_AddRef( params->buffer );
    result->punkVal = (IUnknown *)params->buffer;

    return S_OK;
}

static HRESULT WINAPI memory_stream_input_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct memory_stream *impl = impl_from_IInputStream( iface );
    struct read_async_params *params;
    HRESULT hr;

    TRACE( "iface %p, buffer %p, count %u, options %d, operation %p.\n", iface, buffer, count, options, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;
    if (stream_is_closed(impl)) return RO_E_CLOSED;

    if (!(params = read_async_params_alloc()))
        return E_OUTOFMEMORY;

    IBuffer_AddRef( buffer );
    params->buffer = buffer;
    params->count = count;
    hr = async_operation_buffer_uint32_create( (IUnknown *)iface, &params->IUnknown_iface, memory_stream_input_async, operation );

    IUnknown_Release( &params->IUnknown_iface );
    return hr;
}

static const struct IInputStreamVtbl memory_stream_input_vtbl =
{
    /* IUnknown methods */
    memory_stream_input_QueryInterface,
    memory_stream_input_AddRef,
    memory_stream_input_Release,
    /* IInspectable methods */
    memory_stream_input_GetIids,
    memory_stream_input_GetRuntimeClassName,
    memory_stream_input_GetTrustLevel,
    /* IInputStream methods */
    memory_stream_input_ReadAsync
};

static inline struct memory_stream *impl_from_IOutputStream( IOutputStream *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream, IOutputStream_iface );
}

static HRESULT WINAPI memory_stream_output_QueryInterface( IOutputStream *iface, REFIID iid, void **out )
{
    struct memory_stream *impl = impl_from_IOutputStream( iface );
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );
    return IRandomAccessStream_QueryInterface( &impl->IRandomAccessStream_iface, iid, out );
}

static ULONG WINAPI memory_stream_output_AddRef( IOutputStream *iface )
{
    struct memory_stream *impl = impl_from_IOutputStream( iface );
    TRACE( "iface %p.\n", iface );
    return IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
}

static ULONG WINAPI memory_stream_output_Release( IOutputStream *iface )
{
    struct memory_stream *impl = impl_from_IOutputStream( iface );
    TRACE( "iface %p.\n", iface );
    return IRandomAccessStream_Release( &impl->IRandomAccessStream_iface );
}

static HRESULT WINAPI memory_stream_output_GetIids( IOutputStream *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_output_GetRuntimeClassName( IOutputStream *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI memory_stream_output_GetTrustLevel( IOutputStream *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT memory_stream_output_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct memory_stream *impl = impl_from_IOutputStream( (IOutputStream *)invoker );
    IBuffer *buffer = (IBuffer *)param;
    IBufferByteAccess *access;
    UINT32 length;
    DWORD written = 0;
    HRESULT hr;
    BYTE *data;

    if (!called_async && file_stream_can_use_worker(impl, buffer)) return STATUS_PENDING;
    if (FAILED(hr = IBuffer_get_Length(buffer, &length))) return hr;
    if (!length && impl->file_backed)
    {
        if (FAILED(hr = file_stream_transfer(impl, NULL, 0, TRUE, &written))) return hr;
    }
    else if (length)
    {
        if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access))) return hr;
        hr = IBufferByteAccess_Buffer( access, &data );
        if (SUCCEEDED(hr))
        {
            if (impl->file_backed)
                hr = file_stream_transfer( impl, data, length, TRUE, &written );
            else if (impl->pos > SIZE_MAX - length)
                hr = HRESULT_FROM_WIN32( ERROR_DISK_FULL );
            else if (SUCCEEDED(hr = memory_stream_require_capacity(impl, impl->pos + length)))
            {
                memcpy( &impl->buffer[impl->pos], data, length );
                impl->pos += length;
                impl->size = max( impl->size, impl->pos );
                written = length;
            }
        }
        IBufferByteAccess_Release( access );
        if (FAILED(hr)) return hr;
    }
    result->vt = VT_UI4;
    result->ulVal = written;
    return S_OK;
}

static HRESULT WINAPI memory_stream_output_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct memory_stream *impl = impl_from_IOutputStream( iface );

    TRACE( "iface %p, buffer %p, operation %p.\n", iface, buffer, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;
    if (impl->read_only) return E_ACCESSDENIED;
    if (stream_is_closed(impl)) return RO_E_CLOSED;

    return async_operation_uint32_uint32_create( (IUnknown *)iface, (IUnknown *)buffer, memory_stream_output_async, operation );
}

static HRESULT file_stream_flush( struct memory_stream *impl )
{
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive( &impl->file_lock );
    if (!impl->file) hr = RO_E_CLOSED;
    else if (!impl->read_only && !FlushFileBuffers(impl->file)) hr = HRESULT_FROM_WIN32( GetLastError() );
    ReleaseSRWLockExclusive( &impl->file_lock );
    return hr;
}

static HRESULT file_stream_flush_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct memory_stream *impl = impl_from_IOutputStream( (IOutputStream *)invoker );
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    hr = file_stream_flush( impl );
    if (SUCCEEDED(hr))
    {
        result->vt = VT_BOOL;
        result->boolVal = VARIANT_TRUE;
    }
    return hr;
}

static HRESULT WINAPI memory_stream_output_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct memory_stream *impl = impl_from_IOutputStream( iface );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (impl->read_only) return E_ACCESSDENIED;
    if (stream_is_closed(impl)) return RO_E_CLOSED;
    if (!impl->file_backed) return E_NOTIMPL;
    return async_operation_boolean_create( (IUnknown *)iface, NULL, file_stream_flush_async, operation );
}

static const struct IOutputStreamVtbl memory_stream_output_vtbl =
{
    /* IUnknown methods */
    memory_stream_output_QueryInterface,
    memory_stream_output_AddRef,
    memory_stream_output_Release,
    /* IInspectable methods */
    memory_stream_output_GetIids,
    memory_stream_output_GetRuntimeClassName,
    memory_stream_output_GetTrustLevel,
    /* IOutputStream methods */
    memory_stream_output_WriteAsync,
    memory_stream_output_FlushAsync,
};

DEFINE_IINSPECTABLE(memory_stream_content, IContentTypeProvider, struct memory_stream, IRandomAccessStream_iface)
static HRESULT WINAPI memory_stream_content_get_ContentType(IContentTypeProvider *iface, HSTRING *out)
{
    static const WCHAR type[] = L"application/octet-stream";
    if (!out) return E_POINTER;
    return WindowsCreateString(type, ARRAY_SIZE(type) - 1, out);
}
static const IContentTypeProviderVtbl memory_stream_content_vtbl =
{
    memory_stream_content_QueryInterface, memory_stream_content_AddRef, memory_stream_content_Release,
    memory_stream_content_GetIids, memory_stream_content_GetRuntimeClassName,
    memory_stream_content_GetTrustLevel, memory_stream_content_get_ContentType
};

static HRESULT memory_stream_create( IRandomAccessStream **out )
{
    struct memory_stream *impl;

    TRACE( "out %p.\n", out );

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        *out = NULL;
        return E_OUTOFMEMORY;
    }

    impl->ref = 1;
    impl->IRandomAccessStream_iface.lpVtbl = &memory_stream_random_access_vtbl;
    impl->IInputStream_iface.lpVtbl = &memory_stream_input_vtbl;
    impl->IOutputStream_iface.lpVtbl = &memory_stream_output_vtbl;
    impl->IClosable_iface.lpVtbl = &memory_stream_closable_vtbl;
    impl->IContentTypeProvider_iface.lpVtbl = &memory_stream_content_vtbl;

    *out = &impl->IRandomAccessStream_iface;
    return S_OK;
}

static struct memory_stream *impl_from_file_IStream(IStream *iface)
{
    return CONTAINING_RECORD(iface, struct memory_stream, IStream_iface);
}

static HRESULT WINAPI file_stream_QueryInterface(IStream *iface, REFIID iid, void **out)
{
    return IRandomAccessStream_QueryInterface(&impl_from_file_IStream(iface)->IRandomAccessStream_iface, iid, out);
}

static ULONG WINAPI file_stream_AddRef(IStream *iface)
{
    return IRandomAccessStream_AddRef(&impl_from_file_IStream(iface)->IRandomAccessStream_iface);
}

static ULONG WINAPI file_stream_Release(IStream *iface)
{
    return IRandomAccessStream_Release(&impl_from_file_IStream(iface)->IRandomAccessStream_iface);
}

static HRESULT WINAPI file_stream_Read(IStream *iface, void *data, ULONG count, ULONG *read)
{
    DWORD length;
    HRESULT hr;

    if (read) *read = 0;
    if (!data && count) return STG_E_INVALIDPOINTER;
    hr = file_stream_transfer(impl_from_file_IStream(iface), data, count, FALSE, &length);
    if (read) *read = length;
    if (FAILED(hr)) return hr;
    return length == count ? S_OK : S_FALSE;
}

static HRESULT WINAPI file_stream_Write(IStream *iface, const void *data, ULONG count, ULONG *written)
{
    struct memory_stream *impl = impl_from_file_IStream(iface);
    DWORD length;
    HRESULT hr;

    if (written) *written = 0;
    if (!data && count) return STG_E_INVALIDPOINTER;
    if (impl->read_only) return STG_E_ACCESSDENIED;
    hr = file_stream_transfer(impl, (BYTE *)data, count, TRUE, &length);
    if (written) *written = length;
    return hr;
}

static HRESULT WINAPI file_stream_Seek(IStream *iface, LARGE_INTEGER offset, DWORD origin, ULARGE_INTEGER *position)
{
    struct memory_stream *impl = impl_from_file_IStream(iface);
    LARGE_INTEGER size;
    UINT64 base = 0, distance;
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&impl->file_lock);
    if (!impl->file) hr = RO_E_CLOSED;
    else if (origin == STREAM_SEEK_CUR) base = impl->pos;
    else if (origin == STREAM_SEEK_END)
    {
        if (GetFileSizeEx(impl->file, &size)) base = size.QuadPart;
        else hr = HRESULT_FROM_WIN32(GetLastError());
    }
    else if (origin != STREAM_SEEK_SET) hr = STG_E_INVALIDFUNCTION;

    if (SUCCEEDED(hr))
    {
        distance = offset.QuadPart < 0 ? 0 - (UINT64)offset.QuadPart : offset.QuadPart;
        if (offset.QuadPart < 0 ? distance > base : distance > MAXLONGLONG - base)
            hr = STG_E_INVALIDFUNCTION;
        else
        {
            impl->pos = base + offset.QuadPart;
            if (position) position->QuadPart = impl->pos;
        }
    }
    ReleaseSRWLockExclusive(&impl->file_lock);
    return hr;
}

static HRESULT WINAPI file_stream_SetSize(IStream *iface, ULARGE_INTEGER size)
{
    struct memory_stream *impl = impl_from_file_IStream(iface);

    if (impl->read_only) return STG_E_ACCESSDENIED;
    return IRandomAccessStream_put_Size(&impl->IRandomAccessStream_iface, size.QuadPart);
}

static HRESULT WINAPI file_stream_CopyTo(IStream *iface, IStream *dest, ULARGE_INTEGER count,
        ULARGE_INTEGER *read, ULARGE_INTEGER *written)
{
    UINT64 total_read = 0, total_written = 0;
    BYTE buffer[8192];
    HRESULT hr = S_OK;

    if (!dest) return STG_E_INVALIDPOINTER;
    while (count.QuadPart > total_read)
    {
        ULONG actual, copied = 0;
        ULONG size = min(count.QuadPart - total_read, sizeof(buffer));

        hr = file_stream_Read(iface, buffer, size, &actual);
        total_read += actual;
        if (FAILED(hr) || !actual) break;
        hr = IStream_Write(dest, buffer, actual, &copied);
        total_written += copied;
        if (FAILED(hr)) break;
        if (copied != actual)
        {
            hr = STG_E_MEDIUMFULL;
            break;
        }
    }
    if (read) read->QuadPart = total_read;
    if (written) written->QuadPart = total_written;
    return hr;
}

static HRESULT WINAPI file_stream_Commit(IStream *iface, DWORD flags)
{
    return file_stream_flush( impl_from_file_IStream(iface) );
}

static HRESULT WINAPI file_stream_Revert(IStream *iface)
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI file_stream_LockRegion(IStream *iface, ULARGE_INTEGER offset, ULARGE_INTEGER count, DWORD type)
{
    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI file_stream_Stat(IStream *iface, STATSTG *stat, DWORD flags)
{
    struct memory_stream *impl = impl_from_file_IStream(iface);
    HRESULT hr;

    if (!stat) return STG_E_INVALIDPOINTER;
    memset(stat, 0, sizeof(*stat));
    if (FAILED(hr = IRandomAccessStream_get_Size(&impl->IRandomAccessStream_iface, &stat->cbSize.QuadPart))) return hr;
    stat->type = STGTY_STREAM;
    stat->grfMode = impl->read_only ? STGM_READ : STGM_READWRITE;
    return S_OK;
}

static HRESULT WINAPI file_stream_Clone(IStream *iface, IStream **out)
{
    IRandomAccessStream *copy;
    HRESULT hr;

    if (!out) return STG_E_INVALIDPOINTER;
    *out = NULL;
    if (FAILED(hr = IRandomAccessStream_CloneStream(&impl_from_file_IStream(iface)->IRandomAccessStream_iface, &copy)))
        return hr;
    hr = IRandomAccessStream_QueryInterface(copy, &IID_IStream, (void **)out);
    IRandomAccessStream_Release(copy);
    return hr;
}

static const IStreamVtbl file_stream_vtbl =
{
    file_stream_QueryInterface, file_stream_AddRef, file_stream_Release, file_stream_Read, file_stream_Write,
    file_stream_Seek, file_stream_SetSize, file_stream_CopyTo, file_stream_Commit, file_stream_Revert,
    file_stream_LockRegion, file_stream_LockRegion, file_stream_Stat, file_stream_Clone,
};

HRESULT file_stream_create( HANDLE file, BOOL writable, IRandomAccessStream **out )
{
    struct memory_stream *impl;
    HRESULT hr;

    if (FAILED(hr = memory_stream_create(out))) return hr;
    impl = impl_from_IRandomAccessStream( *out );
    if (FAILED(hr = CoCreateFreeThreadedMarshaler((IUnknown *)*out, &impl->marshaler)))
    {
        IRandomAccessStream_Release( *out );
        *out = NULL;
        return hr;
    }
    InitializeSRWLock( &impl->file_lock );
    impl->file = file;
    impl->IStream_iface.lpVtbl = &file_stream_vtbl;
    impl->file_backed = TRUE;
    impl->read_only = !writable;
    return S_OK;
}

struct memory_stream_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct memory_stream_factory *impl_memory_stream_factory_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct memory_stream_factory, IActivationFactory_iface );
}

static HRESULT STDMETHODCALLTYPE memory_stream_activation_factory_QueryInterface( IActivationFactory *iface, REFIID iid,
        void **out )
{
    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown )
            || IsEqualGUID( iid, &IID_IInspectable )
            || IsEqualGUID( iid, &IID_IAgileObject )
            || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        IUnknown_AddRef( iface );
        *out = iface;
        return S_OK;
    }

    WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE memory_stream_activation_factory_AddRef( IActivationFactory *iface )
{
    struct memory_stream_factory *impl = impl_memory_stream_factory_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG STDMETHODCALLTYPE memory_stream_activation_factory_Release( IActivationFactory *iface )
{
    struct memory_stream_factory *impl = impl_memory_stream_factory_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT STDMETHODCALLTYPE memory_stream_activation_factory_GetIids( IActivationFactory *iface, ULONG *iid_count,
        IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE memory_stream_activation_factory_GetRuntimeClassName( IActivationFactory *iface,
        HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE memory_stream_activation_factory_GetTrustLevel( IActivationFactory *iface,
        TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE memory_stream_activation_factory_ActivateInstance( IActivationFactory *iface,
        IInspectable **instance )
{
    IRandomAccessStream *out;
    HRESULT hr;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    *instance = NULL;

    if (SUCCEEDED(hr = memory_stream_create( &out )))
    {
        hr = IRandomAccessStream_QueryInterface( out, &IID_IInspectable, (void **)instance );
        IRandomAccessStream_Release( out );
        if (SUCCEEDED(hr))
            TRACE( "created InMemoryRandomAccessStream %p.\n", *instance );
    }

    return hr;
}

static const struct IActivationFactoryVtbl memory_stream_activation_factory_vtbl =
{
    memory_stream_activation_factory_QueryInterface,
    memory_stream_activation_factory_AddRef,
    memory_stream_activation_factory_Release,
    /* IInspectable methods */
    memory_stream_activation_factory_GetIids,
    memory_stream_activation_factory_GetRuntimeClassName,
    memory_stream_activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    memory_stream_activation_factory_ActivateInstance,
};

struct memory_stream_factory memory_stream_factory =
{
    {&memory_stream_activation_factory_vtbl},
    1
};

IActivationFactory *memory_stream_activation_factory = &memory_stream_factory.IActivationFactory_iface;
