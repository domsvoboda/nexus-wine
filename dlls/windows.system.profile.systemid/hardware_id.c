/* Package-specific local hardware identification.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "private.h"
#include "appmodel.h"
#include "bcrypt.h"
#include "initguid.h"
#include "robuffer.h"
#include "objbase.h"

WINE_DEFAULT_DEBUG_CHANNEL(systemid);

#define SMBIOS_PROVIDER 0x52534d42 /* RSMB */

struct hardware_token
{
    IHardwareToken IHardwareToken_iface;
    LONG ref;
    USHORT id[6];
    UINT32 length;
};

static struct hardware_token *impl_from_IHardwareToken( IHardwareToken *iface )
{
    return CONTAINING_RECORD( iface, struct hardware_token, IHardwareToken_iface );
}

static HRESULT WINAPI token_QueryInterface( IHardwareToken *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_IHardwareToken )) return E_NOINTERFACE;
    IHardwareToken_AddRef( (*out = iface) );
    return S_OK;
}

static ULONG WINAPI token_AddRef( IHardwareToken *iface )
{
    return InterlockedIncrement( &impl_from_IHardwareToken( iface )->ref );
}

static ULONG WINAPI token_Release( IHardwareToken *iface )
{
    struct hardware_token *token = impl_from_IHardwareToken( iface );
    ULONG ref = InterlockedDecrement( &token->ref );
    if (!ref) free( token );
    return ref;
}

static HRESULT WINAPI token_GetIids( IHardwareToken *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc( sizeof(**iids) ))) return E_OUTOFMEMORY;
    **iids = IID_IHardwareToken;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI token_GetRuntimeClassName( IHardwareToken *iface, HSTRING *out )
{
    static const WCHAR name[] = L"Windows.System.Profile.HardwareToken";
    if (!out) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, out );
}

static HRESULT WINAPI token_GetTrustLevel( IHardwareToken *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI token_get_Id( IHardwareToken *iface, IBuffer **out )
{
    static const WCHAR class_name[] = L"Windows.Storage.Streams.Buffer";
    struct hardware_token *token = impl_from_IHardwareToken( iface );
    IBufferByteAccess *access;
    IBufferFactory *factory;
    HSTRING_HEADER header;
    HSTRING name;
    IBuffer *buffer;
    BYTE *bytes;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = WindowsCreateStringReference( class_name, ARRAY_SIZE(class_name) - 1, &header, &name )) ||
        FAILED(hr = RoGetActivationFactory( name, &IID_IBufferFactory, (void **)&factory ))) return hr;
    hr = IBufferFactory_Create( factory, token->length, &buffer );
    IBufferFactory_Release( factory );
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access )))
    {
        if (SUCCEEDED(hr = IBufferByteAccess_Buffer( access, &bytes )))
        {
            memcpy( bytes, token->id, token->length );
            hr = IBuffer_put_Length( buffer, token->length );
        }
        IBufferByteAccess_Release( access );
    }
    if (FAILED(hr)) IBuffer_Release( buffer );
    else *out = buffer;
    return hr;
}

static HRESULT WINAPI token_get_attestation( IHardwareToken *iface, IBuffer **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const IHardwareTokenVtbl token_vtbl =
{
    token_QueryInterface, token_AddRef, token_Release, token_GetIids,
    token_GetRuntimeClassName, token_GetTrustLevel, token_get_Id,
    token_get_attestation, token_get_attestation,
};

static HRESULT append_component( struct hardware_token *token, USHORT type, UCHAR *family, ULONG family_bytes,
                                 void *data, ULONG size )
{
    USHORT *record = token->id + token->length / sizeof(*record);
    UCHAR digest[32];
    NTSTATUS status;

    status = BCryptHash( BCRYPT_HMAC_SHA256_ALG_HANDLE, family, family_bytes, data, size, digest, sizeof(digest) );
    if (status) return HRESULT_FROM_NT(status);
    record[0] = type;
    record[1] = digest[0] | (digest[1] << 8);
    token->length += 2 * sizeof(*record);
    return S_OK;
}

static HRESULT WINAPI hardware_statics_GetPackageSpecificToken( IHardwareIdentificationStatics *iface,
                                                                IBuffer *nonce, IHardwareToken **out )
{
    struct hardware_token *token;
    MEMORYSTATUSEX memory = { .dwLength = sizeof(memory) };
    WCHAR family[MAX_PATH];
    UINT32 family_size = ARRAY_SIZE(family), nonce_length;
    UINT32 bytes, cpu[3];
    SYSTEM_INFO system;
    void *firmware;
    DWORD size;
    HRESULT hr;
    LONG error;

    TRACE( "iface %p, nonce %p, out %p.\n", iface, nonce, out );
    if (!out) return E_POINTER;
    *out = NULL;
    if (nonce)
    {
        if (FAILED(hr = IBuffer_get_Length( nonce, &nonce_length ))) return hr;
        if (nonce_length) return E_NOTIMPL; /* A nonce requires signed attestation. */
    }

    error = GetCurrentPackageFamilyName( &family_size, family );
    if (error) return HRESULT_FROM_WIN32(error);
    bytes = (family_size - 1) * sizeof(*family);
    if (!(token = calloc( 1, sizeof(*token) ))) return E_OUTOFMEMORY;
    token->IHardwareToken_iface.lpVtbl = &token_vtbl;
    token->ref = 1;

    GetNativeSystemInfo( &system );
    cpu[0] = system.wProcessorArchitecture;
    cpu[1] = system.wProcessorLevel;
    cpu[2] = system.wProcessorRevision;
    hr = append_component( token, 1, (BYTE *)family, bytes, cpu, sizeof(cpu) );
    if (SUCCEEDED(hr) && GlobalMemoryStatusEx( &memory ))
        hr = append_component( token, 2, (BYTE *)family, bytes, &memory.ullTotalPhys, sizeof(memory.ullTotalPhys) );

    /* Raw SMBIOS data, if provided by the host, contributes a package-scoped
     * component hash. The buffer exposes only the documented ASHWID records. */
    if (SUCCEEDED(hr) && (size = GetSystemFirmwareTable( SMBIOS_PROVIDER, 0, NULL, 0 )))
    {
        if (!(firmware = malloc( size ))) hr = E_OUTOFMEMORY;
        else
        {
            if (GetSystemFirmwareTable( SMBIOS_PROVIDER, 0, firmware, size ) == size)
                hr = append_component( token, 9, (BYTE *)family, bytes, firmware, size );
            free( firmware );
        }
    }

    if (FAILED(hr)) IHardwareToken_Release( &token->IHardwareToken_iface );
    else *out = &token->IHardwareToken_iface;
    return hr;
}

static IActivationFactory hardware_factory_iface;
static IHardwareIdentificationStatics hardware_statics_iface;

static HRESULT WINAPI hardware_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IHardwareIdentificationStatics )) *out = &hardware_statics_iface;
    else if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
             IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef( iface );
    return S_OK;
}

static LONG factory_ref = 1;
static ULONG WINAPI hardware_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &factory_ref ); }
static ULONG WINAPI hardware_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &factory_ref ); }

static HRESULT WINAPI hardware_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc( 2 * sizeof(**iids) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IActivationFactory;
    (*iids)[1] = IID_IHardwareIdentificationStatics;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI hardware_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *out )
{
    static const WCHAR name[] = L"Windows.System.Profile.HardwareIdentification";
    if (!out) return E_POINTER;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, out );
}

static HRESULT WINAPI hardware_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI hardware_factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl hardware_factory_vtbl =
{
    hardware_factory_QueryInterface, hardware_factory_AddRef, hardware_factory_Release,
    hardware_factory_GetIids, hardware_factory_GetRuntimeClassName, hardware_factory_GetTrustLevel,
    hardware_factory_ActivateInstance,
};

static HRESULT WINAPI hardware_statics_QueryInterface( IHardwareIdentificationStatics *iface, REFIID iid, void **out )
{
    return IActivationFactory_QueryInterface( &hardware_factory_iface, iid, out );
}

static ULONG WINAPI hardware_statics_AddRef( IHardwareIdentificationStatics *iface )
{
    return IActivationFactory_AddRef( &hardware_factory_iface );
}

static ULONG WINAPI hardware_statics_Release( IHardwareIdentificationStatics *iface )
{
    return IActivationFactory_Release( &hardware_factory_iface );
}

static HRESULT WINAPI hardware_statics_GetIids( IHardwareIdentificationStatics *iface, ULONG *count, IID **iids )
{
    return IActivationFactory_GetIids( &hardware_factory_iface, count, iids );
}

static HRESULT WINAPI hardware_statics_GetRuntimeClassName( IHardwareIdentificationStatics *iface, HSTRING *out )
{
    return IActivationFactory_GetRuntimeClassName( &hardware_factory_iface, out );
}

static HRESULT WINAPI hardware_statics_GetTrustLevel( IHardwareIdentificationStatics *iface, TrustLevel *out )
{
    return IActivationFactory_GetTrustLevel( &hardware_factory_iface, out );
}

static const IHardwareIdentificationStaticsVtbl hardware_statics_vtbl =
{
    hardware_statics_QueryInterface, hardware_statics_AddRef, hardware_statics_Release,
    hardware_statics_GetIids, hardware_statics_GetRuntimeClassName, hardware_statics_GetTrustLevel,
    hardware_statics_GetPackageSpecificToken,
};

static IActivationFactory hardware_factory_iface = { &hardware_factory_vtbl };
static IHardwareIdentificationStatics hardware_statics_iface = { &hardware_statics_vtbl };
IActivationFactory *hardware_id_factory = &hardware_factory_iface;
