/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Wine-internal package query implementation.
 *
 * Serves INexusPackageQuery (see nexus_package_query.h) to Wine's own
 * appxdeploymentclient module. Every returned Package is built by the existing
 * authenticated constructors in this module; nothing is duplicated here.
 *
 * The catalog is the same user-scoped WineVerifiedXvd registration store that
 * package_deployment_current() and package_dependency_catalog() read. Each
 * record is re-authenticated against its signed container, so a returned
 * Package always corresponds to genuine registered metadata.
 *
 * Included from package.c AFTER package_dependencies.h so the static
 * constructors (package_id_create_installed, package_create_verified,
 * package_dependencies_view_create) and the view/iterator implementations are
 * already in scope.
 */

#include "nexus_package_query.h"
#include "sddl.h"

#define NEXUS_PACKAGE_QUERY_LIMIT 256

struct nexus_package_query
{
    INexusPackageQuery INexusPackageQuery_iface;
};

static inline struct nexus_package_query *impl_from_INexusPackageQuery( INexusPackageQuery *iface )
{
    return CONTAINING_RECORD( iface, struct nexus_package_query, INexusPackageQuery_iface );
}

/* The interface is a second vtable on the process-lifetime package factory, so
 * it shares that object's refcount and canonical IUnknown. */
static HRESULT WINAPI nexus_package_query_QueryInterface( INexusPackageQuery *iface, REFIID iid, void **out )
{
    struct package_statics *impl = CONTAINING_RECORD( iface, struct package_statics, INexusPackageQuery_iface );

    return factory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI nexus_package_query_AddRef( INexusPackageQuery *iface )
{
    struct package_statics *impl = CONTAINING_RECORD( iface, struct package_statics, INexusPackageQuery_iface );

    return factory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI nexus_package_query_Release( INexusPackageQuery *iface )
{
    struct package_statics *impl = CONTAINING_RECORD( iface, struct package_statics, INexusPackageQuery_iface );

    return factory_Release( &impl->IActivationFactory_iface );
}

static HRESULT WINAPI nexus_package_query_GetIids( INexusPackageQuery *iface, ULONG *count, IID **iids )
{
    if (count) *count = 0;
    if (iids) *iids = NULL;
    if (!count || !iids) return E_INVALIDARG;
    if (!(*iids = CoTaskMemAlloc( sizeof(**iids) ))) return E_OUTOFMEMORY;
    **iids = IID_INexusPackageQuery;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI nexus_package_query_GetRuntimeClassName( INexusPackageQuery *iface, HSTRING *name )
{
    /* Deliberately not a Windows runtime class name: this interface is a Wine
     * extension and must never be advertised as a public WinRT type. */
    static const WCHAR class_name[] = L"Wine.Internal.NexusPackageQuery";

    if (!name) return E_INVALIDARG;
    *name = NULL;
    return WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, name );
}

static HRESULT WINAPI nexus_package_query_GetTrustLevel( INexusPackageQuery *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

/* Returns TRUE when the caller-supplied SID designates the current user.
 * NULL and empty both mean "current user". A malformed SID is an error, never
 * silently treated as the current user. */
static HRESULT nexus_package_query_current_sid( const WCHAR *sid, BOOL *is_current )
{
    HANDLE token = NULL;
    BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    WCHAR *current = NULL, *requested = NULL;
    DWORD length = 0;
    PSID requested_sid = NULL;
    HRESULT hr = E_FAIL;
    BOOL equal = FALSE;

    *is_current = FALSE;
    if (!sid || !sid[0]) { *is_current = TRUE; return S_OK; }

    if (!OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token )) return HRESULT_FROM_WIN32( GetLastError() );
    if (!GetTokenInformation( token, TokenUser, buffer, sizeof(buffer), &length ))
    { hr = HRESULT_FROM_WIN32( GetLastError() ); goto done; }
    if (!ConvertSidToStringSidW( ((TOKEN_USER *)buffer)->User.Sid, &current ))
    { hr = HRESULT_FROM_WIN32( GetLastError() ); goto done; }

    /* Validate the requested string as a SID before comparing, so a malformed
     * value is reported rather than compared as text. */
    if (!ConvertStringSidToSidW( sid, &requested_sid ))
    { hr = E_INVALIDARG; goto done; }
    if (!ConvertSidToStringSidW( requested_sid, &requested ))
    { hr = HRESULT_FROM_WIN32( GetLastError() ); goto done; }
    equal = CompareStringOrdinal( current, -1, requested, -1, TRUE ) == CSTR_EQUAL;
    *is_current = equal;
    hr = S_OK;

done:
    if (requested_sid) LocalFree( requested_sid );
    if (requested) LocalFree( requested );
    if (current) LocalFree( current );
    if (token) CloseHandle( token );
    return hr;
}

/* Classify one authenticated record from its parsed manifest metadata. */
static UINT32 nexus_package_query_classify( const struct package_metadata *metadata )
{
    if (metadata->framework) return NEXUS_PACKAGE_TYPE_FRAMEWORK;
    if (metadata->resource) return NEXUS_PACKAGE_TYPE_RESOURCE;
    /* A supplemental package that declares a main-package dependency is an
     * optional package, not a main package. */
    if (metadata->main_dependency_count || metadata->main_dependencies_unsupported)
        return NEXUS_PACKAGE_TYPE_OPTIONAL;
    return NEXUS_PACKAGE_TYPE_MAIN;
}

static HRESULT WINAPI nexus_package_query_FindByTypes( INexusPackageQuery *iface, const WCHAR *sid,
                                                       UINT32 types, IIterable_Package **out )
{
    static const WCHAR registered[] = L"Software\\Wine\\Appx\\RegisteredPackages";
    IPackage **items = NULL;
    UINT32 item_count = 0, requested;
    DWORD subkeys = 0, max_key = 0;
    HKEY root_key = NULL, key = NULL;
    BOOL is_current;
    LONG error;
    HRESULT hr;

    TRACE( "iface %p, sid %s, types %#x, out %p.\n", iface, debugstr_w( sid ), types, out );

    if (!out) return E_POINTER;
    *out = NULL;

    if (FAILED(hr = nexus_package_query_current_sid( sid, &is_current ))) return hr;
    /* The catalog is HKCU-scoped. Another user's packages are not readable here
     * and are never substituted with the current user's. */
    if (!is_current) return E_ACCESSDENIED;

    /* None (0) is the default inventorying value, not "empty". All is valid.
     * Classes with no truthful source in this catalog are unsupported. */
    requested = (types == NEXUS_PACKAGE_TYPE_NONE || types == NEXUS_PACKAGE_TYPE_ALL) ?
                NEXUS_PACKAGE_TYPE_SUPPORTED : (types & NEXUS_PACKAGE_TYPE_SUPPORTED);
    if (!requested) return HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED );

    if ((error = RegOpenKeyExW( HKEY_CURRENT_USER, registered, 0, KEY_READ, &root_key )))
    {
        /* No catalog at all is a genuine empty inventory, not a failure. */
        if (error != ERROR_FILE_NOT_FOUND) return HRESULT_FROM_WIN32( error );
        /* Fall through with subkeys == 0: the same view construction below
         * publishes an empty iterable, so there is one code path. */
    }
    else
    {
        if ((error = RegQueryInfoKeyW( root_key, NULL, NULL, NULL, &subkeys, &max_key,
                                       NULL, NULL, NULL, NULL, NULL, NULL )))
        { hr = HRESULT_FROM_WIN32( error ); goto done; }
        if (max_key >= 360 || subkeys > NEXUS_PACKAGE_QUERY_LIMIT)
        { hr = HRESULT_FROM_WIN32( ERROR_NOT_SUPPORTED ); goto done; }
    }
    if (subkeys && !(items = calloc( subkeys, sizeof(*items) )))
    { hr = E_OUTOFMEMORY; goto done; }

    for (DWORD i = 0; i < subkeys; ++i)
    {
        WCHAR name[360];
        DWORD name_length = ARRAY_SIZE(name), ready, mode;
        WCHAR *provider = NULL, *registered_root = NULL, *container = NULL;
        BYTE *manifest = NULL;
        DWORD manifest_length = 0;
        struct package_metadata metadata;
        struct package_manifest_identity identity;
        IPackageId *package_id = NULL;
        IPackage *package = NULL;
        UINT32 klass;

        memset( &metadata, 0, sizeof(metadata) );
        memset( &identity, 0, sizeof(identity) );
        if ((error = RegEnumKeyExW( root_key, i, name, &name_length, NULL, NULL, NULL, NULL )))
        { hr = HRESULT_FROM_WIN32( error ); goto done; }
        if ((error = RegOpenKeyExW( root_key, name, 0, KEY_READ, &key )))
        { hr = HRESULT_FROM_WIN32( error ); goto done; }
        /* Registration publishes Ready last. A new key may not even have the
         * flag yet; neither that key nor Ready=0 is part of the inventory.
         * Once published, malformed records must still fail validation. */
        hr = package_deployment_reg_dword( key, L"Ready", &ready );
        if (hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) || (SUCCEEDED(hr) && !ready))
        {
            hr = S_OK;
            goto next;
        }
        if (FAILED(hr)) goto next;
        if (ready != 1) { hr = HRESULT_FROM_WIN32( ERROR_INVALID_DATA ); goto next; }
        if (FAILED(hr = package_deployment_reg_string( key, L"Provider", &provider )))
            goto next;
        if (wcscmp( provider, package_deployment_provider )) goto next;
        if (FAILED(hr = package_deployment_reg_dword( key, L"InstallationMode", &mode )) || mode != 0 ||
            FAILED(hr = package_deployment_reg_string( key, L"Root", &registered_root )) ||
            FAILED(hr = package_deployment_reg_string( key, L"Container", &container )))
        {
            /* A record claiming this provider but incomplete is an error, not
             * something to omit: that would misrepresent the catalog. */
            if (hr != E_OUTOFMEMORY) hr = HRESULT_FROM_WIN32( ERROR_INVALID_DATA );
            goto next;
        }
        /* A record that cannot be re-authenticated is an error, never a silent
         * omission: reporting a shorter list would claim a complete inventory
         * of the catalog while hiding a registration. */
        if (FAILED(hr = package_deployment_manifest( registered_root, &manifest, &manifest_length )))
            goto next;
        if (FAILED(hr = package_container_verify_metadata( container, name, manifest, manifest_length )))
            goto next;
        /* Dependencies must be parsed: the classifier reads main-dependency
         * fields to tell an optional package from a main one. */
        if (FAILED(hr = package_metadata_parse( manifest, manifest_length, NULL, TRUE,
                                                &metadata, &identity )))
            goto next;
        klass = nexus_package_query_classify( &metadata );
        if (!(klass & requested)) goto next;

        if (FAILED(hr = package_id_create_installed( name, identity.publisher, &package_id )))
            goto next;
        /* package_create_verified() takes ownership of package_id and releases
         * it on every failure path, so there is nothing to release here. */
        if (FAILED(hr = package_create_verified( package_id, registered_root, manifest,
                                                 manifest_length, &package )))
            goto next;
        items[item_count++] = package;
        hr = S_OK;
next:
        package_metadata_clear( &metadata );
        free( manifest );
        free( provider );
        free( registered_root );
        free( container );
        if (key) { RegCloseKey( key ); key = NULL; }
        if (FAILED(hr)) goto done;
    }

    {
        IVectorView_Package *view = NULL;
        IIterable_Package *iterable = NULL;

        if (FAILED(hr = package_dependencies_view_create( items, item_count, &view ))) goto done;
        items = NULL;
        if (FAILED(hr = IVectorView_Package_QueryInterface( view, &IID_IIterable_Package,
                                                            (void **)&iterable )))
        { IVectorView_Package_Release( view ); goto done; }
        IVectorView_Package_Release( view );
        *out = iterable;
    }
    hr = S_OK;

done:
    if (key) RegCloseKey( key );
    if (root_key) RegCloseKey( root_key );
    if (items)
    {
        for (UINT32 i = 0; i < item_count; ++i) if (items[i]) IPackage_Release( items[i] );
        free( items );
    }
    return hr;
}

static const struct INexusPackageQueryVtbl nexus_package_query_vtbl =
{
    nexus_package_query_QueryInterface,
    nexus_package_query_AddRef,
    nexus_package_query_Release,
    nexus_package_query_GetIids,
    nexus_package_query_GetRuntimeClassName,
    nexus_package_query_GetTrustLevel,
    nexus_package_query_FindByTypes,
};
