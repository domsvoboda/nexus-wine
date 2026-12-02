/* WinRT hash algorithms backed by CNG.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#define WIDL_using_Windows_Security_Cryptography_Core
#include "private.h"
#include "objbase.h"
#include "bcrypt.h"

#include "windows.security.cryptography.core.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypto);

struct hash_provider
{
    IHashAlgorithmProvider IHashAlgorithmProvider_iface;
    LONG refcount;
    BCRYPT_ALG_HANDLE algorithm;
    const WCHAR *name;
    ULONG length;
};

struct hash_computation
{
    IHashComputation IHashComputation_iface;
    LONG refcount;
    SRWLOCK lock;
    struct hash_provider *provider;
    BCRYPT_HASH_HANDLE handle;
};

static struct hash_provider *provider_from_iface(IHashAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct hash_provider, IHashAlgorithmProvider_iface);
}

static struct hash_computation *computation_from_iface(IHashComputation *iface)
{
    return CONTAINING_RECORD(iface, struct hash_computation, IHashComputation_iface);
}

static HRESULT get_iids(REFIID iid, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out = *iid;
    *count = 1;
    return S_OK;
}

static HRESULT get_trust(TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static BOOL is_inspectable_iid(REFIID iid)
{
    return IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject);
}

static HRESULT WINAPI provider_QueryInterface(IHashAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable_iid(iid) && !IsEqualIID(iid, &IID_IHashAlgorithmProvider)) return E_NOINTERFACE;
    IHashAlgorithmProvider_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI provider_AddRef(IHashAlgorithmProvider *iface)
{
    return InterlockedIncrement(&provider_from_iface(iface)->refcount);
}

static ULONG WINAPI provider_Release(IHashAlgorithmProvider *iface)
{
    struct hash_provider *provider = provider_from_iface(iface);
    ULONG count = InterlockedDecrement(&provider->refcount);

    if (!count)
    {
        BCryptCloseAlgorithmProvider(provider->algorithm, 0);
        free(provider);
    }
    return count;
}

static HRESULT WINAPI provider_GetIids(IHashAlgorithmProvider *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_IHashAlgorithmProvider, count, out);
}

static HRESULT WINAPI provider_GetRuntimeClassName(IHashAlgorithmProvider *iface, HSTRING *out)
{
    const WCHAR *name = RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmProvider;
    return WindowsCreateString(name, wcslen(name), out);
}

static HRESULT WINAPI provider_GetTrustLevel(IHashAlgorithmProvider *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI provider_get_AlgorithmName(IHashAlgorithmProvider *iface, HSTRING *out)
{
    const WCHAR *name = provider_from_iface(iface)->name;
    return WindowsCreateString(name, wcslen(name), out);
}

static HRESULT WINAPI provider_get_HashLength(IHashAlgorithmProvider *iface, UINT32 *out)
{
    if (!out) return E_POINTER;
    *out = provider_from_iface(iface)->length;
    return S_OK;
}

static HRESULT WINAPI provider_HashData(IHashAlgorithmProvider *iface, IBuffer *input, IBuffer **out)
{
    struct hash_provider *provider = provider_from_iface(iface);
    BYTE *data, digest[64];
    UINT32 length;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_data(input, &data, &length))) return hr;
    status = BCryptHash(provider->algorithm, NULL, 0, data, length, digest, provider->length);
    if (status) return HRESULT_FROM_NT(status);
    return crypto_buffer_create(digest, provider->length, out);
}

static HRESULT WINAPI computation_QueryInterface(IHashComputation *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable_iid(iid) && !IsEqualIID(iid, &IID_IHashComputation)) return E_NOINTERFACE;
    IHashComputation_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI computation_AddRef(IHashComputation *iface)
{
    return InterlockedIncrement(&computation_from_iface(iface)->refcount);
}

static ULONG WINAPI computation_Release(IHashComputation *iface)
{
    struct hash_computation *computation = computation_from_iface(iface);
    ULONG count = InterlockedDecrement(&computation->refcount);

    if (!count)
    {
        BCryptDestroyHash(computation->handle);
        IHashAlgorithmProvider_Release(&computation->provider->IHashAlgorithmProvider_iface);
        free(computation);
    }
    return count;
}

static HRESULT WINAPI computation_GetIids(IHashComputation *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_IHashComputation, count, out);
}

static HRESULT WINAPI computation_GetRuntimeClassName(IHashComputation *iface, HSTRING *out)
{
    const WCHAR *name = RuntimeClass_Windows_Security_Cryptography_Core_CryptographicHash;
    return WindowsCreateString(name, wcslen(name), out);
}

static HRESULT WINAPI computation_GetTrustLevel(IHashComputation *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI computation_Append(IHashComputation *iface, IBuffer *input)
{
    struct hash_computation *computation = computation_from_iface(iface);
    BYTE *data;
    UINT32 length;
    NTSTATUS status;
    HRESULT hr;

    if (FAILED(hr = crypto_buffer_data(input, &data, &length))) return hr;
    if (!length) return S_OK;
    AcquireSRWLockExclusive(&computation->lock);
    status = BCryptHashData(computation->handle, data, length, 0);
    ReleaseSRWLockExclusive(&computation->lock);
    return status ? HRESULT_FROM_NT(status) : S_OK;
}

static HRESULT WINAPI computation_GetValueAndReset(IHashComputation *iface, IBuffer **out)
{
    struct hash_computation *computation = computation_from_iface(iface);
    BYTE digest[64] = {0}, *data;
    UINT32 length = computation->provider->length;
    IBuffer *buffer;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_create(digest, length, &buffer))) return hr;
    if (SUCCEEDED(hr = crypto_buffer_data(buffer, &data, &length)))
    {
        AcquireSRWLockExclusive(&computation->lock);
        status = BCryptFinishHash(computation->handle, data, length, 0);
        ReleaseSRWLockExclusive(&computation->lock);
        if (!status)
        {
            *out = buffer;
            return S_OK;
        }
        hr = HRESULT_FROM_NT(status);
    }
    IBuffer_Release(buffer);
    return hr;
}

static const IHashComputationVtbl computation_vtbl =
{
    computation_QueryInterface, computation_AddRef, computation_Release,
    computation_GetIids, computation_GetRuntimeClassName, computation_GetTrustLevel,
    computation_Append, computation_GetValueAndReset,
};

static HRESULT WINAPI provider_CreateHash(IHashAlgorithmProvider *iface, IHashComputation **out)
{
    struct hash_provider *provider = provider_from_iface(iface);
    struct hash_computation *computation;
    NTSTATUS status;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(computation = calloc(1, sizeof(*computation)))) return E_OUTOFMEMORY;
    status = BCryptCreateHash(provider->algorithm, &computation->handle, NULL, 0, NULL, 0, BCRYPT_HASH_REUSABLE_FLAG);
    if (status)
    {
        free(computation);
        return HRESULT_FROM_NT(status);
    }
    computation->IHashComputation_iface.lpVtbl = &computation_vtbl;
    computation->refcount = 1;
    computation->provider = provider;
    IHashAlgorithmProvider_AddRef(iface);
    *out = &computation->IHashComputation_iface;
    return S_OK;
}

static const IHashAlgorithmProviderVtbl provider_vtbl =
{
    provider_QueryInterface, provider_AddRef, provider_Release,
    provider_GetIids, provider_GetRuntimeClassName, provider_GetTrustLevel,
    provider_get_AlgorithmName, provider_get_HashLength, provider_HashData, provider_CreateHash,
};

struct hash_factory
{
    IActivationFactory IActivationFactory_iface;
    IHashAlgorithmProviderStatics IHashAlgorithmProviderStatics_iface;
    LONG refcount;
};

static struct hash_factory *factory_from_iface(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct hash_factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (is_inspectable_iid(iid) || IsEqualIID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualIID(iid, &IID_IHashAlgorithmProviderStatics))
        *out = &factory_from_iface(iface)->IHashAlgorithmProviderStatics_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&factory_from_iface(iface)->refcount);
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&factory_from_iface(iface)->refcount);
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_IHashAlgorithmProviderStatics, count, out);
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *out)
{
    return provider_GetRuntimeClassName(NULL, out);
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(hash_statics, IHashAlgorithmProviderStatics, struct hash_factory, IActivationFactory_iface)

static HRESULT WINAPI hash_statics_OpenAlgorithm(IHashAlgorithmProviderStatics *iface, HSTRING name,
        IHashAlgorithmProvider **out)
{
    static const WCHAR *const algorithms[] =
    {
        BCRYPT_MD5_ALGORITHM, BCRYPT_SHA1_ALGORITHM, BCRYPT_SHA256_ALGORITHM,
        BCRYPT_SHA384_ALGORITHM, BCRYPT_SHA512_ALGORITHM,
    };
    struct hash_provider *provider;
    const WCHAR *algorithm;
    UINT32 name_length;
    NTSTATUS status;
    ULONG size;
    unsigned int i;

    if (!out) return E_POINTER;
    *out = NULL;
    algorithm = WindowsGetStringRawBuffer(name, &name_length);
    if (wcslen(algorithm) != name_length) return E_INVALIDARG;
    for (i = 0; i < ARRAY_SIZE(algorithms); i++)
        if (!_wcsicmp(algorithm, algorithms[i])) break;
    if (i == ARRAY_SIZE(algorithms)) return E_INVALIDARG;

    TRACE("Opening %s.\n", debugstr_w(algorithms[i]));
    if (!(provider = calloc(1, sizeof(*provider)))) return E_OUTOFMEMORY;
    provider->IHashAlgorithmProvider_iface.lpVtbl = &provider_vtbl;
    provider->refcount = 1;
    provider->name = algorithms[i];
    status = BCryptOpenAlgorithmProvider(&provider->algorithm, provider->name, NULL, 0);
    if (!status)
        status = BCryptGetProperty(provider->algorithm, BCRYPT_HASH_LENGTH, (BYTE *)&provider->length,
                sizeof(provider->length), &size, 0);
    if (status)
    {
        if (provider->algorithm) BCryptCloseAlgorithmProvider(provider->algorithm, 0);
        free(provider);
        return HRESULT_FROM_NT(status);
    }
    if (provider->length > 64)
    {
        IHashAlgorithmProvider_Release(&provider->IHashAlgorithmProvider_iface);
        return E_UNEXPECTED;
    }
    *out = &provider->IHashAlgorithmProvider_iface;
    return S_OK;
}

static const IHashAlgorithmProviderStaticsVtbl statics_vtbl =
{
    hash_statics_QueryInterface, hash_statics_AddRef, hash_statics_Release,
    hash_statics_GetIids, hash_statics_GetRuntimeClassName, hash_statics_GetTrustLevel,
    hash_statics_OpenAlgorithm,
};

static struct hash_factory factory =
{
    .IActivationFactory_iface.lpVtbl = &factory_vtbl,
    .IHashAlgorithmProviderStatics_iface.lpVtbl = &statics_vtbl,
    .refcount = 1,
};

IActivationFactory *hash_activation_factory = &factory.IActivationFactory_iface;
