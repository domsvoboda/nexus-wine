/* WinRT asymmetric cryptography backed by CNG.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include <stdlib.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#define WIDL_using_Windows_Security_Cryptography_Core
#include "private.h"
#include "objbase.h"
#include "bcrypt.h"
#include "wincrypt.h"
#include "wine/debug.h"
#include "windows.security.cryptography.core.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptowinrt);

static BOOL is_inspectable(REFIID iid)
{
    return IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject);
}

static HRESULT get_iids(const IID *iids, ULONG size, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc(size * sizeof(**out)))) return E_OUTOFMEMORY;
    memcpy(*out, iids, size * sizeof(**out));
    *count = size;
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

struct asymmetric_factory
{
    IActivationFactory IActivationFactory_iface;
    IAsymmetricAlgorithmNamesStatics IAsymmetricAlgorithmNamesStatics_iface;
    IAsymmetricAlgorithmNamesStatics2 IAsymmetricAlgorithmNamesStatics2_iface;
    IAsymmetricKeyAlgorithmProviderStatics IAsymmetricKeyAlgorithmProviderStatics_iface;
    LONG refcount;
    BOOL provider;
};

static inline struct asymmetric_factory *impl_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct asymmetric_factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct asymmetric_factory *impl = impl_from_factory(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (is_inspectable(iid) || IsEqualIID(iid, &IID_IActivationFactory)) *out = iface;
    else if (impl->provider && IsEqualIID(iid, &IID_IAsymmetricKeyAlgorithmProviderStatics))
        *out = &impl->IAsymmetricKeyAlgorithmProviderStatics_iface;
    else if (!impl->provider && IsEqualIID(iid, &IID_IAsymmetricAlgorithmNamesStatics))
        *out = &impl->IAsymmetricAlgorithmNamesStatics_iface;
    else if (!impl->provider && IsEqualIID(iid, &IID_IAsymmetricAlgorithmNamesStatics2))
        *out = &impl->IAsymmetricAlgorithmNamesStatics2_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_factory(iface)->refcount);
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_factory(iface)->refcount);
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **out)
{
    IID iids[] = {IID_IAsymmetricAlgorithmNamesStatics, IID_IAsymmetricAlgorithmNamesStatics2};

    if (impl_from_factory(iface)->provider)
        return get_iids(&IID_IAsymmetricKeyAlgorithmProviderStatics, 1, count, out);
    return get_iids(iids, ARRAY_SIZE(iids), count, out);
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *out)
{
    const WCHAR *name = impl_from_factory(iface)->provider
            ? RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider
            : RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricAlgorithmNames;

    return get_name(name, out);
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
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(names, IAsymmetricAlgorithmNamesStatics, struct asymmetric_factory, IActivationFactory_iface)

#define NAMES_PROPERTIES(RSA, OTHER) \
    RSA(RsaPkcs1, "RSA_PKCS1", NULL, BCRYPT_PAD_PKCS1, FALSE) \
    RSA(RsaOaepSha1, "RSA_OAEP_SHA1", BCRYPT_SHA1_ALGORITHM, BCRYPT_PAD_OAEP, FALSE) \
    RSA(RsaOaepSha256, "RSA_OAEP_SHA256", BCRYPT_SHA256_ALGORITHM, BCRYPT_PAD_OAEP, FALSE) \
    RSA(RsaOaepSha384, "RSA_OAEP_SHA384", BCRYPT_SHA384_ALGORITHM, BCRYPT_PAD_OAEP, FALSE) \
    RSA(RsaOaepSha512, "RSA_OAEP_SHA512", BCRYPT_SHA512_ALGORITHM, BCRYPT_PAD_OAEP, FALSE) \
    OTHER(EcdsaP256Sha256, "ECDSA_P256_SHA256") \
    OTHER(EcdsaP384Sha384, "ECDSA_P384_SHA384") \
    OTHER(EcdsaP521Sha512, "ECDSA_P521_SHA512") \
    OTHER(DsaSha1, "DSA_SHA1") \
    OTHER(DsaSha256, "DSA_SHA256") \
    RSA(RsaSignPkcs1Sha1, "RSASIGN_PKCS1_SHA1", BCRYPT_SHA1_ALGORITHM, BCRYPT_PAD_PKCS1, TRUE) \
    RSA(RsaSignPkcs1Sha256, "RSASIGN_PKCS1_SHA256", BCRYPT_SHA256_ALGORITHM, BCRYPT_PAD_PKCS1, TRUE) \
    RSA(RsaSignPkcs1Sha384, "RSASIGN_PKCS1_SHA384", BCRYPT_SHA384_ALGORITHM, BCRYPT_PAD_PKCS1, TRUE) \
    RSA(RsaSignPkcs1Sha512, "RSASIGN_PKCS1_SHA512", BCRYPT_SHA512_ALGORITHM, BCRYPT_PAD_PKCS1, TRUE) \
    RSA(RsaSignPssSha1, "RSASIGN_PSS_SHA1", BCRYPT_SHA1_ALGORITHM, BCRYPT_PAD_PSS, TRUE) \
    RSA(RsaSignPssSha256, "RSASIGN_PSS_SHA256", BCRYPT_SHA256_ALGORITHM, BCRYPT_PAD_PSS, TRUE) \
    RSA(RsaSignPssSha384, "RSASIGN_PSS_SHA384", BCRYPT_SHA384_ALGORITHM, BCRYPT_PAD_PSS, TRUE) \
    RSA(RsaSignPssSha512, "RSASIGN_PSS_SHA512", BCRYPT_SHA512_ALGORITHM, BCRYPT_PAD_PSS, TRUE)

#define GET_NAME(method, value) \
    static HRESULT WINAPI names_get_##method(IAsymmetricAlgorithmNamesStatics *iface, HSTRING *out) \
    { \
        return out ? WindowsCreateString(L##value, ARRAY_SIZE(L##value) - 1, out) : E_POINTER; \
    }
#define GET_RSA_NAME(method, value, hash, padding, signing) GET_NAME(method, value)
NAMES_PROPERTIES(GET_RSA_NAME, GET_NAME)
#undef GET_RSA_NAME
#undef GET_NAME

#define NAME_ENTRY(method, value) names_get_##method,
static const IAsymmetricAlgorithmNamesStaticsVtbl names_vtbl =
{
    names_QueryInterface, names_AddRef, names_Release, names_GetIids,
    names_GetRuntimeClassName, names_GetTrustLevel,
    #define RSA_NAME_ENTRY(method, value, hash, padding, signing) NAME_ENTRY(method, value)
    NAMES_PROPERTIES(RSA_NAME_ENTRY, NAME_ENTRY)
#undef RSA_NAME_ENTRY
};
#undef NAME_ENTRY

DEFINE_IINSPECTABLE(names2, IAsymmetricAlgorithmNamesStatics2, struct asymmetric_factory, IActivationFactory_iface)

#define NAMES2_PROPERTIES(X) \
    X(EcdsaSha256, "ECDSA_SHA256") \
    X(EcdsaSha384, "ECDSA_SHA384") \
    X(EcdsaSha512, "ECDSA_SHA512")

#define GET_NAME(method, value) \
    static HRESULT WINAPI names2_get_##method(IAsymmetricAlgorithmNamesStatics2 *iface, HSTRING *out) \
    { \
        return out ? WindowsCreateString(L##value, ARRAY_SIZE(L##value) - 1, out) : E_POINTER; \
    }
NAMES2_PROPERTIES(GET_NAME)
#undef GET_NAME

#define NAME_ENTRY(method, value) names2_get_##method,
static const IAsymmetricAlgorithmNamesStatics2Vtbl names2_vtbl =
{
    names2_QueryInterface, names2_AddRef, names2_Release, names2_GetIids,
    names2_GetRuntimeClassName, names2_GetTrustLevel,
    NAMES2_PROPERTIES(NAME_ENTRY)
};
#undef NAME_ENTRY
#undef NAMES2_PROPERTIES

static struct asymmetric_factory asymmetric_names_factory =
{
    .IActivationFactory_iface = {&factory_vtbl},
    .IAsymmetricAlgorithmNamesStatics_iface = {&names_vtbl},
    .IAsymmetricAlgorithmNamesStatics2_iface = {&names2_vtbl},
    .refcount = 1,
};

IActivationFactory *asymmetric_names_activation_factory = &asymmetric_names_factory.IActivationFactory_iface;

struct asymmetric_algorithm
{
    const WCHAR *name;
    const WCHAR *hash;
    ULONG padding;
    BOOL signing;
};

#define RSA_ALGORITHM(method, name, hash, padding, signing) {L##name, hash, padding, signing},
#define NON_RSA_ALGORITHM(method, name)
static const struct asymmetric_algorithm rsa_algorithms[] =
{
    NAMES_PROPERTIES(RSA_ALGORITHM, NON_RSA_ALGORITHM)
};
#undef NON_RSA_ALGORITHM
#undef RSA_ALGORITHM
#undef NAMES_PROPERTIES

struct asymmetric_provider
{
    IAsymmetricKeyAlgorithmProvider IAsymmetricKeyAlgorithmProvider_iface;
    LONG refcount;
    const struct asymmetric_algorithm *algorithm;
    BCRYPT_ALG_HANDLE handle;
};

struct asymmetric_key
{
    ICryptographicKey ICryptographicKey_iface;
    LONG refcount;
    SRWLOCK lock;
    const struct asymmetric_algorithm *algorithm;
    BCRYPT_KEY_HANDLE handle;
    UINT32 size;
};

static inline struct asymmetric_key *impl_from_key(ICryptographicKey *iface)
{
    return CONTAINING_RECORD(iface, struct asymmetric_key, ICryptographicKey_iface);
}

static HRESULT WINAPI key_QueryInterface(ICryptographicKey *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable(iid) && !IsEqualIID(iid, &IID_ICryptographicKey)) return E_NOINTERFACE;
    *out = iface;
    ICryptographicKey_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI key_AddRef(ICryptographicKey *iface)
{
    return InterlockedIncrement(&impl_from_key(iface)->refcount);
}

static ULONG WINAPI key_Release(ICryptographicKey *iface)
{
    struct asymmetric_key *key = impl_from_key(iface);
    ULONG refcount = InterlockedDecrement(&key->refcount);

    if (!refcount)
    {
        BCryptDestroyKey(key->handle);
        free(key);
    }
    return refcount;
}

static HRESULT WINAPI key_GetIids(ICryptographicKey *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_ICryptographicKey, 1, count, out);
}

static HRESULT WINAPI key_GetRuntimeClassName(ICryptographicKey *iface, HSTRING *out)
{
    return get_name(RuntimeClass_Windows_Security_Cryptography_Core_CryptographicKey, out);
}

static HRESULT WINAPI key_GetTrustLevel(ICryptographicKey *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI key_get_KeySize(ICryptographicKey *iface, UINT32 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_key(iface)->size;
    return S_OK;
}

static HRESULT export_key(struct asymmetric_key *key, const WCHAR *type, BYTE **out, ULONG *size)
{
    ULONG capacity = 0;
    NTSTATUS status;

    *out = NULL;
    AcquireSRWLockExclusive(&key->lock);
    if (!(status = BCryptExportKey(key->handle, NULL, type, NULL, 0, &capacity, 0)))
    {
        if (!(*out = malloc(capacity)))
        {
            ReleaseSRWLockExclusive(&key->lock);
            return E_OUTOFMEMORY;
        }
        status = BCryptExportKey(key->handle, NULL, type, *out, capacity, size, 0);
    }
    ReleaseSRWLockExclusive(&key->lock);
    if (status && *out)
    {
        SecureZeroMemory(*out, capacity);
        free(*out);
        *out = NULL;
    }
    return status ? HRESULT_FROM_NT(status) : S_OK;
}

/* Build DER from the end so sequence lengths are known when their tags are written. */
static BYTE *prepend_der_header(BYTE *cursor, BYTE tag, ULONG length)
{
    if (length < 128) *--cursor = length;
    else
    {
        ULONG bytes = 0;
        for (; length; length >>= 8, ++bytes) *--cursor = length & 0xff;
        *--cursor = 0x80 | bytes;
    }
    *--cursor = tag;
    return cursor;
}

static BYTE *prepend_der_integer(BYTE *cursor, const BYTE *value, ULONG size)
{
    while (size > 1 && !*value) { ++value; --size; }
    cursor -= size;
    memcpy(cursor, value, size);
    if (*value & 0x80) { *--cursor = 0; ++size; }
    return prepend_der_header(cursor, 0x02, size);
}

static HRESULT export_rsa_private_der(const BYTE *blob, ULONG size, BOOL pkcs8, IBuffer **out)
{
    static const BYTE rsa_algorithm[] = {0x30, 0x0d, 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86,
            0xf7, 0x0d, 0x01, 0x01, 0x01, 0x05, 0x00}; /* rsaEncryption with NULL parameters */
    static const BYTE version = 0;
    /* BCrypt stores e, n, p, q, dP, dQ, qInv, d. DER writes n, e, d, p, q, dP, dQ, qInv. */
    static const unsigned int reverse_order[] = {6, 5, 4, 3, 2, 7, 0, 1};
    const BCRYPT_RSAKEY_BLOB *header = (const BCRYPT_RSAKEY_BLOB *)blob;
    const BYTE *components[ARRAY_SIZE(reverse_order)], *next;
    ULONG lengths[ARRAY_SIZE(reverse_order)], remaining;
    BYTE *encoded, *cursor, *end;
    HRESULT hr;

    if (size < sizeof(*header) || header->Magic != BCRYPT_RSAFULLPRIVATE_MAGIC) return E_UNEXPECTED;
    lengths[0] = header->cbPublicExp;
    lengths[1] = header->cbModulus;
    lengths[2] = lengths[4] = lengths[6] = header->cbPrime1;
    lengths[3] = lengths[5] = header->cbPrime2;
    lengths[7] = header->cbModulus;
    next = (const BYTE *)(header + 1);
    remaining = size - sizeof(*header);
    for (unsigned int i = 0; i < ARRAY_SIZE(lengths); ++i)
    {
        if (!lengths[i] || lengths[i] > remaining) return E_UNEXPECTED;
        components[i] = next;
        next += lengths[i];
        remaining -= lengths[i];
    }
    if (remaining || size > MAXDWORD - 96) return E_UNEXPECTED;

    /* Allow seven bytes per integer for a full ULONG header and a sign pad,
     * plus both sequence headers, the optional wrapper, versions and OID. */
    if (!(encoded = malloc(size + 96))) return E_OUTOFMEMORY;
    end = cursor = encoded + size + 96;
    for (unsigned int i = 0; i < ARRAY_SIZE(reverse_order); ++i)
    {
        unsigned int index = reverse_order[i];
        cursor = prepend_der_integer(cursor, components[index], lengths[index]);
    }
    cursor = prepend_der_integer(cursor, &version, sizeof(version));
    cursor = prepend_der_header(cursor, 0x30, end - cursor);
    if (pkcs8)
    {
        cursor = prepend_der_header(cursor, 0x04, end - cursor);
        cursor -= sizeof(rsa_algorithm);
        memcpy(cursor, rsa_algorithm, sizeof(rsa_algorithm));
        cursor = prepend_der_integer(cursor, &version, sizeof(version));
        cursor = prepend_der_header(cursor, 0x30, end - cursor);
    }
    hr = crypto_buffer_create(cursor, end - cursor, out);
    SecureZeroMemory(cursor, end - cursor);
    free(encoded);
    return hr;
}

static HRESULT WINAPI key_ExportPrivateKeyWithBlobType(ICryptographicKey *iface,
        CryptographicPrivateKeyBlobType type, IBuffer **out)
{
    struct asymmetric_key *key = impl_from_key(iface);
    BYTE *blob;
    ULONG size;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (type != CryptographicPrivateKeyBlobType_BCryptPrivateKey
            && type != CryptographicPrivateKeyBlobType_Pkcs1RsaPrivateKey
            && type != CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo) return E_NOTIMPL;
    if (FAILED(hr = export_key(key, BCRYPT_RSAFULLPRIVATE_BLOB, &blob, &size))) return hr;
    if (type == CryptographicPrivateKeyBlobType_BCryptPrivateKey) hr = crypto_buffer_create(blob, size, out);
    else hr = export_rsa_private_der(blob, size, type == CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo, out);
    SecureZeroMemory(blob, size);
    free(blob);
    return hr;
}

static HRESULT WINAPI key_ExportDefaultPrivateKeyBlobType(ICryptographicKey *iface, IBuffer **out)
{
    return key_ExportPrivateKeyWithBlobType(iface, CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo, out);
}

static HRESULT import_rsa_public(struct asymmetric_provider *provider, BYTE *data, UINT32 size,
        BCRYPT_KEY_HANDLE *out)
{
    BCRYPT_RSAKEY_BLOB *blob;
    RSAPUBKEY rsa;
    BLOBHEADER header;
    BYTE *modulus, *public_exponent;
    ULONG modulus_length, exponent_length, blob_size;
    DWORD exponent;
    NTSTATUS status;

    if (size < sizeof(header) + sizeof(rsa)) return E_INVALIDARG;
    memcpy(&header, data, sizeof(header));
    memcpy(&rsa, data + sizeof(header), sizeof(rsa));
    data += sizeof(header) + sizeof(rsa);
    modulus_length = rsa.bitlen / 8;
    if (header.bType != PUBLICKEYBLOB || header.bVersion != CUR_BLOB_VERSION
            || (header.aiKeyAlg != CALG_RSA_KEYX && header.aiKeyAlg != CALG_RSA_SIGN)
            || rsa.magic != BCRYPT_RSAPUBLIC_MAGIC || !rsa.pubexp || rsa.bitlen % 8
            || !modulus_length || modulus_length != size - sizeof(header) - sizeof(rsa))
        return E_INVALIDARG;

    exponent = rsa.pubexp;
    exponent_length = 1;
    while ((exponent >>= 8)) ++exponent_length;
    blob_size = sizeof(*blob) + exponent_length + modulus_length;
    if (!(blob = calloc(1, blob_size))) return E_OUTOFMEMORY;

    blob->Magic = BCRYPT_RSAPUBLIC_MAGIC;
    blob->BitLength = rsa.bitlen;
    blob->cbPublicExp = exponent_length;
    blob->cbModulus = modulus_length;
    public_exponent = (BYTE *)(blob + 1);
    modulus = public_exponent + exponent_length;
    for (ULONG i = 0; i < exponent_length; ++i)
        public_exponent[exponent_length - 1 - i] = rsa.pubexp >> (8 * i);
    for (ULONG i = 0; i < modulus_length; ++i)
        modulus[i] = data[modulus_length - 1 - i];
    status = BCryptImportKeyPair(provider->handle, NULL, BCRYPT_RSAPUBLIC_BLOB, out, (BYTE *)blob, blob_size, 0);
    free(blob);
    return status ? HRESULT_FROM_NT(status) : S_OK;
}

static HRESULT export_rsa_public(struct asymmetric_key *key, BYTE **out, DWORD *size)
{
    BCRYPT_RSAKEY_BLOB *blob;
    BLOBHEADER *header;
    RSAPUBKEY *rsa;
    ULONG blob_size;
    BYTE *data, *modulus;
    HRESULT hr;

    if (FAILED(hr = export_key(key, BCRYPT_RSAPUBLIC_BLOB, (BYTE **)&blob, &blob_size))) return hr;
    if (blob->cbPublicExp > sizeof(rsa->pubexp))
    {
        free(blob);
        return E_NOTIMPL;
    }
    *size = sizeof(*header) + sizeof(*rsa) + blob->cbModulus;
    if (!(data = calloc(1, *size)))
    {
        free(blob);
        return E_OUTOFMEMORY;
    }
    header = (BLOBHEADER *)data;
    header->bType = PUBLICKEYBLOB;
    header->bVersion = CUR_BLOB_VERSION;
    header->aiKeyAlg = key->algorithm->signing ? CALG_RSA_SIGN : CALG_RSA_KEYX;
    rsa = (RSAPUBKEY *)(header + 1);
    rsa->magic = BCRYPT_RSAPUBLIC_MAGIC;
    rsa->bitlen = blob->BitLength;
    for (ULONG i = 0; i < blob->cbPublicExp; ++i)
        rsa->pubexp = (rsa->pubexp << 8) | ((BYTE *)(blob + 1))[i];
    modulus = (BYTE *)(blob + 1) + blob->cbPublicExp;
    for (ULONG i = 0; i < blob->cbModulus; ++i)
        ((BYTE *)(rsa + 1))[i] = modulus[blob->cbModulus - 1 - i];
    free(blob);
    *out = data;
    return S_OK;
}

static HRESULT WINAPI key_ExportPublicKeyWithBlobType(ICryptographicKey *iface,
        CryptographicPublicKeyBlobType type, IBuffer **out)
{
    struct asymmetric_key *key = impl_from_key(iface);
    BYTE *blob, *encoded = NULL;
    DWORD size, encoded_size;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    switch (type)
    {
    case CryptographicPublicKeyBlobType_BCryptPublicKey:
    case CryptographicPublicKeyBlobType_Pkcs1RsaPublicKey:
    case CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo:
        if (FAILED(hr = export_key(key, BCRYPT_RSAPUBLIC_BLOB, &blob, &size))) return hr;
        break;
    case CryptographicPublicKeyBlobType_Capi1PublicKey:
        if (FAILED(hr = export_rsa_public(key, &blob, &size))) return hr;
        break;
    default:
        return E_INVALIDARG;
    }

    if (type == CryptographicPublicKeyBlobType_Pkcs1RsaPublicKey
            || type == CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo)
    {
        if (!CryptEncodeObjectEx(X509_ASN_ENCODING, CNG_RSA_PUBLIC_KEY_BLOB, blob,
                CRYPT_ENCODE_ALLOC_FLAG, NULL, &encoded, &encoded_size))
            hr = HRESULT_FROM_WIN32(GetLastError());
        else if (type == CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo)
        {
            BYTE parameters[] = {0x05, 0x00}; /* DER NULL for rsaEncryption. */
            CERT_PUBLIC_KEY_INFO info = {{(char *)szOID_RSA_RSA, {sizeof(parameters), parameters}},
                    {encoded_size, encoded, 0}};
            BYTE *spki;
            DWORD spki_size;

            if (!CryptEncodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, &info,
                    CRYPT_ENCODE_ALLOC_FLAG, NULL, &spki, &spki_size))
                hr = HRESULT_FROM_WIN32(GetLastError());
            else
            {
                hr = crypto_buffer_create(spki, spki_size, out);
                LocalFree(spki);
            }
        }
        else hr = crypto_buffer_create(encoded, encoded_size, out);
        LocalFree(encoded);
    }
    else hr = crypto_buffer_create(blob, size, out);
    free(blob);
    return hr;
}

static HRESULT WINAPI key_ExportDefaultPublicKeyBlobType(ICryptographicKey *iface, IBuffer **out)
{
    return key_ExportPublicKeyWithBlobType(iface, CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo, out);
}

static const ICryptographicKeyVtbl key_vtbl =
{
    key_QueryInterface, key_AddRef, key_Release, key_GetIids, key_GetRuntimeClassName, key_GetTrustLevel,
    key_get_KeySize, key_ExportDefaultPrivateKeyBlobType, key_ExportPrivateKeyWithBlobType,
    key_ExportDefaultPublicKeyBlobType, key_ExportPublicKeyWithBlobType,
};

BOOL is_asymmetric_key(ICryptographicKey *iface)
{
    return iface && iface->lpVtbl == &key_vtbl;
}

static HRESULT make_key(struct asymmetric_provider *provider, BCRYPT_KEY_HANDLE handle, ICryptographicKey **out)
{
    struct asymmetric_key *key;
    ULONG size, bytes;
    NTSTATUS status;

    status = BCryptGetProperty(handle, BCRYPT_KEY_STRENGTH, (BYTE *)&size, sizeof(size), &bytes, 0);
    if (status || !(key = calloc(1, sizeof(*key))))
    {
        BCryptDestroyKey(handle);
        return status ? HRESULT_FROM_NT(status) : E_OUTOFMEMORY;
    }

    key->ICryptographicKey_iface.lpVtbl = &key_vtbl;
    key->refcount = 1;
    key->algorithm = provider->algorithm;
    key->handle = handle;
    key->size = size;
    InitializeSRWLock(&key->lock);
    *out = &key->ICryptographicKey_iface;
    return S_OK;
}

static inline struct asymmetric_provider *impl_from_provider(IAsymmetricKeyAlgorithmProvider *iface)
{
    return CONTAINING_RECORD(iface, struct asymmetric_provider, IAsymmetricKeyAlgorithmProvider_iface);
}

static HRESULT WINAPI provider_QueryInterface(IAsymmetricKeyAlgorithmProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!is_inspectable(iid) && !IsEqualIID(iid, &IID_IAsymmetricKeyAlgorithmProvider)) return E_NOINTERFACE;
    *out = iface;
    IAsymmetricKeyAlgorithmProvider_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI provider_AddRef(IAsymmetricKeyAlgorithmProvider *iface)
{
    return InterlockedIncrement(&impl_from_provider(iface)->refcount);
}

static ULONG WINAPI provider_Release(IAsymmetricKeyAlgorithmProvider *iface)
{
    struct asymmetric_provider *provider = impl_from_provider(iface);
    ULONG refcount = InterlockedDecrement(&provider->refcount);

    if (!refcount)
    {
        BCryptCloseAlgorithmProvider(provider->handle, 0);
        free(provider);
    }
    return refcount;
}

static HRESULT WINAPI provider_GetIids(IAsymmetricKeyAlgorithmProvider *iface, ULONG *count, IID **out)
{
    return get_iids(&IID_IAsymmetricKeyAlgorithmProvider, 1, count, out);
}

static HRESULT WINAPI provider_GetRuntimeClassName(IAsymmetricKeyAlgorithmProvider *iface, HSTRING *out)
{
    return get_name(RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider, out);
}

static HRESULT WINAPI provider_GetTrustLevel(IAsymmetricKeyAlgorithmProvider *iface, TrustLevel *out)
{
    return get_trust(out);
}

static HRESULT WINAPI provider_get_AlgorithmName(IAsymmetricKeyAlgorithmProvider *iface, HSTRING *out)
{
    return get_name(impl_from_provider(iface)->algorithm->name, out);
}

static HRESULT WINAPI provider_CreateKeyPair(IAsymmetricKeyAlgorithmProvider *iface, UINT32 length, ICryptographicKey **out)
{
    struct asymmetric_provider *provider = impl_from_provider(iface);
    BCRYPT_KEY_HANDLE handle;
    NTSTATUS status;

    if (!out) return E_POINTER;
    *out = NULL;
    TRACE("Creating %u-bit key.\n", length);
    if ((status = BCryptGenerateKeyPair(provider->handle, &handle, length, 0))) return HRESULT_FROM_NT(status);
    if ((status = BCryptFinalizeKeyPair(handle, 0)))
    {
        BCryptDestroyKey(handle);
        return HRESULT_FROM_NT(status);
    }
    return make_key(provider, handle, out);
}

static NTSTATUS import_capi_private_key(BCRYPT_ALG_HANDLE algorithm, BYTE *data, UINT32 size,
        BCRYPT_KEY_HANDLE *out)
{
    BLOBHEADER header;
    BYTE *blob;
    NTSTATUS status;

    if (size < sizeof(header)) return STATUS_INVALID_PARAMETER;
    memcpy(&header, data, sizeof(header));
    if (header.aiKeyAlg != CALG_RSA_SIGN)
        return BCryptImportKeyPair(algorithm, NULL, LEGACY_RSAPRIVATE_BLOB, out, data, size, 0);

    /* CryptoAPI's RSA signature and exchange keys use the same blob layout.
     * The CNG importer currently accepts only the exchange identifier. The
     * WinRT provider still selects which operations the key supports. */
    if (!(blob = malloc(size))) return STATUS_NO_MEMORY;
    memcpy(blob, data, size);
    ((BLOBHEADER *)blob)->aiKeyAlg = CALG_RSA_KEYX;
    status = BCryptImportKeyPair(algorithm, NULL, LEGACY_RSAPRIVATE_BLOB, out, blob, size, 0);
    SecureZeroMemory(blob, size);
    free(blob);
    return status;
}

static BOOL read_der_element(const BYTE **cursor, const BYTE *end, BYTE tag,
        const BYTE **data, UINT32 *size)
{
    const BYTE *next = *cursor;
    UINT32 length, bytes;

    if (end - next < 2 || *next++ != tag) return FALSE;
    length = *next++;
    if (length & 0x80)
    {
        bytes = length & 0x7f;
        if (!bytes || bytes > sizeof(length) || end - next < bytes || !*next) return FALSE;
        length = 0;
        while (bytes--) length = (length << 8) | *next++;
        if (length < 128) return FALSE;
    }
    if (end - next < length) return FALSE;
    *data = next;
    *size = length;
    *cursor = next + length;
    return TRUE;
}

static HRESULT unwrap_rsa_private_key(const BYTE *data, UINT32 size, const BYTE **key, UINT32 *key_size)
{
    static const BYTE rsa_oid[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01};
    const BYTE *cursor = data, *end, *value, *algorithm, *algorithm_end;
    UINT32 length;

    if (!size) return E_INVALIDARG;
    end = data + size;

    if (!read_der_element(&cursor, end, 0x30, &value, &length) || cursor != end) return E_INVALIDARG;
    cursor = value;
    end = value + length;
    if (!read_der_element(&cursor, end, 0x02, &value, &length) || length != 1 || *value)
        return E_INVALIDARG;
    if (!read_der_element(&cursor, end, 0x30, &algorithm, &length)) return E_INVALIDARG;
    algorithm_end = algorithm + length;
    if (!read_der_element(&algorithm, algorithm_end, 0x06, &value, &length)
            || length != sizeof(rsa_oid) || memcmp(value, rsa_oid, length)) return E_INVALIDARG;
    if (algorithm != algorithm_end && (!read_der_element(&algorithm, algorithm_end, 0x05, &value, &length)
            || length || algorithm != algorithm_end)) return E_INVALIDARG;
    if (!read_der_element(&cursor, end, 0x04, key, key_size) || !*key_size) return E_INVALIDARG;
    if (cursor != end && (!read_der_element(&cursor, end, 0xa0, &value, &length) || cursor != end))
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI provider_ImportKeyPairWithBlobType(IAsymmetricKeyAlgorithmProvider *iface, IBuffer *buffer,
        CryptographicPrivateKeyBlobType type, ICryptographicKey **out)
{
    struct asymmetric_provider *provider = impl_from_provider(iface);
    const BYTE *private_data;
    BCRYPT_KEY_HANDLE handle;
    BYTE *data, *decoded = NULL;
    UINT32 length;
    DWORD size;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    TRACE("Private key type %u.\n", type);
    if (FAILED(hr = crypto_buffer_data(buffer, &data, &length))) return hr;
    private_data = data;
    if (type == CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo
            && FAILED(hr = unwrap_rsa_private_key(data, length, &private_data, &length))) return hr;

    if (type == CryptographicPrivateKeyBlobType_Pkcs1RsaPrivateKey
            || type == CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo)
    {
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING, PKCS_RSA_PRIVATE_KEY, private_data, length,
                CRYPT_DECODE_ALLOC_FLAG, NULL, &decoded, &size)) hr = HRESULT_FROM_WIN32(GetLastError());
        else
        {
            status = import_capi_private_key(provider->handle, decoded, size, &handle);
            hr = status ? HRESULT_FROM_NT(status) : S_OK;
            SecureZeroMemory(decoded, size);
            LocalFree(decoded);
        }
        return FAILED(hr) ? hr : make_key(provider, handle, out);
    }

    if (type == CryptographicPrivateKeyBlobType_BCryptPrivateKey)
        status = BCryptImportKeyPair(provider->handle, NULL, BCRYPT_RSAFULLPRIVATE_BLOB, &handle, data, length, 0);
    else if (type == CryptographicPrivateKeyBlobType_Capi1PrivateKey)
        status = import_capi_private_key(provider->handle, data, length, &handle);
    else return E_INVALIDARG;

    TRACE("Private key import status %#lx.\n", status);
    return status ? HRESULT_FROM_NT(status) : make_key(provider, handle, out);
}

static HRESULT WINAPI provider_ImportDefaultPrivateKeyBlob(IAsymmetricKeyAlgorithmProvider *iface,
        IBuffer *buffer, ICryptographicKey **out)
{
    return provider_ImportKeyPairWithBlobType(iface, buffer, CryptographicPrivateKeyBlobType_Pkcs8RawPrivateKeyInfo, out);
}

static HRESULT WINAPI provider_ImportPublicKeyWithBlobType(IAsymmetricKeyAlgorithmProvider *iface,
        IBuffer *buffer, CryptographicPublicKeyBlobType type, ICryptographicKey **out)
{
    struct asymmetric_provider *provider = impl_from_provider(iface);
    CERT_PUBLIC_KEY_INFO *info;
    BCRYPT_KEY_HANDLE handle;
    BYTE *data, *decoded;
    UINT32 length;
    DWORD size;
    NTSTATUS status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    TRACE("Public key type %u.\n", type);
    if (FAILED(hr = crypto_buffer_data(buffer, &data, &length))) return hr;
    switch (type)
    {
    case CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo:
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, data, length,
                CRYPT_DECODE_ALLOC_FLAG, NULL, &info, &size)) return HRESULT_FROM_WIN32(GetLastError());
        if (strcmp(info->Algorithm.pszObjId, szOID_RSA_RSA)) hr = E_INVALIDARG;
        else hr = CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING, info, 0, NULL, &handle)
                ? S_OK : HRESULT_FROM_WIN32(GetLastError());
        LocalFree(info);
        break;

    case CryptographicPublicKeyBlobType_Pkcs1RsaPublicKey:
        if (!CryptDecodeObjectEx(X509_ASN_ENCODING, CNG_RSA_PUBLIC_KEY_BLOB, data, length,
                CRYPT_DECODE_ALLOC_FLAG, NULL, &decoded, &size)) return HRESULT_FROM_WIN32(GetLastError());
        status = BCryptImportKeyPair(provider->handle, NULL, BCRYPT_RSAPUBLIC_BLOB, &handle, decoded, size, 0);
        hr = status ? HRESULT_FROM_NT(status) : S_OK;
        LocalFree(decoded);
        break;

    case CryptographicPublicKeyBlobType_BCryptPublicKey:
        status = BCryptImportKeyPair(provider->handle, NULL, BCRYPT_RSAPUBLIC_BLOB, &handle, data, length, 0);
        hr = status ? HRESULT_FROM_NT(status) : S_OK;
        break;

    case CryptographicPublicKeyBlobType_Capi1PublicKey:
        hr = import_rsa_public(provider, data, length, &handle);
        break;

    default:
        return E_INVALIDARG;
    }
    return FAILED(hr) ? hr : make_key(provider, handle, out);
}

static HRESULT WINAPI provider_ImportDefaultPublicKeyBlob(IAsymmetricKeyAlgorithmProvider *iface,
        IBuffer *buffer, ICryptographicKey **out)
{
    return provider_ImportPublicKeyWithBlobType(iface, buffer, CryptographicPublicKeyBlobType_X509SubjectPublicKeyInfo, out);
}

static const IAsymmetricKeyAlgorithmProviderVtbl provider_vtbl =
{
    provider_QueryInterface, provider_AddRef, provider_Release, provider_GetIids,
    provider_GetRuntimeClassName, provider_GetTrustLevel, provider_get_AlgorithmName,
    provider_CreateKeyPair, provider_ImportDefaultPrivateKeyBlob, provider_ImportKeyPairWithBlobType,
    provider_ImportDefaultPublicKeyBlob, provider_ImportPublicKeyWithBlobType,
};

static HRESULT WINAPI provider_statics_OpenAlgorithm(IAsymmetricKeyAlgorithmProviderStatics *iface,
        HSTRING name, IAsymmetricKeyAlgorithmProvider **out)
{
    struct asymmetric_provider *provider;
    const struct asymmetric_algorithm *algorithm = NULL;
    const WCHAR *value;
    UINT32 length;
    NTSTATUS status;

    if (!out) return E_POINTER;
    *out = NULL;
    value = WindowsGetStringRawBuffer(name, &length);
    if (wcslen(value) != length) return E_INVALIDARG;
    for (unsigned int i = 0; i < ARRAY_SIZE(rsa_algorithms); ++i)
    {
        if (_wcsicmp(rsa_algorithms[i].name, value)) continue;
        algorithm = &rsa_algorithms[i];
        break;
    }
    TRACE("Opening %s.\n", debugstr_hstring(name));
    if (!algorithm) return E_INVALIDARG;
    if (!(provider = calloc(1, sizeof(*provider)))) return E_OUTOFMEMORY;
    if ((status = BCryptOpenAlgorithmProvider(&provider->handle, BCRYPT_RSA_ALGORITHM, NULL, 0)))
    {
        free(provider);
        return HRESULT_FROM_NT(status);
    }

    provider->IAsymmetricKeyAlgorithmProvider_iface.lpVtbl = &provider_vtbl;
    provider->refcount = 1;
    provider->algorithm = algorithm;
    *out = &provider->IAsymmetricKeyAlgorithmProvider_iface;
    return S_OK;
}

HRESULT asymmetric_crypt(BOOL encrypt, ICryptographicKey *iface, IBuffer *buffer, IBuffer *iv, IBuffer **out)
{
    struct asymmetric_key *key = impl_from_key(iface);
    const struct asymmetric_algorithm *algorithm = key->algorithm;
    UCHAR empty_label = 0;
    BCRYPT_OAEP_PADDING_INFO oaep = {algorithm->hash, &empty_label, 0};
    void *padding = algorithm->padding == BCRYPT_PAD_OAEP ? &oaep : NULL;
    NTSTATUS (WINAPI *crypt)(BCRYPT_KEY_HANDLE, UCHAR *, ULONG, void *, UCHAR *, ULONG, UCHAR *, ULONG, ULONG *, ULONG);
    BYTE *data, *output = NULL;
    UINT32 length;
    ULONG size, written;
    NTSTATUS status;
    HRESULT hr;

    if (algorithm->signing || iv) return E_INVALIDARG;
    if (FAILED(hr = crypto_buffer_data(buffer, &data, &length))) return hr;
    TRACE("%s %s.\n", encrypt ? "Encrypting with" : "Decrypting with", debugstr_w(algorithm->name));
    crypt = encrypt ? BCryptEncrypt : BCryptDecrypt;
    AcquireSRWLockExclusive(&key->lock);
    status = crypt(key->handle, data, length, padding, NULL, 0, NULL, 0, &size, algorithm->padding);
    if (!status)
    {
        if (!(output = malloc(size ? size : 1)))
        {
            ReleaseSRWLockExclusive(&key->lock);
            return E_OUTOFMEMORY;
        }
        status = crypt(key->handle, data, length, padding, NULL, 0, output, size, &written, algorithm->padding);
    }
    ReleaseSRWLockExclusive(&key->lock);
    hr = status ? HRESULT_FROM_NT(status) : crypto_buffer_create(output, written, out);
    if (output) SecureZeroMemory(output, size);
    free(output);
    return hr;
}

static HRESULT hash_data(const WCHAR *name, IBuffer *buffer, BYTE *digest, ULONG capacity, ULONG *length)
{
    BCRYPT_ALG_HANDLE hash;
    BYTE *data;
    UINT32 size;
    ULONG bytes;
    NTSTATUS status;
    HRESULT hr;

    if (FAILED(hr = crypto_buffer_data(buffer, &data, &size))) return hr;
    if ((status = BCryptOpenAlgorithmProvider(&hash, name, NULL, 0))) return HRESULT_FROM_NT(status);
    status = BCryptGetProperty(hash, BCRYPT_HASH_LENGTH, (BYTE *)length, sizeof(*length), &bytes, 0);
    if (!status && *length <= capacity)
        status = BCryptHash(hash, NULL, 0, data, size, digest, *length);
    BCryptCloseAlgorithmProvider(hash, 0);
    if (status) return HRESULT_FROM_NT(status);
    return *length <= capacity ? S_OK : E_UNEXPECTED;
}

HRESULT asymmetric_sign(ICryptographicKey *iface, IBuffer *buffer, IBuffer **out)
{
    struct asymmetric_key *key = impl_from_key(iface);
    const struct asymmetric_algorithm *algorithm = key->algorithm;
    BCRYPT_PKCS1_PADDING_INFO pkcs1 = {algorithm->hash};
    BCRYPT_PSS_PADDING_INFO pss = {algorithm->hash, 0};
    void *padding = algorithm->padding == BCRYPT_PAD_PSS ? (void *)&pss : &pkcs1;
    BYTE digest[64], *signature = NULL;
    ULONG length, capacity, written;
    NTSTATUS status;
    HRESULT hr;

    if (!algorithm->signing) return E_INVALIDARG;
    if (FAILED(hr = hash_data(algorithm->hash, buffer, digest, sizeof(digest), &length))) return hr;
    pss.cbSalt = length;
    TRACE("Signing with %s.\n", debugstr_w(algorithm->name));
    AcquireSRWLockExclusive(&key->lock);
    status = BCryptSignHash(key->handle, padding, digest, length, NULL, 0, &capacity, algorithm->padding);
    if (!status)
    {
        if (!(signature = malloc(capacity)))
        {
            ReleaseSRWLockExclusive(&key->lock);
            return E_OUTOFMEMORY;
        }
        status = BCryptSignHash(key->handle, padding, digest, length, signature, capacity, &written, algorithm->padding);
    }
    ReleaseSRWLockExclusive(&key->lock);
    hr = status ? HRESULT_FROM_NT(status) : crypto_buffer_create(signature, written, out);
    free(signature);
    return hr;
}

HRESULT asymmetric_verify(ICryptographicKey *iface, IBuffer *buffer, IBuffer *signature, boolean *out)
{
    struct asymmetric_key *key = impl_from_key(iface);
    const struct asymmetric_algorithm *algorithm = key->algorithm;
    BCRYPT_PKCS1_PADDING_INFO pkcs1 = {algorithm->hash};
    BCRYPT_PSS_PADDING_INFO pss = {algorithm->hash, 0};
    void *padding = algorithm->padding == BCRYPT_PAD_PSS ? (void *)&pss : &pkcs1;
    BYTE digest[64], *sig;
    ULONG length;
    UINT32 size;
    NTSTATUS status;
    HRESULT hr;

    if (!algorithm->signing) return E_INVALIDARG;
    if (FAILED(hr = crypto_buffer_data(signature, &sig, &size))) return hr;
    if (FAILED(hr = hash_data(algorithm->hash, buffer, digest, sizeof(digest), &length))) return hr;
    pss.cbSalt = length;
    TRACE("Verifying with %s.\n", debugstr_w(algorithm->name));
    AcquireSRWLockExclusive(&key->lock);
    status = BCryptVerifySignature(key->handle, padding, digest, length, sig, size, algorithm->padding);
    ReleaseSRWLockExclusive(&key->lock);
    *out = status == STATUS_SUCCESS;
    return status && status != STATUS_INVALID_SIGNATURE ? HRESULT_FROM_NT(status) : S_OK;
}

DEFINE_IINSPECTABLE(provider_statics, IAsymmetricKeyAlgorithmProviderStatics, struct asymmetric_factory, IActivationFactory_iface)

static const IAsymmetricKeyAlgorithmProviderStaticsVtbl provider_statics_vtbl =
{
    provider_statics_QueryInterface, provider_statics_AddRef, provider_statics_Release,
    provider_statics_GetIids, provider_statics_GetRuntimeClassName, provider_statics_GetTrustLevel,
    provider_statics_OpenAlgorithm,
};

static struct asymmetric_factory asymmetric_provider_factory =
{
    .IActivationFactory_iface = {&factory_vtbl},
    .IAsymmetricKeyAlgorithmProviderStatics_iface = {&provider_statics_vtbl},
    .refcount = 1,
    .provider = TRUE,
};

IActivationFactory *asymmetric_provider_activation_factory = &asymmetric_provider_factory.IActivationFactory_iface;
