/* WinRT Windows.ApplicationModel Package Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#define WIDL_using_Windows_System
#include "private.h"
#include "appmodel.h"
#include "wine/debug.h"

#include "pathcch.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

static WCHAR *package_wcsdup( const WCHAR *text )
{
    size_t length;
    WCHAR *copy;

    if (!text) return NULL;
    length = wcslen( text ) + 1;
    if (!(copy = malloc( length * sizeof(WCHAR) ))) return NULL;
    memcpy( copy, text, length * sizeof(WCHAR) );
    return copy;
}

#include "nexus_package_query.h"

struct package_statics
{
    IActivationFactory IActivationFactory_iface;
    IPackageStatics IPackageStatics_iface;
    /* Wine-internal query face; see nexus_package_query.c. */
    INexusPackageQuery INexusPackageQuery_iface;
    LONG ref;
};

static inline struct package_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct package_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct package_statics *impl = impl_from_IActivationFactory( iface );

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

    if (IsEqualGUID( iid, &IID_IPackageStatics ))
    {
        *out = &impl->IPackageStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    /* Wine-internal extension. A consumer without it must report the feature as
     * unsupported; it is never advertised as a Windows interface. */
    if (IsEqualGUID( iid, &IID_INexusPackageQuery ))
    {
        *out = &impl->INexusPackageQuery_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct package_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct package_statics *impl = impl_from_IActivationFactory( iface );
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
    return E_NOTIMPL;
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

struct storage_folder
{
    IStorageFolder IStorageFolder_iface;
    IStorageItem IStorageItem_iface;
    LONG ref;
    WCHAR *path;
};

static inline struct storage_folder *impl_from_IStorageFolder( IStorageFolder *iface )
{
    return CONTAINING_RECORD( iface, struct storage_folder, IStorageFolder_iface );
}

static HRESULT WINAPI storage_folder_QueryInterface( IStorageFolder *iface, REFIID iid, void **out )
{
    struct storage_folder *impl = impl_from_IStorageFolder( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IStorageFolder ))
    {
        *out = &impl->IStorageFolder_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IStorageItem ))
    {
        *out = &impl->IStorageItem_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI storage_folder_AddRef( IStorageFolder *iface )
{
    struct storage_folder *impl = impl_from_IStorageFolder( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI storage_folder_Release( IStorageFolder *iface )
{
    struct storage_folder *impl = impl_from_IStorageFolder( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        free( impl->path );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI storage_folder_GetIids( IStorageFolder *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetRuntimeClassName( IStorageFolder *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetTrustLevel( IStorageFolder *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_CreateFileAsyncOverloadDefaultOptions( IStorageFolder *iface, HSTRING name,
                                                                            IAsyncOperation_StorageFile **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_CreateFileAsync( IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
                                                      IAsyncOperation_StorageFile **operation )
{
    FIXME( "iface %p, name %s, options %d, operation %p stub!\n", iface, debugstr_hstring(name), options, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_CreateFolderAsyncOverloadDefaultOptions( IStorageFolder *iface, HSTRING name,
                                                                              IAsyncOperation_StorageFolder **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_CreateFolderAsync( IStorageFolder *iface, HSTRING name, CreationCollisionOption options,
                                                        IAsyncOperation_StorageFolder **operation )
{
    FIXME( "iface %p, name %s, options %d, operation %p stub!\n", iface, debugstr_hstring(name), options, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetFileAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFile **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetFolderAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_StorageFolder **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetItemAsync( IStorageFolder *iface, HSTRING name, IAsyncOperation_IStorageItem **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetFilesAsyncOverloadDefaultOptionsStartAndCount( IStorageFolder *iface,
                                                                                       IAsyncOperation_IVectorView_StorageFile **operation )
{
    FIXME( "iface %p, operation %p stub!\n", iface, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount( IStorageFolder *iface,
                                                                                         IAsyncOperation_IVectorView_StorageFolder **operation )
{
    FIXME( "iface %p, operation %p stub!\n", iface, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_folder_GetItemsAsyncOverloadDefaultStartAndCount( IStorageFolder *iface,
                                                                                IAsyncOperation_IVectorView_IStorageItem **operation )
{
    FIXME( "iface %p, operation %p stub!\n", iface, operation );
    return E_NOTIMPL;
}

static const struct IStorageFolderVtbl storage_folder_vtbl =
{
    storage_folder_QueryInterface,
    storage_folder_AddRef,
    storage_folder_Release,
    /* IInspectable methods */
    storage_folder_GetIids,
    storage_folder_GetRuntimeClassName,
    storage_folder_GetTrustLevel,
    /* IStorageFolder methods */
    storage_folder_CreateFileAsyncOverloadDefaultOptions,
    storage_folder_CreateFileAsync,
    storage_folder_CreateFolderAsyncOverloadDefaultOptions,
    storage_folder_CreateFolderAsync,
    storage_folder_GetFileAsync,
    storage_folder_GetFolderAsync,
    storage_folder_GetItemAsync,
    storage_folder_GetFilesAsyncOverloadDefaultOptionsStartAndCount,
    storage_folder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount,
    storage_folder_GetItemsAsyncOverloadDefaultStartAndCount,
};

DEFINE_IINSPECTABLE( storage_item, IStorageItem, struct storage_folder, IStorageFolder_iface )

static HRESULT WINAPI storage_item_RenameAsyncOverloadDefaultOptions( IStorageItem *iface, HSTRING name, IAsyncAction **operation )
{
    FIXME( "iface %p, name %s, operation %p stub!\n", iface, debugstr_hstring(name), operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_RenameAsync( IStorageItem *iface, HSTRING name, NameCollisionOption option, IAsyncAction **operation )
{
    FIXME( "iface %p, name %s, option %d, operation %p stub!\n", iface, debugstr_hstring(name), option, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_DeleteAsyncOverloadDefaultOptions( IStorageItem *iface, IAsyncAction **operation )
{
    FIXME( "iface %p, operation %p stub!\n", iface, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_DeleteAsync( IStorageItem *iface, StorageDeleteOption option, IAsyncAction **operation )
{
    FIXME( "iface %p, option %d, operation %p stub!\n", iface, option, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_GetBasicPropertiesAsync( IStorageItem *iface, IAsyncOperation_BasicProperties **operation )
{
    FIXME( "iface %p, operation %p stub!\n", iface, operation );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_get_Name( IStorageItem *iface, HSTRING *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_get_Path( IStorageItem *iface, HSTRING *value )
{
    struct storage_folder *impl = impl_from_IStorageItem( iface );
    WCHAR buffer[MAX_PATH];
    HRESULT hr;

    TRACE( "iface %p, value %p\n", iface, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->path) return WindowsCreateString( impl->path, wcslen(impl->path), value );
    if (!GetModuleFileNameW( NULL, buffer, MAX_PATH )) return HRESULT_FROM_WIN32( GetLastError() );
    if (FAILED( hr = PathCchRemoveFileSpec( buffer, ARRAY_SIZE(buffer) ) )) return hr;

    return WindowsCreateString( buffer, wcslen(buffer), value );
}

static HRESULT WINAPI storage_item_get_Attributes( IStorageItem *iface, FileAttributes *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_get_DateCreated( IStorageItem *iface, DateTime *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI storage_item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *value )
{
    FIXME( "iface %p, type %d, value %p stub!\n", iface, type, value );
    return E_NOTIMPL;
}

static const struct IStorageItemVtbl storage_item_vtbl =
{
    storage_item_QueryInterface,
    storage_item_AddRef,
    storage_item_Release,
    /* IInspectable methods */
    storage_item_GetIids,
    storage_item_GetRuntimeClassName,
    storage_item_GetTrustLevel,
    /* IStorageItem methods */
    storage_item_RenameAsyncOverloadDefaultOptions,
    storage_item_RenameAsync,
    storage_item_DeleteAsyncOverloadDefaultOptions,
    storage_item_DeleteAsync,
    storage_item_GetBasicPropertiesAsync,
    storage_item_get_Name,
    storage_item_get_Path,
    storage_item_get_Attributes,
    storage_item_get_DateCreated,
    storage_item_IsOfType,
};

struct package_id
{
    IPackageId IPackageId_iface;
    LONG ref;
    PACKAGE_ID *identity;
    WCHAR *full_name, *family_name;
};

static inline struct package_id *impl_from_IPackageId( IPackageId *iface )
{
    return CONTAINING_RECORD( iface, struct package_id, IPackageId_iface );
}

static HRESULT WINAPI package_id_QueryInterface( IPackageId *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackageId ))
    {
        *out = iface;
        IPackageId_AddRef( iface );
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI package_id_AddRef( IPackageId *iface )
{
    return InterlockedIncrement( &impl_from_IPackageId( iface )->ref );
}

static ULONG WINAPI package_id_Release( IPackageId *iface )
{
    struct package_id *impl = impl_from_IPackageId( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->identity );
        free( impl->full_name );
        free( impl->family_name );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI package_id_GetIids( IPackageId *iface, ULONG *count, IID **iids )
{
    if (count) *count = 0;
    if (iids) *iids = NULL;
    if (!count || !iids) return E_INVALIDARG;
    if (!(*iids = CoTaskMemAlloc( sizeof(**iids) ))) return E_OUTOFMEMORY;
    **iids = IID_IPackageId;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI package_id_GetRuntimeClassName( IPackageId *iface, HSTRING *value )
{
    static const WCHAR name[] = L"Windows.ApplicationModel.PackageId";
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, value );
}

static HRESULT WINAPI package_id_GetTrustLevel( IPackageId *iface, TrustLevel *value )
{
    if (!value) return E_INVALIDARG;
    *value = BaseTrust;
    return S_OK;
}

#define PACKAGE_ID_STRING_GETTER(name, field) \
static HRESULT WINAPI package_id_get_##name( IPackageId *iface, HSTRING *value ) \
{ \
    struct package_id *impl = impl_from_IPackageId( iface ); \
    if (!value) return E_INVALIDARG; \
    *value = NULL; \
    return WindowsCreateString( impl->field, wcslen(impl->field), value ); \
}

PACKAGE_ID_STRING_GETTER(Name, identity->name)
PACKAGE_ID_STRING_GETTER(ResourceId, identity->resourceId)
PACKAGE_ID_STRING_GETTER(Publisher, identity->publisher)
PACKAGE_ID_STRING_GETTER(PublisherId, identity->publisherId)
PACKAGE_ID_STRING_GETTER(FullName, full_name)
PACKAGE_ID_STRING_GETTER(FamilyName, family_name)
#undef PACKAGE_ID_STRING_GETTER

static HRESULT WINAPI package_id_get_Version( IPackageId *iface, PackageVersion *value )
{
    const PACKAGE_VERSION *version = &impl_from_IPackageId( iface )->identity->version;
    if (!value) return E_INVALIDARG;
    value->Major = version->Major;
    value->Minor = version->Minor;
    value->Build = version->Build;
    value->Revision = version->Revision;
    return S_OK;
}

static HRESULT WINAPI package_id_get_Architecture( IPackageId *iface, ProcessorArchitecture *value )
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_IPackageId( iface )->identity->processorArchitecture;
    return S_OK;
}

static const struct IPackageIdVtbl package_id_vtbl =
{
    package_id_QueryInterface,
    package_id_AddRef,
    package_id_Release,
    package_id_GetIids,
    package_id_GetRuntimeClassName,
    package_id_GetTrustLevel,
    package_id_get_Name,
    package_id_get_Version,
    package_id_get_Architecture,
    package_id_get_ResourceId,
    package_id_get_Publisher,
    package_id_get_PublisherId,
    package_id_get_FullName,
    package_id_get_FamilyName,
};

static HRESULT package_id_create_from( const PACKAGE_ID *source, const WCHAR *full_name,
                                       const WCHAR *family_name, IPackageId **out )
{
    struct package_id *impl;
    WCHAR *cursor;
    size_t name_length, publisher_length, resource_length, publisher_id_length, total;

    *out = NULL;
    if (!source->name || !source->publisher || !source->resourceId || !source->publisherId)
        return E_INVALIDARG;
    name_length = wcslen( source->name ) + 1;
    publisher_length = wcslen( source->publisher ) + 1;
    resource_length = wcslen( source->resourceId ) + 1;
    publisher_id_length = wcslen( source->publisherId ) + 1;
    total = name_length + publisher_length + resource_length + publisher_id_length;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPackageId_iface.lpVtbl = &package_id_vtbl;
    impl->ref = 1;
    if (!(impl->identity = calloc( 1, sizeof(PACKAGE_ID) + total * sizeof(WCHAR) )) ||
        !(impl->full_name = package_wcsdup( full_name )) ||
        !(impl->family_name = package_wcsdup( family_name )))
    {
        IPackageId_Release( &impl->IPackageId_iface );
        return E_OUTOFMEMORY;
    }

    cursor = (WCHAR *)(impl->identity + 1);
    impl->identity->reserved = source->reserved;
    impl->identity->processorArchitecture = source->processorArchitecture;
    impl->identity->version = source->version;
    impl->identity->name = cursor;
    memcpy( cursor, source->name, name_length * sizeof(WCHAR) );
    cursor += name_length;
    impl->identity->publisher = cursor;
    memcpy( cursor, source->publisher, publisher_length * sizeof(WCHAR) );
    cursor += publisher_length;
    impl->identity->resourceId = cursor;
    memcpy( cursor, source->resourceId, resource_length * sizeof(WCHAR) );
    cursor += resource_length;
    impl->identity->publisherId = cursor;
    memcpy( cursor, source->publisherId, publisher_id_length * sizeof(WCHAR) );

    *out = &impl->IPackageId_iface;
    return S_OK;
}

static HRESULT package_id_create_installed( const WCHAR *full_name, const WCHAR *publisher, IPackageId **out )
{
    WCHAR family_name[66];
    PACKAGE_ID *parsed;
    BYTE *buffer = NULL;
    UINT32 size = 0;
    LONG error;
    HRESULT hr;

    *out = NULL;
    if ((error = PackageIdFromFullName( full_name, 0, &size, NULL )) != ERROR_INSUFFICIENT_BUFFER)
        return HRESULT_FROM_WIN32(error ? error : ERROR_INVALID_DATA);
    if (!(buffer = malloc( size ))) return E_OUTOFMEMORY;
    if ((error = PackageIdFromFullName( full_name, 0, &size, buffer )))
    { free( buffer ); return HRESULT_FROM_WIN32(error); }
    parsed = (PACKAGE_ID *)buffer;
    parsed->publisher = (WCHAR *)publisher;
    if (swprintf( family_name, ARRAY_SIZE(family_name), L"%s_%s", parsed->name, parsed->publisherId ) < 0)
    { free( buffer ); return HRESULT_FROM_WIN32(ERROR_INVALID_DATA); }
    hr = package_id_create_from( parsed, full_name, family_name, out );
    free( buffer );
    return hr;
}

static HRESULT package_id_create( IPackageId **out )
{
    UINT32 id_size = 0, full_size = 0, family_size = 0;
    WCHAR *full_name = NULL, *family_name = NULL;
    BYTE *identity = NULL;
    HRESULT hr;
    LONG error;

    *out = NULL;
    if ((error = GetCurrentPackageId( &id_size, NULL )) != ERROR_INSUFFICIENT_BUFFER)
        return error ? HRESULT_FROM_WIN32(error) : E_UNEXPECTED;
    if ((error = GetCurrentPackageFullName( &full_size, NULL )) != ERROR_INSUFFICIENT_BUFFER)
        return error ? HRESULT_FROM_WIN32(error) : E_UNEXPECTED;
    if ((error = GetCurrentPackageFamilyName( &family_size, NULL )) != ERROR_INSUFFICIENT_BUFFER)
        return error ? HRESULT_FROM_WIN32(error) : E_UNEXPECTED;
    if (!(identity = malloc( id_size )) || !(full_name = malloc( full_size * sizeof(WCHAR) )) ||
        !(family_name = malloc( family_size * sizeof(WCHAR) )))
    { hr = E_OUTOFMEMORY; goto done; }
    /* Use the current process's real package snapshot, not its working
     * directory, environment hints or guessed Store/account information. */
    if ((error = GetCurrentPackageId( &id_size, identity )) ||
        (error = GetCurrentPackageFullName( &full_size, full_name )) ||
        (error = GetCurrentPackageFamilyName( &family_size, family_name )))
    { hr = HRESULT_FROM_WIN32(error); goto done; }
    hr = package_id_create_from( (PACKAGE_ID *)identity, full_name, family_name, out );
done:
    free( identity );
    free( full_name );
    free( family_name );
    return hr;
}

#include "package_metadata.h"
#include "package_deployment.h"

struct package
{
    IPackage IPackage_iface;
    IPackage2 IPackage2_iface;
    IPackage4 IPackage4_iface;
    LONG ref;
    IPackageId *id;
    WCHAR *root;
    struct package_metadata metadata;
    HRESULT deployment_status;
};

static inline struct package *impl_from_IPackage( IPackage *iface )
{
    return CONTAINING_RECORD( iface, struct package, IPackage_iface );
}

static HRESULT WINAPI package_QueryInterface( IPackage *iface, REFIID iid, void **out )
{
    struct package *impl = impl_from_IPackage( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IPackage ))
    {
        *out = &impl->IPackage_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IPackage2 ))
    {
        *out = &impl->IPackage2_iface;
        IPackage_AddRef(iface);
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IPackage4))
    {
        *out = &impl->IPackage4_iface;
        IPackage_AddRef(iface);
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI package_AddRef( IPackage *iface )
{
    struct package *impl = impl_from_IPackage( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI package_Release( IPackage *iface )
{
    struct package *impl = impl_from_IPackage( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        IPackageId_Release( impl->id );
        package_metadata_clear(&impl->metadata);
        free( impl->root );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI package_GetIids( IPackage *iface, ULONG *count, IID **iids )
{
    if (count) *count = 0;
    if (iids) *iids = NULL;
    if (!count || !iids) return E_INVALIDARG;
    if (!(*iids = CoTaskMemAlloc(3 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IPackage;
    (*iids)[1] = IID_IPackage2;
    (*iids)[2] = IID_IPackage4;
    *count = 3;
    return S_OK;
}

static HRESULT WINAPI package_GetRuntimeClassName( IPackage *iface, HSTRING *value )
{
    static const WCHAR name[] = L"Windows.ApplicationModel.Package";
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, value);
}

static HRESULT WINAPI package_GetTrustLevel( IPackage *iface, TrustLevel *value )
{
    if (!value) return E_INVALIDARG;
    *value = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI package_get_Id( IPackage *iface, IPackageId **value )
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_IPackage( iface )->id;
    IPackageId_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI package_get_InstalledLocation( IPackage *iface, IStorageFolder **value )
{
    struct package *package = impl_from_IPackage( iface );
    struct storage_folder *impl;

    TRACE( "iface %p, value %p\n", iface, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IStorageFolder_iface.lpVtbl = &storage_folder_vtbl;
    impl->IStorageItem_iface.lpVtbl = &storage_item_vtbl;
    impl->ref = 1;
    if (package->root && !(impl->path = package_wcsdup( package->root )))
    {
        free( impl );
        return E_OUTOFMEMORY;
    }

    *value = &impl->IStorageFolder_iface;
    TRACE( "created IStorageFolder %p.\n", *value );
    return S_OK;
}

static HRESULT WINAPI package_get_IsFramework( IPackage *iface, boolean *value )
{
    struct package_metadata *metadata = &impl_from_IPackage(iface)->metadata;
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    if (FAILED(metadata->status)) return metadata->status;
    *value = metadata->framework;
    return S_OK;
}

static HRESULT WINAPI package_get_Dependencies( IPackage *iface, IVectorView_Package **value );

static const struct IPackageVtbl package_vtbl =
{
    package_QueryInterface,
    package_AddRef,
    package_Release,
    /* IInspectable methods */
    package_GetIids,
    package_GetRuntimeClassName,
    package_GetTrustLevel,
    /* IPackage methods */
    package_get_Id,
    package_get_InstalledLocation,
    package_get_IsFramework,
    package_get_Dependencies,
};

DEFINE_IINSPECTABLE( package2, IPackage2, struct package, IPackage_iface )

static HRESULT package2_string( IPackage2 *iface, unsigned int index, HSTRING *value )
{
    struct package_metadata *metadata = &impl_from_IPackage2(iface)->metadata;
    const WCHAR *text;
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(metadata->status)) return metadata->status;
    if (!(metadata->present & (1u << index)))
        return index == 2 ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    text = WindowsGetStringRawBuffer(metadata->strings[index], NULL);
    /* Resource identifiers require MRT resolution, not a literal display name. */
    if (WindowsGetStringLen(metadata->strings[index]) >= 12 &&
        CompareStringOrdinal(text, 12, L"ms-resource:", 12, TRUE) == CSTR_EQUAL) return E_NOTIMPL;
    return WindowsDuplicateString(metadata->strings[index], value);
}

static HRESULT WINAPI package2_get_DisplayName( IPackage2 *iface, HSTRING *value )
{
    return package2_string(iface, 0, value);
}

static HRESULT WINAPI package2_get_PublisherDisplayName( IPackage2 *iface, HSTRING *value )
{
    return package2_string(iface, 1, value);
}

static HRESULT WINAPI package2_get_Description( IPackage2 *iface, HSTRING *value )
{
    return package2_string(iface, 2, value);
}

static HRESULT WINAPI package2_get_Logo( IPackage2 *iface, IUriRuntimeClass **value )
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI package2_get_IsResourcePackage( IPackage2 *iface, boolean *value )
{
    struct package_metadata *metadata = &impl_from_IPackage2(iface)->metadata;
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    if (FAILED(metadata->status)) return metadata->status;
    *value = metadata->resource;
    return S_OK;
}

static HRESULT WINAPI package2_get_IsBundle( IPackage2 *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return E_NOTIMPL;
}

static HRESULT WINAPI package2_get_IsDevelopmentMode( IPackage2 *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    /* This state comes from an explicit normal registration, not from finding
     * a loose manifest or from the signature's existence alone. */
    return impl_from_IPackage2(iface)->deployment_status;
}

static const struct IPackage2Vtbl package2_vtbl =
{
    package2_QueryInterface, package2_AddRef, package2_Release,
    package2_GetIids, package2_GetRuntimeClassName, package2_GetTrustLevel,
    package2_get_DisplayName, package2_get_PublisherDisplayName, package2_get_Description,
    package2_get_Logo, package2_get_IsResourcePackage, package2_get_IsBundle,
    package2_get_IsDevelopmentMode,
};

DEFINE_IINSPECTABLE( package4, IPackage4, struct package, IPackage_iface )

static HRESULT WINAPI package4_get_SignatureKind( IPackage4 *iface, PackageSignatureKind *value )
{
    struct package *impl = impl_from_IPackage4(iface);
    if (!value) return E_INVALIDARG;
    *value = PackageSignatureKind_None;
    if (FAILED(impl->deployment_status)) return impl->deployment_status;
    /* This is the authenticated retail container origin, not an entitlement
     * or a successful verification of every installed payload file. */
    *value = PackageSignatureKind_Store;
    return S_OK;
}

static HRESULT WINAPI package4_get_IsOptional( IPackage4 *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return E_NOTIMPL;
}

static HRESULT WINAPI package4_VerifyContentIntegrityAsync( IPackage4 *iface, IAsyncOperation_boolean **operation )
{
    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    /* Metadata authentication is not a verification of the complete payload. */
    return E_NOTIMPL;
}

static const struct IPackage4Vtbl package4_vtbl =
{
    package4_QueryInterface, package4_AddRef, package4_Release,
    package4_GetIids, package4_GetRuntimeClassName, package4_GetTrustLevel,
    package4_get_SignatureKind, package4_get_IsOptional, package4_VerifyContentIntegrityAsync,
};

static HRESULT package_current_deployment( const WCHAR *root, const struct package_id *id );

/* Takes ownership of id, including on failure. Metadata and deployment
 * failures are recorded rather than hidden; the dependency path rejects a
 * child whose own metadata or registration is not authenticated. */
static HRESULT package_create( IPackageId *id, const WCHAR *root, BOOL parse_dependencies, IPackage **out )
{
    struct package *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        IPackageId_Release( id );
        return E_OUTOFMEMORY;
    }
    impl->IPackage_iface.lpVtbl = &package_vtbl;
    impl->IPackage2_iface.lpVtbl = &package2_vtbl;
    impl->IPackage4_iface.lpVtbl = &package4_vtbl;
    impl->ref = 1;
    impl->id = id;
    if (root && !(impl->root = package_wcsdup( root )))
    {
        IPackage_Release( &impl->IPackage_iface );
        return E_OUTOFMEMORY;
    }
    impl->metadata.status = package_metadata_read_at( root, impl_from_IPackageId(id), parse_dependencies,
                                                      &impl->metadata, NULL );
    impl->deployment_status = root ? package_current_deployment( root, impl_from_IPackageId(id) ) : E_INVALIDARG;
    *out = &impl->IPackage_iface;
    return S_OK;
}

/* Build a package from the exact manifest bytes that the catalog already
 * authenticated against its container. This avoids authenticating one read and
 * then re-reading a mutable file for the child's metadata. */
static HRESULT package_create_verified( IPackageId *id, const WCHAR *root, const BYTE *manifest,
                                        DWORD manifest_length, IPackage **out )
{
    struct package *impl;
    HRESULT hr;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        IPackageId_Release( id );
        return E_OUTOFMEMORY;
    }
    impl->IPackage_iface.lpVtbl = &package_vtbl;
    impl->IPackage2_iface.lpVtbl = &package2_vtbl;
    impl->IPackage4_iface.lpVtbl = &package4_vtbl;
    impl->ref = 1;
    impl->id = id;
    if (root && !(impl->root = package_wcsdup( root )))
    {
        IPackage_Release( &impl->IPackage_iface );
        return E_OUTOFMEMORY;
    }
    hr = package_metadata_parse( manifest, manifest_length, impl_from_IPackageId(id), TRUE,
                                 &impl->metadata, NULL );
    /* The catalog verified this exact manifest against the registered
     * container, Ready/mode/provider and root before handing it over. */
    impl->deployment_status = S_OK;
    if (FAILED(hr))
    {
        IPackage_Release( &impl->IPackage_iface );
        return hr;
    }
    *out = &impl->IPackage_iface;
    return S_OK;
}

#include "package_dependencies.h"

#include "nexus_package_query.c"

static HRESULT package_current_deployment( const WCHAR *root, const struct package_id *id )
{
    return package_deployment_current( root, id->full_name );
}

DEFINE_IINSPECTABLE( package_statics, IPackageStatics, struct package_statics, IActivationFactory_iface )

static HRESULT WINAPI package_statics_get_Current( IPackageStatics *iface, IPackage **value )
{
    IPackageId *id;
    WCHAR *root = NULL;
    UINT32 length = 0;
    LONG error;
    HRESULT hr;

    TRACE( "iface %p, value %p\n", iface, value );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(hr = package_id_create( &id ))) return hr;
    if ((error = GetCurrentPackagePath( &length, NULL )) != ERROR_INSUFFICIENT_BUFFER)
    { IPackageId_Release( id ); return HRESULT_FROM_WIN32( error ? error : ERROR_INVALID_DATA ); }
    if (!length || length > 32768)
    { IPackageId_Release( id ); return HRESULT_FROM_WIN32(ERROR_INVALID_DATA); }
    if (!(root = malloc( length * sizeof(WCHAR) )))
    { IPackageId_Release( id ); return E_OUTOFMEMORY; }
    if ((error = GetCurrentPackagePath( &length, root )))
    { free( root ); IPackageId_Release( id ); return HRESULT_FROM_WIN32(error); }
    hr = package_create( id, root, TRUE, value );
    free( root );
    if (SUCCEEDED(hr)) TRACE( "created IPackage %p.\n", *value );
    return hr;
}

static const struct IPackageStaticsVtbl package_statics_vtbl =
{
    package_statics_QueryInterface,
    package_statics_AddRef,
    package_statics_Release,
    /* IInspectable methods */
    package_statics_GetIids,
    package_statics_GetRuntimeClassName,
    package_statics_GetTrustLevel,
    /* IPackageStatics methods */
    package_statics_get_Current,
};

static struct package_statics package_statics =
{
    {&factory_vtbl},
    {&package_statics_vtbl},
    {&nexus_package_query_vtbl},
    1,
};

IActivationFactory *package_factory = &package_statics.IActivationFactory_iface;
