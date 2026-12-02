/* WinRT symmetric encryption backed by CNG.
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

struct algorithm
{
    const WCHAR *name;
    const WCHAR *cng;
    const WCHAR *mode;
    ULONG flags;
};

#define SYMMETRIC_NAMES(X) \
    X(DesCbc,        "DES_CBC",        DES, CBC, 0) \
    X(DesEcb,        "DES_ECB",        DES, ECB, 0) \
    X(TripleDesCbc,  "3DES_CBC",       3DES, CBC, 0) \
    X(TripleDesEcb,  "3DES_ECB",       3DES, ECB, 0) \
    X(Rc2Cbc,        "RC2_CBC",        RC2, CBC, 0) \
    X(Rc2Ecb,        "RC2_ECB",        RC2, ECB, 0) \
    X(AesCbc,        "AES_CBC",        AES, CBC, 0) \
    X(AesEcb,        "AES_ECB",        AES, ECB, 0) \
    X(AesGcm,        "AES_GCM",        AES, GCM, 0) \
    X(AesCcm,        "AES_CCM",        AES, CCM, 0) \
    X(AesCbcPkcs7,   "AES_CBC_PKCS7",  AES, CBC, BCRYPT_BLOCK_PADDING) \
    X(AesEcbPkcs7,   "AES_ECB_PKCS7",  AES, ECB, BCRYPT_BLOCK_PADDING) \
    X(DesCbcPkcs7,   "DES_CBC_PKCS7",  DES, CBC, BCRYPT_BLOCK_PADDING) \
    X(DesEcbPkcs7,   "DES_ECB_PKCS7",  DES, ECB, BCRYPT_BLOCK_PADDING) \
    X(TripleDesCbcPkcs7, "3DES_CBC_PKCS7", 3DES, CBC, BCRYPT_BLOCK_PADDING) \
    X(TripleDesEcbPkcs7, "3DES_ECB_PKCS7", 3DES, ECB, BCRYPT_BLOCK_PADDING) \
    X(Rc2CbcPkcs7,   "RC2_CBC_PKCS7",  RC2, CBC, BCRYPT_BLOCK_PADDING) \
    X(Rc2EcbPkcs7,   "RC2_ECB_PKCS7",  RC2, ECB, BCRYPT_BLOCK_PADDING) \
    X(Rc4,           "RC4",            RC4, STREAM, 0)

#define BCRYPT_CHAIN_MODE_STREAM NULL
#define ALGORITHM(method, name, cng, mode, flags) { L##name, BCRYPT_##cng##_ALGORITHM, BCRYPT_CHAIN_MODE_##mode, flags },
static const struct algorithm algorithms[] = { SYMMETRIC_NAMES(ALGORITHM) };
#undef ALGORITHM

struct symmetric_provider
{
    ISymmetricKeyAlgorithmProvider ISymmetricKeyAlgorithmProvider_iface;
    LONG refcount;
    const struct algorithm *algorithm;
    BCRYPT_ALG_HANDLE handle;
    ULONG block_length;
};

struct symmetric_key
{
    ICryptographicKey ICryptographicKey_iface;
    LONG refcount;
    SRWLOCK lock;
    struct symmetric_provider *provider;
    BCRYPT_KEY_HANDLE handle;
    UINT32 size;
};

struct symmetric_factory
{
    IActivationFactory IActivationFactory_iface;
    union
    {
        ISymmetricAlgorithmNamesStatics ISymmetricAlgorithmNamesStatics_iface;
        ISymmetricKeyAlgorithmProviderStatics ISymmetricKeyAlgorithmProviderStatics_iface;
        ICryptographicEngineStatics ICryptographicEngineStatics_iface;
    } statics;
    LONG refcount;
    const WCHAR *name;
    const IID *iid;
};

static HRESULT get_iids(REFIID iid, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc(sizeof(**out)))) return E_OUTOFMEMORY;
    **out = *iid;
    *count = 1;
    return S_OK;
}

static HRESULT get_name(const WCHAR *name, HSTRING *out)
{
    return out ? WindowsCreateString(name, wcslen(name), out) : E_POINTER;
}

static HRESULT get_trust(TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static BOOL is_inspectable(REFIID iid)
{
    return IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject);
}

static inline struct symmetric_key *key_from_iface(ICryptographicKey *iface)
{
    return CONTAINING_RECORD(iface, struct symmetric_key, ICryptographicKey_iface);
}

static HRESULT WINAPI key_QueryInterface(ICryptographicKey *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable(iid) && !IsEqualIID(iid, &IID_ICryptographicKey)) return E_NOINTERFACE;
    ICryptographicKey_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI key_AddRef(ICryptographicKey *iface)
{
    return InterlockedIncrement(&key_from_iface(iface)->refcount);
}

static ULONG WINAPI key_Release(ICryptographicKey *iface)
{
    struct symmetric_key *key = key_from_iface(iface);
    ULONG count = InterlockedDecrement(&key->refcount);

    if (!count)
    {
        BCryptDestroyKey(key->handle);
        ISymmetricKeyAlgorithmProvider_Release(&key->provider->ISymmetricKeyAlgorithmProvider_iface);
        free(key);
    }
    return count;
}

static HRESULT WINAPI key_GetIids(ICryptographicKey *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_ICryptographicKey, count, out);
}

static HRESULT WINAPI key_GetRuntimeClassName(ICryptographicKey *iface, HSTRING *out)
{
    return get_name(RuntimeClass_Windows_Security_Cryptography_Core_CryptographicKey, out);
}

static HRESULT WINAPI key_GetTrustLevel(ICryptographicKey *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI key_get_KeySize(ICryptographicKey *iface, UINT32 *size)
{
    if (!size) return E_POINTER;
    *size = key_from_iface(iface)->size;
    return S_OK;
}

static HRESULT unsupported_buffer(IBuffer **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI key_ExportDefaultPrivateKeyBlobType(ICryptographicKey *iface, IBuffer **out)
{
    return unsupported_buffer(out);
}

static HRESULT WINAPI key_ExportPrivateKeyWithBlobType(ICryptographicKey *iface,
        CryptographicPrivateKeyBlobType type, IBuffer **out)
{
    return unsupported_buffer(out);
}

static HRESULT WINAPI key_ExportDefaultPublicKeyBlobType(ICryptographicKey *iface, IBuffer **out)
{
    return unsupported_buffer(out);
}

static HRESULT WINAPI key_ExportPublicKeyWithBlobType(ICryptographicKey *iface,
        CryptographicPublicKeyBlobType type, IBuffer **out)
{
    return unsupported_buffer(out);
}

static const ICryptographicKeyVtbl key_vtbl =
{
    key_QueryInterface, key_AddRef, key_Release,
    key_GetIids, key_GetRuntimeClassName, key_GetTrustLevel, key_get_KeySize,
    key_ExportDefaultPrivateKeyBlobType, key_ExportPrivateKeyWithBlobType,
    key_ExportDefaultPublicKeyBlobType, key_ExportPublicKeyWithBlobType,
};

static inline struct symmetric_provider *provider_from_iface(ISymmetricKeyAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct symmetric_provider, ISymmetricKeyAlgorithmProvider_iface);
}

static HRESULT WINAPI provider_QueryInterface(ISymmetricKeyAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable(iid) && !IsEqualIID(iid, &IID_ISymmetricKeyAlgorithmProvider)) return E_NOINTERFACE;
    ISymmetricKeyAlgorithmProvider_AddRef(iface);
    *out = iface;
    return S_OK;
}

static ULONG WINAPI provider_AddRef(ISymmetricKeyAlgorithmProvider *iface)
{
    return InterlockedIncrement(&provider_from_iface(iface)->refcount);
}

static ULONG WINAPI provider_Release(ISymmetricKeyAlgorithmProvider *iface)
{
    struct symmetric_provider *provider = provider_from_iface(iface);
    ULONG count = InterlockedDecrement(&provider->refcount);

    if (!count)
    {
        BCryptCloseAlgorithmProvider(provider->handle, 0);
        free(provider);
    }
    return count;
}

static HRESULT WINAPI provider_GetIids(ISymmetricKeyAlgorithmProvider *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_ISymmetricKeyAlgorithmProvider, count, out);
}

static HRESULT WINAPI provider_GetRuntimeClassName(ISymmetricKeyAlgorithmProvider *iface, HSTRING *out)
{
    return get_name(RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider, out);
}

static HRESULT WINAPI provider_GetTrustLevel(ISymmetricKeyAlgorithmProvider *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI provider_get_AlgorithmName(ISymmetricKeyAlgorithmProvider *iface, HSTRING *out)
{
    return get_name(provider_from_iface(iface)->algorithm->name, out);
}

static HRESULT WINAPI provider_get_BlockLength(ISymmetricKeyAlgorithmProvider *iface, UINT32 *out)
{
    if (!out) return E_POINTER;
    *out = provider_from_iface(iface)->block_length;
    return S_OK;
}

static HRESULT WINAPI provider_CreateSymmetricKey(ISymmetricKeyAlgorithmProvider *iface, IBuffer *buffer,
        ICryptographicKey **out)
{
    struct symmetric_provider *provider = provider_from_iface(iface);
    struct symmetric_key *key;
    UINT32 length;
    BYTE *data;
    HRESULT hr;
    NTSTATUS status;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = crypto_buffer_data(buffer, &data, &length))) return hr;
    if (!length || length > UINT_MAX / 8) return E_INVALIDARG;
    if (!(key = calloc(1, sizeof(*key)))) return E_OUTOFMEMORY;
    status = BCryptGenerateSymmetricKey(provider->handle, &key->handle, NULL, 0, data, length, 0);
    if (status)
    {
        free(key);
        return HRESULT_FROM_NT(status);
    }
    key->ICryptographicKey_iface.lpVtbl = &key_vtbl;
    key->refcount = 1;
    key->provider = provider;
    key->size = length * 8;
    ISymmetricKeyAlgorithmProvider_AddRef(iface);
    *out = &key->ICryptographicKey_iface;
    return S_OK;
}

static const ISymmetricKeyAlgorithmProviderVtbl provider_vtbl =
{
    provider_QueryInterface, provider_AddRef, provider_Release,
    provider_GetIids, provider_GetRuntimeClassName, provider_GetTrustLevel,
    provider_get_AlgorithmName, provider_get_BlockLength, provider_CreateSymmetricKey,
};

static inline struct symmetric_factory *factory_from_iface(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct symmetric_factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct symmetric_factory *factory = factory_from_iface(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (is_inspectable(iid) || IsEqualIID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualIID(iid, factory->iid)) *out = &factory->statics;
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
    return get_iids(factory_from_iface(iface)->iid, count, out);
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *out)
{
    return get_name(factory_from_iface(iface)->name, out);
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

DEFINE_IINSPECTABLE_(names, ISymmetricAlgorithmNamesStatics, struct symmetric_factory,
        names_from_iface, statics.ISymmetricAlgorithmNamesStatics_iface, &impl->IActivationFactory_iface)
DEFINE_IINSPECTABLE_(provider_statics, ISymmetricKeyAlgorithmProviderStatics, struct symmetric_factory,
        provider_statics_from_iface, statics.ISymmetricKeyAlgorithmProviderStatics_iface, &impl->IActivationFactory_iface)
DEFINE_IINSPECTABLE_(engine, ICryptographicEngineStatics, struct symmetric_factory,
        engine_from_iface, statics.ICryptographicEngineStatics_iface, &impl->IActivationFactory_iface)

#define GET_NAME(method, name, cng, mode, flags) \
    static HRESULT WINAPI names_get_##method(ISymmetricAlgorithmNamesStatics *iface, HSTRING *out) \
    { \
        return get_name(L##name, out); \
    }
SYMMETRIC_NAMES(GET_NAME)
#undef GET_NAME

#define NAME_ENTRY(method, name, cng, mode, flags) names_get_##method,
static const ISymmetricAlgorithmNamesStaticsVtbl names_vtbl =
{
    names_QueryInterface, names_AddRef, names_Release,
    names_GetIids, names_GetRuntimeClassName, names_GetTrustLevel,
    SYMMETRIC_NAMES(NAME_ENTRY)
};
#undef NAME_ENTRY

static HRESULT WINAPI provider_statics_OpenAlgorithm(ISymmetricKeyAlgorithmProviderStatics *iface,
        HSTRING name, ISymmetricKeyAlgorithmProvider **out)
{
    struct symmetric_provider *provider;
    const struct algorithm *algorithm = NULL;
    const WCHAR *value;
    UINT32 length;
    ULONG size;
    NTSTATUS status;

    if (!out) return E_POINTER;
    *out = NULL;
    value = WindowsGetStringRawBuffer(name, &length);
    if (wcslen(value) != length) return E_INVALIDARG;
    for (unsigned int i = 0; i < ARRAY_SIZE(algorithms); ++i)
    {
        if (_wcsicmp(algorithms[i].name, value)) continue;
        algorithm = &algorithms[i];
        break;
    }
    if (!algorithm) return E_INVALIDARG;

    TRACE("Opening %s.\n", debugstr_w(algorithm->name));
    if (!(provider = calloc(1, sizeof(*provider)))) return E_OUTOFMEMORY;
    status = BCryptOpenAlgorithmProvider(&provider->handle, algorithm->cng, NULL, 0);
    if (!status && algorithm->mode)
        status = BCryptSetProperty(provider->handle, BCRYPT_CHAINING_MODE, (BYTE *)algorithm->mode,
                (wcslen(algorithm->mode) + 1) * sizeof(WCHAR), 0);
    if (!status && algorithm->mode)
        status = BCryptGetProperty(provider->handle, BCRYPT_BLOCK_LENGTH, (BYTE *)&provider->block_length,
                sizeof(provider->block_length), &size, 0);
    if (status)
    {
        if (provider->handle) BCryptCloseAlgorithmProvider(provider->handle, 0);
        free(provider);
        return HRESULT_FROM_NT(status);
    }
    if (!algorithm->mode) provider->block_length = 1;
    provider->ISymmetricKeyAlgorithmProvider_iface.lpVtbl = &provider_vtbl;
    provider->refcount = 1;
    provider->algorithm = algorithm;
    *out = &provider->ISymmetricKeyAlgorithmProvider_iface;
    return S_OK;
}

static const ISymmetricKeyAlgorithmProviderStaticsVtbl provider_statics_vtbl =
{
    provider_statics_QueryInterface, provider_statics_AddRef, provider_statics_Release,
    provider_statics_GetIids, provider_statics_GetRuntimeClassName, provider_statics_GetTrustLevel,
    provider_statics_OpenAlgorithm,
};

static HRESULT cipher_data(BOOL encrypt, ICryptographicKey *iface, IBuffer *buffer, IBuffer *iv, IBuffer **out)
{
    NTSTATUS (WINAPI *cipher)(BCRYPT_KEY_HANDLE, UCHAR *, ULONG, void *, UCHAR *, ULONG, UCHAR *, ULONG, ULONG *, ULONG);
    BYTE vector[16] = {0}, iv_copy[16], *input, *iv_data, *result = NULL;
    UINT32 input_length, iv_length = 0, supplied_length;
    struct symmetric_key *key;
    const WCHAR *mode;
    ULONG result_length, result_capacity = 0;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (is_asymmetric_key(iface)) return asymmetric_crypt(encrypt, iface, buffer, iv, out);
    if (!iface || iface->lpVtbl != &key_vtbl) return E_INVALIDARG;
    key = key_from_iface(iface);
    mode = key->provider->algorithm->mode;
    if (mode && (!wcscmp(mode, BCRYPT_CHAIN_MODE_GCM) || !wcscmp(mode, BCRYPT_CHAIN_MODE_CCM)))
        return E_INVALIDARG;
    if (FAILED(hr = crypto_buffer_data(buffer, &input, &input_length))) return hr;

    if (mode && !wcscmp(mode, BCRYPT_CHAIN_MODE_CBC))
        iv_length = key->provider->block_length;
    if (iv_length > sizeof(vector)) return E_UNEXPECTED;
    if (iv)
    {
        if (FAILED(hr = crypto_buffer_data(iv, &iv_data, &supplied_length))) return hr;
        if (supplied_length != iv_length) return E_INVALIDARG;
        if (iv_length) memcpy(vector, iv_data, iv_length);
    }

    cipher = encrypt ? BCryptEncrypt : BCryptDecrypt;
    memcpy(iv_copy, vector, iv_length);
    AcquireSRWLockExclusive(&key->lock);
    status = cipher(key->handle, input, input_length, NULL, iv_length ? iv_copy : NULL, iv_length,
            NULL, 0, &result_length, key->provider->algorithm->flags);
    if (!status)
    {
        result_capacity = result_length;
        if (!(result = malloc(result_capacity ? result_capacity : 1)))
        {
            ReleaseSRWLockExclusive(&key->lock);
            return E_OUTOFMEMORY;
        }
        status = cipher(key->handle, input, input_length, NULL, iv_length ? vector : NULL, iv_length,
                result, result_capacity, &result_length, key->provider->algorithm->flags);
    }
    ReleaseSRWLockExclusive(&key->lock);
    hr = status ? HRESULT_FROM_NT(status) : crypto_buffer_create(result, result_length, out);
    if (result)
    {
        SecureZeroMemory(result, result_capacity);
        free(result);
    }
    return hr;
}

static HRESULT WINAPI engine_Encrypt(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IBuffer *data, IBuffer *iv, IBuffer **out)
{
    return cipher_data(TRUE, key, data, iv, out);
}

static HRESULT WINAPI engine_Decrypt(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IBuffer *data, IBuffer *iv, IBuffer **out)
{
    return cipher_data(FALSE, key, data, iv, out);
}

static HRESULT WINAPI engine_EncryptAndAuthenticate(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IBuffer *data, IBuffer *iv, IBuffer *auth_data, IEncryptedAndAuthenticatedData **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI engine_DecryptAndAuthenticate(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IBuffer *data, IBuffer *iv, IBuffer *auth_data, IBuffer *tag, IBuffer **out)
{
    return unsupported_buffer(out);
}

static HRESULT WINAPI engine_Sign(ICryptographicEngineStatics *iface, ICryptographicKey *key, IBuffer *data,
        IBuffer **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (is_asymmetric_key(key)) return asymmetric_sign(key, data, out);
    return E_NOTIMPL;
}

static HRESULT WINAPI engine_VerifySignature(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IBuffer *data, IBuffer *signature, boolean *out)
{
    if (!out) return E_POINTER;
    *out = FALSE;
    if (is_asymmetric_key(key)) return asymmetric_verify(key, data, signature, out);
    return E_NOTIMPL;
}

static HRESULT WINAPI engine_DeriveKeyMaterial(ICryptographicEngineStatics *iface, ICryptographicKey *key,
        IKeyDerivationParameters *parameters, UINT32 length, IBuffer **out)
{
    return unsupported_buffer(out);
}

static const ICryptographicEngineStaticsVtbl engine_vtbl =
{
    engine_QueryInterface, engine_AddRef, engine_Release,
    engine_GetIids, engine_GetRuntimeClassName, engine_GetTrustLevel,
    engine_Encrypt, engine_Decrypt, engine_EncryptAndAuthenticate, engine_DecryptAndAuthenticate,
    engine_Sign, engine_VerifySignature, engine_DeriveKeyMaterial,
};

static struct symmetric_factory factories[] =
{
    {{&factory_vtbl}, {.ISymmetricAlgorithmNamesStatics_iface = {&names_vtbl}}, 1,
            RuntimeClass_Windows_Security_Cryptography_Core_SymmetricAlgorithmNames, &IID_ISymmetricAlgorithmNamesStatics},
    {{&factory_vtbl}, {.ISymmetricKeyAlgorithmProviderStatics_iface = {&provider_statics_vtbl}}, 1,
            RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider, &IID_ISymmetricKeyAlgorithmProviderStatics},
    {{&factory_vtbl}, {.ICryptographicEngineStatics_iface = {&engine_vtbl}}, 1,
            RuntimeClass_Windows_Security_Cryptography_Core_CryptographicEngine, &IID_ICryptographicEngineStatics},
};

HRESULT symmetric_get_factory(const WCHAR *name, IActivationFactory **out)
{
    for (unsigned int i = 0; i < ARRAY_SIZE(factories); ++i)
    {
        if (wcscmp(name, factories[i].name)) continue;
        *out = &factories[i].IActivationFactory_iface;
        IActivationFactory_AddRef(*out);
        return S_OK;
    }
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
