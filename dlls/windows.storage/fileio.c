/* Windows.Storage file reading support.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#define WIDL_using_Windows_Storage_FileProperties
#include "private.h"
#include "windows.storage.fileproperties.h"
#include "roapi.h"
#include <stdlib.h>
#include <stdio.h>
WINE_DEFAULT_DEBUG_CHANNEL(storage);

struct storage_file { IStorageFile file; IStorageItem item; IRandomAccessStreamReference stream_reference; LONG ref; HSTRING path; DWORD creation; BOOL generate_unique_name; BOOL read_only; };
static struct storage_file *impl_from_file( IStorageFile *iface ) { return CONTAINING_RECORD(iface, struct storage_file, file); }
static HRESULT WINAPI file_QueryInterface( IStorageFile *iface, REFIID iid, void **out )
{
    struct storage_file *file = impl_from_file(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorageFile)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IStorageItem)) *out = &file->item;
    else if (IsEqualGUID(iid, &IID_IRandomAccessStreamReference)) *out = &file->stream_reference;
    if (!*out) return E_NOINTERFACE;
    IStorageFile_AddRef(iface); return S_OK;
}
static ULONG WINAPI file_AddRef( IStorageFile *iface ) { return InterlockedIncrement(&impl_from_file(iface)->ref); }
static ULONG WINAPI file_Release( IStorageFile *iface )
{ struct storage_file *file = impl_from_file(iface); ULONG ref = InterlockedDecrement(&file->ref); if (!ref) { WindowsDeleteString(file->path); free(file); } return ref; }
static HRESULT WINAPI file_GetIids( IStorageFile *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI file_GetRuntimeClassName( IStorageFile *iface, HSTRING *name )
{ static const WCHAR class_name[] = L"Windows.Storage.StorageFile"; if (!name) return E_POINTER; return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name); }
static HRESULT WINAPI file_GetTrustLevel( IStorageFile *iface, TrustLevel *level ) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI file_get_FileType( IStorageFile *iface, HSTRING *value ) { return E_NOTIMPL; }
static HRESULT WINAPI file_get_ContentType( IStorageFile *iface, HSTRING *value ) { return E_NOTIMPL; }
static HRESULT file_open( IUnknown *invoker, PROPVARIANT *result, BOOL writable )
{
    struct storage_file *file = impl_from_file( (IStorageFile *)invoker );
    IRandomAccessStream *stream;
    DWORD access = GENERIC_READ | (writable ? GENERIC_WRITE : 0);
    HANDLE handle;
    HRESULT hr;

    if (writable && file->read_only) return E_ACCESSDENIED;
    handle = CreateFileW( WindowsGetStringRawBuffer(file->path, NULL), access,
                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (handle == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32( GetLastError() );
    hr = file_stream_create( handle, writable, &stream );
    if (FAILED(hr)) CloseHandle( handle );
    if (FAILED(hr)) return hr;
    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)stream;
    return S_OK;
}

static HRESULT file_open_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    return called_async ? file_open( invoker, result, FALSE ) : STATUS_PENDING;
}

static HRESULT file_open_read_write_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    return called_async ? file_open( invoker, result, TRUE ) : STATUS_PENDING;
}

static HRESULT WINAPI file_OpenAsync( IStorageFile *iface, FileAccessMode mode, IAsyncOperation_IRandomAccessStream **out )
{
    async_operation_callback callback;

    if (!out) return E_POINTER;
    *out = NULL;
    if (mode == FileAccessMode_Read)
        callback = file_open_async;
    else if (mode == FileAccessMode_ReadWrite)
        callback = file_open_read_write_async;
    else
        return E_INVALIDARG;
    return async_operation_inspectable_create( &IID_IAsyncOperation_IRandomAccessStream, (IUnknown *)iface, NULL,
                                             callback, (IAsyncOperation_IInspectable **)out );
}

static HRESULT WINAPI file_OpenTransactedWriteAsync( IStorageFile *iface, IAsyncOperation_StorageStreamTransaction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_CopyOverloadDefaultNameAndOptions( IStorageFile *iface, IStorageFolder *folder, IAsyncOperation_StorageFile **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_CopyOverloadDefaultOptions( IStorageFile *iface, IStorageFolder *folder, HSTRING name, IAsyncOperation_StorageFile **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_CopyOverload( IStorageFile *iface, IStorageFolder *folder, HSTRING name, NameCollisionOption option, IAsyncOperation_StorageFile **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_CopyAndReplaceAsync( IStorageFile *iface, IStorageFile *file, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_MoveOverloadDefaultNameAndOptions( IStorageFile *iface, IStorageFolder *folder, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_MoveOverloadDefaultOptions( IStorageFile *iface, IStorageFolder *folder, HSTRING name, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_MoveOverload( IStorageFile *iface, IStorageFolder *folder, HSTRING name, NameCollisionOption option, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI file_MoveAndReplaceAsync( IStorageFile *iface, IStorageFile *file, IAsyncAction **out ) { return E_NOTIMPL; }
static const IStorageFileVtbl file_vtbl = {file_QueryInterface, file_AddRef, file_Release, file_GetIids, file_GetRuntimeClassName, file_GetTrustLevel,
    file_get_FileType, file_get_ContentType, file_OpenAsync, file_OpenTransactedWriteAsync,
    file_CopyOverloadDefaultNameAndOptions, file_CopyOverloadDefaultOptions, file_CopyOverload, file_CopyAndReplaceAsync,
    file_MoveOverloadDefaultNameAndOptions, file_MoveOverloadDefaultOptions, file_MoveOverload, file_MoveAndReplaceAsync};
DEFINE_IINSPECTABLE_( item, IStorageItem, struct storage_file, impl_from_item, item, &impl->file )
static HRESULT WINAPI item_RenameAsyncOverloadDefaultOptions( IStorageItem *iface, HSTRING name, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI item_RenameAsync( IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI item_DeleteAsyncOverloadDefaultOptions( IStorageItem *iface, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI item_DeleteAsync( IStorageItem *iface, StorageDeleteOption option, IAsyncAction **out ) { return E_NOTIMPL; }
struct basic_properties
{
    IBasicProperties iface;
    LONG ref;
    UINT64 size;
    DateTime modified;
};

static struct basic_properties *impl_from_basic_properties( IBasicProperties *iface )
{
    return CONTAINING_RECORD( iface, struct basic_properties, iface );
}

static ULONG WINAPI basic_properties_AddRef( IBasicProperties *iface )
{
    return InterlockedIncrement( &impl_from_basic_properties(iface)->ref );
}

static HRESULT WINAPI basic_properties_QueryInterface( IBasicProperties *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IBasicProperties)) return E_NOINTERFACE;
    *out = iface;
    IBasicProperties_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI basic_properties_Release( IBasicProperties *iface )
{
    struct basic_properties *properties = impl_from_basic_properties( iface );
    ULONG ref = InterlockedDecrement( &properties->ref );
    if (!ref) free( properties );
    return ref;
}

static HRESULT WINAPI basic_properties_GetIids( IBasicProperties *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IBasicProperties;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI basic_properties_GetRuntimeClassName( IBasicProperties *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.Storage.FileProperties.BasicProperties";
    return WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, name );
}

static HRESULT WINAPI basic_properties_GetTrustLevel( IBasicProperties *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI basic_properties_get_Size( IBasicProperties *iface, UINT64 *out )
{
    if (!out) return E_POINTER;
    *out = impl_from_basic_properties(iface)->size;
    return S_OK;
}

static HRESULT WINAPI basic_properties_get_DateModified( IBasicProperties *iface, DateTime *out )
{
    if (!out) return E_POINTER;
    *out = impl_from_basic_properties(iface)->modified;
    return S_OK;
}

static const IBasicPropertiesVtbl basic_properties_vtbl =
{
    basic_properties_QueryInterface,
    basic_properties_AddRef,
    basic_properties_Release,
    basic_properties_GetIids,
    basic_properties_GetRuntimeClassName,
    basic_properties_GetTrustLevel,
    basic_properties_get_Size,
    basic_properties_get_DateModified,
    basic_properties_get_DateModified, /* ItemDate falls back to the last write time. */
};

static HRESULT file_basic_properties_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_file *file = impl_from_file( (IStorageFile *)invoker );
    WIN32_FILE_ATTRIBUTE_DATA data;
    struct basic_properties *properties;

    if (!called_async) return STATUS_PENDING;
    if (!GetFileAttributesExW( WindowsGetStringRawBuffer(file->path, NULL), GetFileExInfoStandard, &data ))
        return HRESULT_FROM_WIN32( GetLastError() );
    if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    if (!(properties = malloc(sizeof(*properties)))) return E_OUTOFMEMORY;
    properties->iface.lpVtbl = &basic_properties_vtbl;
    properties->ref = 1;
    properties->size = ((UINT64)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    properties->modified.UniversalTime = ((UINT64)data.ftLastWriteTime.dwHighDateTime << 32) |
        data.ftLastWriteTime.dwLowDateTime;
    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)&properties->iface;
    return S_OK;
}

static HRESULT WINAPI item_GetBasicPropertiesAsync( IStorageItem *iface, IAsyncOperation_BasicProperties **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return async_operation_inspectable_create( &IID_IAsyncOperation_BasicProperties,
            (IUnknown *)&impl_from_item(iface)->file, NULL, file_basic_properties_async, (IAsyncOperation_IInspectable **)out );
}
static HRESULT WINAPI item_get_Name( IStorageItem *iface, HSTRING *out )
{
    const WCHAR *path = WindowsGetStringRawBuffer(impl_from_item(iface)->path, NULL), *name = wcsrchr(path, '\\');
    if (!out) return E_POINTER;
    if (!name) name = path; else ++name;
    return WindowsCreateString(name, wcslen(name), out);
}
static HRESULT WINAPI item_get_Path( IStorageItem *iface, HSTRING *out ) { if (!out) return E_POINTER; return WindowsDuplicateString(impl_from_item(iface)->path, out); }
static HRESULT WINAPI item_get_Attributes( IStorageItem *iface, FileAttributes *out ) { return E_NOTIMPL; }
static HRESULT WINAPI item_get_DateCreated( IStorageItem *iface, DateTime *out ) { return E_NOTIMPL; }
static HRESULT WINAPI item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *out ) { if (!out) return E_POINTER; *out = !!(type & StorageItemTypes_File); return S_OK; }
static const IStorageItemVtbl item_vtbl = {item_QueryInterface, item_AddRef, item_Release, item_GetIids, item_GetRuntimeClassName,
    item_GetTrustLevel, item_RenameAsyncOverloadDefaultOptions, item_RenameAsync, item_DeleteAsyncOverloadDefaultOptions,
    item_DeleteAsync, item_GetBasicPropertiesAsync, item_get_Name, item_get_Path, item_get_Attributes, item_get_DateCreated, item_IsOfType};

DEFINE_IINSPECTABLE_(file_reference, IRandomAccessStreamReference, struct storage_file,
    impl_from_file_reference, stream_reference, &impl->file)
static HRESULT file_open_read_async(IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async)
{
    IUnknown *stream;
    HRESULT hr = file_open_async(invoker, param, result, called_async);
    if (hr != S_OK) return hr;
    stream = result->punkVal;
    result->punkVal = NULL;
    hr = IUnknown_QueryInterface(stream, &IID_IRandomAccessStreamWithContentType, (void **)&result->punkVal);
    IUnknown_Release(stream);
    return hr;
}
static HRESULT WINAPI file_reference_OpenReadAsync(IRandomAccessStreamReference *iface,
    IAsyncOperation_IRandomAccessStreamWithContentType **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return async_operation_inspectable_create(&IID_IAsyncOperation_IRandomAccessStreamWithContentType,
        (IUnknown *)&impl_from_file_reference(iface)->file, NULL, file_open_read_async,
        (IAsyncOperation_IInspectable **)out);
}
static const IRandomAccessStreamReferenceVtbl file_reference_vtbl =
{
    file_reference_QueryInterface, file_reference_AddRef, file_reference_Release,
    file_reference_GetIids, file_reference_GetRuntimeClassName, file_reference_GetTrustLevel,
    file_reference_OpenReadAsync
};

static HRESULT file_exists_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_file *file = impl_from_file((IStorageFile *)invoker);
    DWORD attributes;
    if (!called_async) return STATUS_PENDING;
    attributes = GetFileAttributesW(WindowsGetStringRawBuffer(file->path, NULL));
    TRACE("path %s attributes %#lx error %lu\n", debugstr_hstring(file->path), attributes, GetLastError());
    if (attributes == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(GetLastError());
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    result->vt = VT_UNKNOWN; result->punkVal = (IUnknown *)&file->file; IStorageFile_AddRef(&file->file); return S_OK;
}
static DWORD create_file( const WCHAR *path, DWORD disposition )
{
    HANDLE handle = CreateFileW( path, disposition == OPEN_ALWAYS ? 0 : GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL );

    if (handle == INVALID_HANDLE_VALUE) return GetLastError();
    CloseHandle( handle );
    return ERROR_SUCCESS;
}

BOOL storage_name_collision( DWORD error )
{
    return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS;
}

HRESULT storage_create_unique_path( HSTRING *path, UINT32 stem, DWORD (*create)(const WCHAR *) )
{
    UINT32 length, suffix;
    const WCHAR *original = WindowsGetStringRawBuffer( *path, &length );
    WCHAR *candidate;
    HSTRING resolved;
    DWORD error;
    HRESULT hr = HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );

    /* Reserve space for a parenthesized UINT32 and a terminating NUL. */
    if (length > 32767) return HRESULT_FROM_WIN32( ERROR_FILENAME_EXCED_RANGE );
    if (!(candidate = malloc((length + 14) * sizeof(*candidate)))) return E_OUTOFMEMORY;
    memcpy( candidate, original, stem * sizeof(*candidate) );
    for (suffix = 2; suffix; ++suffix)
    {
        UINT32 count = swprintf( candidate + stem, 14, L" (%u)", suffix );

        if (count > 32767 - length)
        {
            hr = HRESULT_FROM_WIN32( ERROR_FILENAME_EXCED_RANGE );
            break;
        }
        memcpy( candidate + stem + count, original + stem, (length - stem + 1) * sizeof(*candidate) );
        if (FAILED(hr = WindowsCreateString(candidate, length + count, &resolved))) break;
        error = create( candidate );
        if (!error)
        {
            WindowsDeleteString( *path );
            *path = resolved;
            break;
        }
        WindowsDeleteString( resolved );
        hr = HRESULT_FROM_WIN32( error );
        if (!storage_name_collision(error)) break;
    }
    free( candidate );
    return hr;
}

static DWORD create_new_file( const WCHAR *path )
{
    return create_file( path, CREATE_NEW );
}

static HRESULT create_unique_file( struct storage_file *file )
{
    const WCHAR *path = WindowsGetStringRawBuffer( file->path, NULL ), *name, *ext;
    const WCHAR *slash = wcsrchr( path, '/' ), *backslash = wcsrchr( path, '\\' );

    name = !backslash || (slash && slash > backslash) ? slash : backslash;
    name = name ? name + 1 : path;
    if (!(ext = wcsrchr(name, '.')) || ext == name) ext = path + wcslen( path );
    return storage_create_unique_path( &file->path, ext - path, create_new_file );
}

static HRESULT file_create_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_file *file = impl_from_file( (IStorageFile *)invoker );
    DWORD error;
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    error = create_file( WindowsGetStringRawBuffer(file->path, NULL), file->creation );
    if (error)
    {
        if (!file->generate_unique_name || !storage_name_collision(error)) return HRESULT_FROM_WIN32( error );
        if (FAILED(hr = create_unique_file(file))) return hr;
    }
    result->vt = VT_UNKNOWN;
    result->punkVal = invoker;
    IUnknown_AddRef( invoker );
    return S_OK;
}

HRESULT storage_file_from_path( HSTRING path, BOOL read_only, IStorageFile **out )
{
    struct storage_file *file;
    HRESULT hr;

    if (!path || !out) return E_INVALIDARG;
    *out = NULL;
    if (!(file = calloc(1, sizeof(*file)))) return E_OUTOFMEMORY;
    file->file.lpVtbl = &file_vtbl;
    file->item.lpVtbl = &item_vtbl;
    file->stream_reference.lpVtbl = &file_reference_vtbl;
    file->ref = 1;
    file->read_only = read_only;
    if (FAILED(hr = WindowsDuplicateString(path, &file->path)))
    {
        free( file );
        return hr;
    }
    *out = &file->file;
    return S_OK;
}

static HRESULT storage_file_from_path_async( HSTRING path, BOOL read_only, DWORD creation, BOOL generate_unique_name,
                                             IAsyncOperation_StorageFile **out )
{
    IStorageFile *file;
    struct storage_file *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = storage_file_from_path(path, read_only, &file))) return hr;
    impl = impl_from_file( file );
    impl->creation = creation;
    impl->generate_unique_name = generate_unique_name;
    hr = async_operation_inspectable_create( &IID_IAsyncOperation_StorageFile, (IUnknown *)file, NULL,
            creation == OPEN_EXISTING ? file_exists_async : file_create_async, (IAsyncOperation_IInspectable **)out );
    IStorageFile_Release( file );
    return hr;
}

HRESULT storage_file_get_async( HSTRING path, BOOL read_only, IAsyncOperation_StorageFile **out )
{
    return storage_file_from_path_async( path, read_only, OPEN_EXISTING, FALSE, out );
}

HRESULT WINAPI __wine_storage_file_from_path_async( HSTRING path, IAsyncOperation_StorageFile **out )
{
    return storage_file_get_async( path, FALSE, out );
}

HRESULT storage_file_create_async( HSTRING path, CreationCollisionOption options, IAsyncOperation_StorageFile **out )
{
    switch (options)
    {
    case CreationCollisionOption_ReplaceExisting:
        return storage_file_from_path_async( path, FALSE, CREATE_ALWAYS, FALSE, out );
    case CreationCollisionOption_FailIfExists:
        return storage_file_from_path_async( path, FALSE, CREATE_NEW, FALSE, out );
    case CreationCollisionOption_OpenIfExists:
        return storage_file_from_path_async( path, FALSE, OPEN_ALWAYS, FALSE, out );
    case CreationCollisionOption_GenerateUniqueName:
        return storage_file_from_path_async( path, FALSE, CREATE_NEW, TRUE, out );
    default:
        return E_INVALIDARG;
    }
}

static HRESULT item_exists_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_file *file = impl_from_file((IStorageFile *)invoker);
    DWORD attributes;
    if (!called_async) return STATUS_PENDING;
    attributes = GetFileAttributesW(WindowsGetStringRawBuffer(file->path, NULL));
    TRACE("path %s attributes %#lx error %lu\n", debugstr_hstring(file->path), attributes, GetLastError());
    if (attributes == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(GetLastError());
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) return E_NOTIMPL;
    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)&file->item;
    IStorageItem_AddRef(&file->item);
    return S_OK;
}
HRESULT WINAPI __wine_storage_item_from_path_async( HSTRING path, IAsyncOperation_IStorageItem **out )
{
    struct storage_file *file;
    HRESULT hr;
    if (!path || !out) return E_INVALIDARG;
    *out = NULL;
    if (!(file = calloc(1, sizeof(*file)))) return E_OUTOFMEMORY;
    file->file.lpVtbl = &file_vtbl; file->item.lpVtbl = &item_vtbl; file->stream_reference.lpVtbl = &file_reference_vtbl; file->ref = 1;
    if (SUCCEEDED(hr = WindowsDuplicateString(path, &file->path)))
        hr = async_operation_inspectable_create(&IID_IAsyncOperation_IStorageItem, (IUnknown *)&file->file, NULL,
                item_exists_async, (IAsyncOperation_IInspectable **)out);
    IStorageFile_Release(&file->file);
    return hr;
}

static HRESULT read_buffer_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    IStorageItem *item;
    IBufferFactory *factory;
    IActivationFactory *activation;
    IBufferByteAccess *access;
    IBuffer *buffer;
    HSTRING path, name;
    HANDLE handle;
    LARGE_INTEGER size;
    BYTE *bytes;
    DWORD read, total = 0;
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    if (FAILED(hr = IUnknown_QueryInterface(invoker, &IID_IStorageItem, (void **)&item))) return hr;
    hr = IStorageItem_get_Path(item, &path);
    IStorageItem_Release(item);
    if (FAILED(hr)) return hr;
    handle = CreateFileW(WindowsGetStringRawBuffer(path, NULL), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    WindowsDeleteString(path);
    if (handle == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    if (!GetFileSizeEx(handle, &size)) { hr = HRESULT_FROM_WIN32(GetLastError()); goto done; }
    if (size.QuadPart > 0xffffffffu) { hr = E_OUTOFMEMORY; goto done; }
    hr = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(hr)) goto done;
    hr = WindowsCreateString(L"Windows.Storage.Streams.Buffer", 30, &name);
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory(name, &IID_IActivationFactory, (void **)&activation);
        WindowsDeleteString(name);
        if (SUCCEEDED(hr))
        {
            hr = IActivationFactory_QueryInterface(activation, &IID_IBufferFactory, (void **)&factory);
            IActivationFactory_Release(activation);
            if (SUCCEEDED(hr))
            {
                hr = IBufferFactory_Create(factory, size.LowPart, &buffer);
                IBufferFactory_Release(factory);
                if (SUCCEEDED(hr))
                {
                    hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access);
                    if (SUCCEEDED(hr))
                    {
                        hr = IBufferByteAccess_Buffer(access, &bytes);
                        if (SUCCEEDED(hr))
                        {
                            while (total < size.LowPart)
                            {
                                if (!ReadFile(handle, bytes + total, size.LowPart - total, &read, NULL))
                                { hr = HRESULT_FROM_WIN32(GetLastError()); break; }
                                if (!read) { hr = HRESULT_FROM_WIN32(ERROR_HANDLE_EOF); break; }
                                total += read;
                            }
                            if (SUCCEEDED(hr)) hr = IBuffer_put_Length(buffer, total);
                        }
                        IBufferByteAccess_Release(access);
                    }
                    if (SUCCEEDED(hr)) { result->vt = VT_UNKNOWN; result->punkVal = (IUnknown *)buffer; }
                    else IBuffer_Release(buffer);
                }
            }
        }
    }
    RoUninitialize();
done:
    CloseHandle(handle);
    return hr;
}

struct fileio_statics { IActivationFactory activation; IFileIOStatics statics; LONG ref; };
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct fileio_statics *factory = CONTAINING_RECORD(iface, struct fileio_statics, activation);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IFileIOStatics)) *out = &factory->statics;
    if (!*out) return E_NOINTERFACE; IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement(&CONTAINING_RECORD(iface, struct fileio_statics, activation)->ref); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement(&CONTAINING_RECORD(iface, struct fileio_statics, activation)->ref); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance};
DEFINE_IINSPECTABLE_( statics, IFileIOStatics, struct fileio_statics, impl_from_statics, statics, &impl->activation )
static HRESULT WINAPI statics_ReadTextAsync( IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_HSTRING **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_ReadTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, UnicodeEncoding encoding, IAsyncOperation_HSTRING **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_WriteTextAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_WriteTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, UnicodeEncoding encoding, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_AppendTextAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_AppendTextWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, HSTRING contents, UnicodeEncoding encoding, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_ReadLinesAsync( IFileIOStatics *iface, IStorageFile *file, IInspectable **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_ReadLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, UnicodeEncoding encoding, IInspectable **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_WriteLinesAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_WriteLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, UnicodeEncoding encoding, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_AppendLinesAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_AppendLinesWithEncodingAsync( IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines, UnicodeEncoding encoding, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_ReadBufferAsync( IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_IBuffer **out )
{
    if (!file || !out) return E_INVALIDARG;
    return async_operation_inspectable_create(&IID_IAsyncOperation_IBuffer, (IUnknown *)file, NULL, read_buffer_async, (IAsyncOperation_IInspectable **)out);
}
static HRESULT WINAPI statics_WriteBufferAsync( IFileIOStatics *iface, IStorageFile *file, IBuffer *buffer, IAsyncAction **out ) { return E_NOTIMPL; }
static HRESULT WINAPI statics_WriteBytesAsync( IFileIOStatics *iface, IStorageFile *file, UINT32 size, BYTE *buffer, IAsyncAction **out ) { return E_NOTIMPL; }
static const IFileIOStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel, statics_ReadTextAsync, statics_ReadTextWithEncodingAsync,
    statics_WriteTextAsync, statics_WriteTextWithEncodingAsync, statics_AppendTextAsync, statics_AppendTextWithEncodingAsync,
    statics_ReadLinesAsync, statics_ReadLinesWithEncodingAsync, statics_WriteLinesAsync, statics_WriteLinesWithEncodingAsync,
    statics_AppendLinesAsync, statics_AppendLinesWithEncodingAsync, statics_ReadBufferAsync, statics_WriteBufferAsync, statics_WriteBytesAsync};
static struct fileio_statics factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *fileio_factory = &factory.activation;
