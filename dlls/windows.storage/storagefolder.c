/* Windows.Storage.StorageFolder filesystem support.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
#include "winternl.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(storage);

struct storage_folder
{
    IStorageFolder iface;
    IStorageFolder2 folder2;
    IStorageItem item;
    LONG ref;
    HSTRING path;
    CreationCollisionOption collision;
    BOOL read_only;
};

static const WCHAR folder_name[] = L"Windows.Storage.StorageFolder";

static struct storage_folder *impl_from_storage_folder( IStorageFolder *iface )
{
    return CONTAINING_RECORD( iface, struct storage_folder, iface );
}

static HRESULT WINAPI folder_QueryInterface( IStorageFolder *iface, REFIID iid, void **out )
{
    struct storage_folder *folder = impl_from_storage_folder(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorageFolder)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IStorageFolder2)) *out = &folder->folder2;
    else if (IsEqualGUID(iid, &IID_IStorageItem)) *out = &folder->item;
    if (!*out) return E_NOINTERFACE;
    IStorageFolder_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI folder_AddRef( IStorageFolder *iface )
{
    return InterlockedIncrement( &impl_from_storage_folder(iface)->ref );
}

static ULONG WINAPI folder_Release( IStorageFolder *iface )
{
    struct storage_folder *folder = impl_from_storage_folder(iface);
    ULONG ref = InterlockedDecrement( &folder->ref );
    if (!ref)
    {
        WindowsDeleteString( folder->path );
        free( folder );
    }
    return ref;
}

static HRESULT WINAPI folder_GetIids( IStorageFolder *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(3 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IStorageFolder;
    (*iids)[1] = IID_IStorageItem;
    (*iids)[2] = IID_IStorageFolder2;
    *count = 3;
    return S_OK;
}

static HRESULT WINAPI folder_GetRuntimeClassName( IStorageFolder *iface, HSTRING *out )
{
    return WindowsCreateString( folder_name, ARRAY_SIZE(folder_name) - 1, out );
}

static HRESULT WINAPI folder_GetTrustLevel( IStorageFolder *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT storage_folder_from_path( HSTRING path, BOOL read_only, IStorageFolder **out );
static HRESULT storage_folder_from_path_async( HSTRING path, BOOL read_only, IAsyncOperation_StorageFolder **out );
static HRESULT storage_folder_create_async( HSTRING path, CreationCollisionOption collision,
                                            IAsyncOperation_StorageFolder **out );

static HRESULT folder_join_path( IStorageFolder *iface, const WCHAR *child, UINT32 child_length, HSTRING *out )
{
    const WCHAR *root;
    UINT32 root_length, length;
    BOOL separator;
    WCHAR *path;
    HRESULT hr;

    root = WindowsGetStringRawBuffer( impl_from_storage_folder(iface)->path, &root_length );
    separator = root_length && root[root_length - 1] != L'\\' && root[root_length - 1] != L'/';
    if ((UINT64)root_length + separator + child_length > 32767)
        return HRESULT_FROM_WIN32( ERROR_FILENAME_EXCED_RANGE );
    length = root_length + separator + child_length;
    if (!(path = malloc((length + 1) * sizeof(*path)))) return E_OUTOFMEMORY;
    memcpy( path, root, root_length * sizeof(*path) );
    if (separator) path[root_length++] = L'\\';
    memcpy( path + root_length, child, child_length * sizeof(*path) );
    path[length] = 0;
    hr = WindowsCreateString( path, length, out );
    free( path );
    return hr;
}

static HRESULT folder_child_path( IStorageFolder *iface, HSTRING name, HSTRING *out )
{
    const WCHAR *child, *cursor;
    UINT32 child_length;

    child = WindowsGetStringRawBuffer( name, &child_length );
    if (!child_length || wcslen(child) != child_length || wcspbrk(child, L"<>:\"/\\|?*") ||
        child[child_length - 1] == '.' || child[child_length - 1] == ' ' ||
        RtlIsDosDeviceName_U(child)) return E_INVALIDARG;
    for (cursor = child; *cursor; ++cursor)
        if (*cursor < 32) return E_INVALIDARG;
    return folder_join_path( iface, child, child_length, out );
}

/* The read APIs also accept paths relative to the folder. Keep the same
 * containment rules when a package uses InstalledLocation for these reads. */
static HRESULT folder_relative_path( IStorageFolder *iface, HSTRING name, HSTRING *out )
{
    const WCHAR *child, *segment, *cursor;
    UINT32 length;

    child = WindowsGetStringRawBuffer( name, &length );
    if (!length || wcslen(child) != length || child[0] == L'\\' || child[0] == L'/' ||
        wcspbrk(child, L"<>:\"|?*") || RtlIsDosDeviceName_U(child)) return E_INVALIDARG;
    for (segment = cursor = child; ; ++cursor)
    {
        if (!*cursor || *cursor == L'\\' || *cursor == L'/')
        {
            if (cursor != segment && (cursor[-1] == L' ' ||
                (cursor[-1] == L'.' && !(cursor == segment + 1 && *segment == L'.'))))
                return E_INVALIDARG;
            if (!*cursor) break;
            segment = cursor + 1;
        }
        else if (*cursor < 32) return E_INVALIDARG;
    }
    return folder_join_path( iface, child, length, out );
}

static HRESULT WINAPI folder_GetFileAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFile **out )
{
    HSTRING path;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = folder_relative_path(iface, name, &path))) return hr;
    hr = storage_file_get_async( path, impl_from_storage_folder(iface)->read_only, out );
    WindowsDeleteString( path );
    return hr;
}

static HRESULT WINAPI folder_GetFolderAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFolder **out )
{
    HSTRING path;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = folder_relative_path(iface, name, &path))) return hr;
    hr = storage_folder_from_path_async( path, impl_from_storage_folder(iface)->read_only, out );
    WindowsDeleteString( path );
    return hr;
}

static HRESULT WINAPI folder_CreateFile( IStorageFolder *iface, HSTRING name, CreationCollisionOption options, IAsyncOperation_StorageFile **out )
{
    HSTRING path;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (impl_from_storage_folder(iface)->read_only) return E_ACCESSDENIED;
    if (FAILED(hr = folder_child_path(iface, name, &path))) return hr;
    hr = storage_file_create_async( path, options, out );
    WindowsDeleteString( path );
    return hr;
}

static HRESULT WINAPI folder_CreateFileDefault( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFile **out )
{
    return folder_CreateFile( iface, name, CreationCollisionOption_FailIfExists, out );
}

static HRESULT WINAPI folder_CreateFolder( IStorageFolder *iface, HSTRING name, CreationCollisionOption collision,
                                           IAsyncOperation_StorageFolder **out )
{
    HSTRING path;
    HRESULT hr;

    TRACE( "iface %p, name %s, collision %u, out %p.\n", iface, debugstr_hstring(name), collision, out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (impl_from_storage_folder(iface)->read_only) return E_ACCESSDENIED;
    if (collision < CreationCollisionOption_GenerateUniqueName || collision > CreationCollisionOption_OpenIfExists)
        return E_INVALIDARG;
    if (FAILED(hr = folder_child_path(iface, name, &path))) return hr;
    hr = storage_folder_create_async( path, collision, out );
    WindowsDeleteString( path );
    return hr;
}

static HRESULT WINAPI folder_CreateFolderDefault( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFolder **out )
{
    return folder_CreateFolder( iface, name, CreationCollisionOption_FailIfExists, out );
}

struct file_list
{
    IVectorView_StorageFile view;
    IIterable_StorageFile iterable;
    LONG ref;
    UINT32 count;
    IStorageFile **files;
};

struct file_iterator
{
    IIterator_StorageFile iface;
    LONG ref;
    struct file_list *list;
    UINT32 index;
};

static struct file_list *impl_from_file_view( IVectorView_StorageFile *iface )
{
    return CONTAINING_RECORD( iface, struct file_list, view );
}

static HRESULT WINAPI file_view_QueryInterface( IVectorView_StorageFile *iface, REFIID iid, void **out )
{
    struct file_list *list = impl_from_file_view( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_StorageFile))
        *out = iface;
    else if (IsEqualGUID(iid, &IID_IIterable_StorageFile))
        *out = &list->iterable;
    else
        return E_NOINTERFACE;
    IVectorView_StorageFile_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI file_view_AddRef( IVectorView_StorageFile *iface )
{
    return InterlockedIncrement( &impl_from_file_view(iface)->ref );
}

static ULONG WINAPI file_view_Release( IVectorView_StorageFile *iface )
{
    struct file_list *list = impl_from_file_view( iface );
    ULONG ref = InterlockedDecrement( &list->ref );
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < list->count; ++i) IStorageFile_Release( list->files[i] );
        free( list->files );
        free( list );
    }
    return ref;
}

static HRESULT WINAPI file_view_GetIids( IVectorView_StorageFile *iface, ULONG *count, IID **out )
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc(2 * sizeof(**out)))) return E_OUTOFMEMORY;
    (*out)[0] = IID_IVectorView_StorageFile;
    (*out)[1] = IID_IIterable_StorageFile;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI file_view_GetRuntimeClassName( IVectorView_StorageFile *iface, HSTRING *out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI file_view_GetTrustLevel( IVectorView_StorageFile *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_view_GetAt( IVectorView_StorageFile *iface, UINT32 index, IStorageFile **out )
{
    struct file_list *list = impl_from_file_view( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (index >= list->count) return E_BOUNDS;
    IStorageFile_AddRef( *out = list->files[index] );
    return S_OK;
}

static HRESULT WINAPI file_view_get_Size( IVectorView_StorageFile *iface, UINT32 *out )
{
    if (!out) return E_POINTER;
    *out = impl_from_file_view(iface)->count;
    return S_OK;
}

static HRESULT WINAPI file_view_IndexOf( IVectorView_StorageFile *iface, IStorageFile *value, UINT32 *index, boolean *found )
{
    struct file_list *list = impl_from_file_view( iface );
    UINT32 i;

    if (!index || !found) return E_POINTER;
    for (i = 0; i < list->count && list->files[i] != value; ++i) {}
    *found = i < list->count;
    *index = *found ? i : 0;
    return S_OK;
}

static HRESULT WINAPI file_view_GetMany( IVectorView_StorageFile *iface, UINT32 start, UINT32 capacity,
                                          IStorageFile **files, UINT32 *count )
{
    struct file_list *list = impl_from_file_view( iface );
    UINT32 i;

    if (!count || (capacity && !files)) return E_POINTER;
    *count = 0;
    if (start > list->count) return E_BOUNDS;
    *count = min( capacity, list->count - start );
    for (i = 0; i < *count; ++i) IStorageFile_AddRef( files[i] = list->files[start + i] );
    return S_OK;
}

static const IVectorView_StorageFileVtbl file_view_vtbl =
{
    file_view_QueryInterface, file_view_AddRef, file_view_Release, file_view_GetIids,
    file_view_GetRuntimeClassName, file_view_GetTrustLevel, file_view_GetAt, file_view_get_Size,
    file_view_IndexOf, file_view_GetMany,
};

static struct file_iterator *impl_from_file_iterator( IIterator_StorageFile *iface )
{
    return CONTAINING_RECORD( iface, struct file_iterator, iface );
}

static HRESULT WINAPI file_iterator_QueryInterface( IIterator_StorageFile *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IIterator_StorageFile)) return E_NOINTERFACE;
    IIterator_StorageFile_AddRef( *out = iface );
    return S_OK;
}

static ULONG WINAPI file_iterator_AddRef( IIterator_StorageFile *iface )
{
    return InterlockedIncrement( &impl_from_file_iterator(iface)->ref );
}

static ULONG WINAPI file_iterator_Release( IIterator_StorageFile *iface )
{
    struct file_iterator *iterator = impl_from_file_iterator( iface );
    ULONG ref = InterlockedDecrement( &iterator->ref );

    if (!ref)
    {
        IVectorView_StorageFile_Release( &iterator->list->view );
        free( iterator );
    }
    return ref;
}

static HRESULT WINAPI file_iterator_GetIids( IIterator_StorageFile *iface, ULONG *count, IID **out )
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out = IID_IIterator_StorageFile;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI file_iterator_GetRuntimeClassName( IIterator_StorageFile *iface, HSTRING *out )
{
    return file_view_GetRuntimeClassName( &impl_from_file_iterator(iface)->list->view, out );
}

static HRESULT WINAPI file_iterator_GetTrustLevel( IIterator_StorageFile *iface, TrustLevel *out )
{
    return file_view_GetTrustLevel( &impl_from_file_iterator(iface)->list->view, out );
}

static HRESULT WINAPI file_iterator_get_Current( IIterator_StorageFile *iface, IStorageFile **out )
{
    struct file_iterator *iterator = impl_from_file_iterator( iface );

    return IVectorView_StorageFile_GetAt( &iterator->list->view, iterator->index, out );
}

static HRESULT WINAPI file_iterator_get_HasCurrent( IIterator_StorageFile *iface, boolean *out )
{
    struct file_iterator *iterator = impl_from_file_iterator( iface );

    if (!out) return E_POINTER;
    *out = iterator->index < iterator->list->count;
    return S_OK;
}

static HRESULT WINAPI file_iterator_MoveNext( IIterator_StorageFile *iface, boolean *out )
{
    struct file_iterator *iterator = impl_from_file_iterator( iface );

    if (!out) return E_POINTER;
    if (iterator->index < iterator->list->count) ++iterator->index;
    return file_iterator_get_HasCurrent( iface, out );
}

static HRESULT WINAPI file_iterator_GetMany( IIterator_StorageFile *iface, UINT32 capacity,
                                              IStorageFile **files, UINT32 *count )
{
    struct file_iterator *iterator = impl_from_file_iterator( iface );
    HRESULT hr;

    hr = IVectorView_StorageFile_GetMany( &iterator->list->view, iterator->index, capacity, files, count );
    if (SUCCEEDED(hr)) iterator->index += *count;
    return hr;
}

static const IIterator_StorageFileVtbl file_iterator_vtbl =
{
    file_iterator_QueryInterface, file_iterator_AddRef, file_iterator_Release, file_iterator_GetIids,
    file_iterator_GetRuntimeClassName, file_iterator_GetTrustLevel, file_iterator_get_Current,
    file_iterator_get_HasCurrent, file_iterator_MoveNext, file_iterator_GetMany,
};

DEFINE_IINSPECTABLE_( file_iterable, IIterable_StorageFile, struct file_list, impl_from_file_iterable,
                      iterable, &impl->view )

static HRESULT WINAPI file_iterable_First( IIterable_StorageFile *iface, IIterator_StorageFile **out )
{
    struct file_list *list = impl_from_file_iterable( iface );
    struct file_iterator *iterator;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->iface.lpVtbl = &file_iterator_vtbl;
    iterator->ref = 1;
    iterator->list = list;
    IVectorView_StorageFile_AddRef( &list->view );
    *out = &iterator->iface;
    return S_OK;
}

static const IIterable_StorageFileVtbl file_iterable_vtbl =
{
    file_iterable_QueryInterface, file_iterable_AddRef, file_iterable_Release, file_iterable_GetIids,
    file_iterable_GetRuntimeClassName, file_iterable_GetTrustLevel, file_iterable_First,
};

static HRESULT enumerate_files( IStorageFolder *iface, struct file_list *list )
{
    WIN32_FIND_DATAW entry;
    UINT32 capacity = 0;
    HSTRING pattern, path;
    HANDLE find;
    DWORD error;
    HRESULT hr = S_OK;

    if (FAILED(hr = folder_join_path(iface, L"*", 1, &pattern))) return hr;
    find = FindFirstFileW( WindowsGetStringRawBuffer(pattern, NULL), &entry );
    error = GetLastError();
    WindowsDeleteString( pattern );
    if (find == INVALID_HANDLE_VALUE)
        return error == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32( error );

    do
    {
        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (list->count == capacity)
        {
            UINT32 next = capacity ? capacity * 2 : 16;
            IStorageFile **files;

            if (next <= capacity || (UINT64)next * sizeof(*files) > SIZE_MAX ||
                !(files = realloc(list->files, (SIZE_T)next * sizeof(*files))))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            list->files = files;
            capacity = next;
        }
        if (FAILED(hr = folder_join_path(iface, entry.cFileName, wcslen(entry.cFileName), &path))) break;
        hr = storage_file_from_path( path, impl_from_storage_folder(iface)->read_only, &list->files[list->count] );
        WindowsDeleteString( path );
        if (FAILED(hr)) break;
        ++list->count;
    } while (FindNextFileW(find, &entry));

    error = GetLastError();
    FindClose( find );
    if (SUCCEEDED(hr) && error != ERROR_NO_MORE_FILES) hr = HRESULT_FROM_WIN32( error );
    return hr;
}

static HRESULT folder_get_files_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct file_list *list;
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    if (!(list = calloc(1, sizeof(*list)))) return E_OUTOFMEMORY;
    list->view.lpVtbl = &file_view_vtbl;
    list->iterable.lpVtbl = &file_iterable_vtbl;
    list->ref = 1;
    if (FAILED(hr = enumerate_files((IStorageFolder *)invoker, list)))
    {
        IVectorView_StorageFile_Release( &list->view );
        return hr;
    }
    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)&list->view;
    return S_OK;
}

static HRESULT WINAPI folder_GetFiles( IStorageFolder *iface, IAsyncOperation_IVectorView_StorageFile **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return async_operation_inspectable_create( &IID_IAsyncOperation_IVectorView_StorageFile, (IUnknown *)iface,
                                             NULL, folder_get_files_async, (IAsyncOperation_IInspectable **)out );
}

static HRESULT get_item( IUnknown *invoker, PROPVARIANT *result, BOOL missing_ok )
{
    struct storage_folder *folder = impl_from_storage_folder( (IStorageFolder *)invoker );
    DWORD attributes = GetFileAttributesW( WindowsGetStringRawBuffer(folder->path, NULL) );
    IStorageItem *item;
    HRESULT hr;

    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        DWORD error = GetLastError();

        if (!missing_ok || (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND))
            return HRESULT_FROM_WIN32( error );
        item = NULL;
    }
    else if (attributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        item = &folder->item;
        IStorageItem_AddRef( item );
    }
    else
    {
        IStorageFile *file;

        if (FAILED(hr = storage_file_from_path(folder->path, folder->read_only, &file))) return hr;
        hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item );
        IStorageFile_Release( file );
        if (FAILED(hr)) return hr;
    }

    result->vt = VT_UNKNOWN;
    result->punkVal = (IUnknown *)item;
    return S_OK;
}

static HRESULT folder_get_item( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    if (!called_async) return STATUS_PENDING;
    return get_item( invoker, result, FALSE );
}

static HRESULT folder_try_get_item( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    if (!called_async) return STATUS_PENDING;
    return get_item( invoker, result, TRUE );
}

static HRESULT folder_get_item_async( IStorageFolder *iface, HSTRING name, async_operation_callback callback,
                                      IAsyncOperation_IStorageItem **out )
{
    IStorageFolder *child;
    HSTRING path;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = folder_relative_path(iface, name, &path))) return hr;
    hr = storage_folder_from_path( path, impl_from_storage_folder(iface)->read_only, &child );
    WindowsDeleteString( path );
    if (FAILED(hr)) return hr;
    hr = async_operation_inspectable_create( &IID_IAsyncOperation_IStorageItem, (IUnknown *)child,
                                             NULL, callback, (IAsyncOperation_IInspectable **)out );
    IStorageFolder_Release( child );
    return hr;
}

static HRESULT WINAPI folder_GetItem( IStorageFolder *iface, HSTRING name, IAsyncOperation_IStorageItem **out )
{
    TRACE( "iface %p, name %s, out %p.\n", iface, debugstr_hstring(name), out );
    return folder_get_item_async( iface, name, folder_get_item, out );
}

DEFINE_IINSPECTABLE_( folder2, IStorageFolder2, struct storage_folder, impl_from_folder2, folder2, &impl->iface )

static HRESULT WINAPI folder2_TryGetItemAsync( IStorageFolder2 *iface, HSTRING name, IAsyncOperation_IStorageItem **out )
{
    TRACE( "iface %p, name %s, out %p.\n", iface, debugstr_hstring(name), out );
    return folder_get_item_async( &impl_from_folder2(iface)->iface, name, folder_try_get_item, out );
}

static const IStorageFolder2Vtbl folder2_vtbl =
{
    folder2_QueryInterface, folder2_AddRef, folder2_Release, folder2_GetIids,
    folder2_GetRuntimeClassName, folder2_GetTrustLevel, folder2_TryGetItemAsync,
};

#define STUB(name, signature) static HRESULT WINAPI name signature { FIXME("stub\n"); return E_NOTIMPL; }
STUB(folder_GetFolders, (IStorageFolder *iface, IAsyncOperation_IVectorView_StorageFolder **out))
STUB(folder_GetItems, (IStorageFolder *iface, IAsyncOperation_IVectorView_IStorageItem **out))

static const IStorageFolderVtbl folder_vtbl =
{
    folder_QueryInterface, folder_AddRef, folder_Release, folder_GetIids, folder_GetRuntimeClassName, folder_GetTrustLevel,
    folder_CreateFileDefault, folder_CreateFile, folder_CreateFolderDefault, folder_CreateFolder,
    folder_GetFileAsync, folder_GetFolderAsync, folder_GetItem, folder_GetFiles, folder_GetFolders, folder_GetItems,
};

DEFINE_IINSPECTABLE_( item, IStorageItem, struct storage_folder, impl_from_folder_item, item, &impl->iface )
STUB(item_RenameDefault, (IStorageItem *iface, HSTRING name, IAsyncAction **out))
STUB(item_Rename, (IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **out))
STUB(item_DeleteDefault, (IStorageItem *iface, IAsyncAction **out))
STUB(item_Delete, (IStorageItem *iface, StorageDeleteOption option, IAsyncAction **out))
STUB(item_GetBasicProperties, (IStorageItem *iface, IAsyncOperation_BasicProperties **out))
#undef STUB

static HRESULT WINAPI item_get_Name( IStorageItem *iface, HSTRING *out )
{
    const WCHAR *path, *end, *name;
    UINT32 length;
    if (!out) return E_POINTER;
    path = WindowsGetStringRawBuffer( impl_from_folder_item(iface)->path, &length );
    for (end = path + length; end > path && (end[-1] == '\\' || end[-1] == '/'); --end) {}
    for (name = end; name > path && name[-1] != '\\' && name[-1] != '/'; --name) {}
    return WindowsCreateString( name, end - name, out );
}

static HRESULT WINAPI item_get_Path( IStorageItem *iface, HSTRING *out )
{
    if (!out) return E_POINTER;
    return WindowsDuplicateString( impl_from_folder_item(iface)->path, out );
}

static HRESULT WINAPI item_get_Attributes( IStorageItem *iface, FileAttributes *out )
{
    DWORD attrs;
    if (!out) return E_POINTER;
    if ((attrs = GetFileAttributesW(WindowsGetStringRawBuffer(impl_from_folder_item(iface)->path, NULL))) == INVALID_FILE_ATTRIBUTES)
        return HRESULT_FROM_WIN32( GetLastError() );
    *out = attrs & (FileAttributes_ReadOnly | FileAttributes_Directory | FileAttributes_Archive | FileAttributes_Temporary);
    return S_OK;
}

static HRESULT WINAPI item_get_DateCreated( IStorageItem *iface, DateTime *out )
{
    const WCHAR *path = WindowsGetStringRawBuffer( impl_from_folder_item(iface)->path, NULL );
    WIN32_FILE_ATTRIBUTE_DATA data;
    ULARGE_INTEGER time;

    if (!out) return E_POINTER;
    if (!GetFileAttributesExW( path, GetFileExInfoStandard, &data )) return HRESULT_FROM_WIN32( GetLastError() );
    time.LowPart = data.ftCreationTime.dwLowDateTime;
    time.HighPart = data.ftCreationTime.dwHighDateTime;
    out->UniversalTime = time.QuadPart;
    return S_OK;
}

static HRESULT WINAPI item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *out )
{
    if (!out) return E_POINTER;
    *out = !!(type & StorageItemTypes_Folder);
    return S_OK;
}

static const IStorageItemVtbl item_vtbl =
{
    item_QueryInterface, item_AddRef, item_Release, item_GetIids, item_GetRuntimeClassName, item_GetTrustLevel,
    item_RenameDefault, item_Rename, item_DeleteDefault, item_Delete,
    item_GetBasicProperties, item_get_Name, item_get_Path, item_get_Attributes, item_get_DateCreated, item_IsOfType,
};

static HRESULT get_directory_status( const WCHAR *path )
{
    DWORD attrs = GetFileAttributesW( path );

    if (attrs == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32( GetLastError() );
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) return HRESULT_FROM_WIN32( ERROR_PATH_NOT_FOUND );
    return S_OK;
}

static HRESULT folder_exists_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_folder *folder = impl_from_storage_folder( (IStorageFolder *)invoker );
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    if (FAILED(hr = get_directory_status(WindowsGetStringRawBuffer(folder->path, NULL)))) return hr;
    result->vt = VT_UNKNOWN;
    result->punkVal = invoker;
    IUnknown_AddRef( invoker );
    return S_OK;
}

static DWORD create_directory( const WCHAR *path )
{
    return CreateDirectoryW( path, NULL ) ? ERROR_SUCCESS : GetLastError();
}

static HRESULT folder_create_async( IUnknown *invoker, IUnknown *param, PROPVARIANT *result, BOOL called_async )
{
    struct storage_folder *folder = impl_from_storage_folder( (IStorageFolder *)invoker );
    const WCHAR *path = WindowsGetStringRawBuffer( folder->path, NULL );
    DWORD error;
    HRESULT hr;

    if (!called_async) return STATUS_PENDING;
    if (!CreateDirectoryW( path, NULL ))
    {
        error = GetLastError();
        if (!storage_name_collision(error)) return HRESULT_FROM_WIN32( error );
        switch (folder->collision)
        {
        case CreationCollisionOption_OpenIfExists:
            if (FAILED(hr = get_directory_status(path))) return hr;
            break;
        case CreationCollisionOption_GenerateUniqueName:
            if (FAILED(hr = storage_create_unique_path(&folder->path, wcslen(path), create_directory))) return hr;
            break;
        case CreationCollisionOption_ReplaceExisting:
            /* RemoveDirectoryW preserves nonempty trees. */
            if (!RemoveDirectoryW( path ) || !CreateDirectoryW( path, NULL ))
                return HRESULT_FROM_WIN32( GetLastError() );
            break;
        default:
            return HRESULT_FROM_WIN32( error );
        }
    }
    result->vt = VT_UNKNOWN;
    result->punkVal = invoker;
    IUnknown_AddRef( invoker );
    return S_OK;
}

static HRESULT storage_folder_from_path( HSTRING path, BOOL read_only, IStorageFolder **out )
{
    struct storage_folder *folder;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!path) return E_INVALIDARG;
    if (!(folder = calloc(1, sizeof(*folder)))) return E_OUTOFMEMORY;
    folder->iface.lpVtbl = &folder_vtbl;
    folder->folder2.lpVtbl = &folder2_vtbl;
    folder->item.lpVtbl = &item_vtbl;
    folder->ref = 1;
    folder->read_only = read_only;
    if (FAILED(hr = WindowsDuplicateString(path, &folder->path)))
    {
        free( folder );
        return hr;
    }
    *out = &folder->iface;
    return S_OK;
}

HRESULT WINAPI __wine_storage_folder_from_path( HSTRING path, IStorageFolder **out )
{
    return storage_folder_from_path( path, FALSE, out );
}

HRESULT WINAPI __wine_storage_package_folder_from_path( HSTRING path, IStorageFolder **out )
{
    return storage_folder_from_path( path, TRUE, out );
}

static HRESULT storage_folder_from_path_async( HSTRING path, BOOL read_only, IAsyncOperation_StorageFolder **out )
{
    IStorageFolder *folder;
    HRESULT hr;

    if (FAILED(hr = storage_folder_from_path(path, read_only, &folder))) return hr;
    hr = async_operation_inspectable_create( &IID_IAsyncOperation_StorageFolder, (IUnknown *)folder, NULL,
                                             folder_exists_async, (IAsyncOperation_IInspectable **)out );
    IStorageFolder_Release( folder );
    return hr;
}

static HRESULT storage_folder_create_async( HSTRING path, CreationCollisionOption collision,
                                            IAsyncOperation_StorageFolder **out )
{
    IStorageFolder *folder;
    HRESULT hr;

    if (FAILED(hr = __wine_storage_folder_from_path(path, &folder))) return hr;
    impl_from_storage_folder( folder )->collision = collision;
    hr = async_operation_inspectable_create( &IID_IAsyncOperation_StorageFolder, (IUnknown *)folder, NULL,
                                             folder_create_async, (IAsyncOperation_IInspectable **)out );
    IStorageFolder_Release( folder );
    return hr;
}

struct folder_factory
{
    IActivationFactory activation;
    IStorageFolderStatics statics;
};
static struct folder_factory factory;

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IStorageFolderStatics)) *out = &factory.statics;
    return *out ? S_OK : E_NOINTERFACE;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IStorageFolderStatics;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *out )
{
    return WindowsCreateString( folder_name, ARRAY_SIZE(folder_name) - 1, out );
}
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};
DEFINE_IINSPECTABLE_( statics, IStorageFolderStatics, struct folder_factory, impl_from_statics, statics, &impl->activation )

static HRESULT WINAPI statics_GetFolderFromPathAsync( IStorageFolderStatics *iface, HSTRING path, IAsyncOperation_StorageFolder **out )
{
    const WCHAR *name;
    UINT32 length;

    if (!out) return E_POINTER;
    *out = NULL;
    name = WindowsGetStringRawBuffer( path, &length );
    if (length < 3 || length > 32767 || wcslen(name) != length) return E_INVALIDARG;
    switch (RtlDetermineDosPathNameType_U(name))
    {
    case RtlPathTypeDriveAbsolute:
    case RtlPathTypeUncAbsolute:
        break;
    default:
        return E_INVALIDARG;
    }
    TRACE( "StorageFolder.GetFolderFromPathAsync %s\n", debugstr_hstring(path) );
    return storage_folder_from_path_async( path, FALSE, out );
}
static const IStorageFolderStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetFolderFromPathAsync,
};
static struct folder_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *storage_folder_factory = &factory.activation;
