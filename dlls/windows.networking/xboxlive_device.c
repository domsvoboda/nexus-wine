/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Xbox device identifiers for platforms without the Xbox secure-sockets stack.
 * Microsoft XSAPI's non-secure SDA format is base64("AAAAAAAA" + deviceId).
 * These snapshots identify a device; they do not claim authenticated peer
 * connectivity. Native secure snapshots and endpoint pairs remain unsupported.
 */
#define COBJMACROS
#include <initguid.h>
#include <roapi.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <winbase.h>
#include <wincrypt.h>
#include <windef.h>
#include <winreg.h>
#include <winstring.h>
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Storage_Streams
#include "wine/debug.h"
#include <robuffer.h>
#include <windows.foundation.h>
#include <windows.storage.streams.h>
WINE_DEFAULT_DEBUG_CHANNEL(xboxlive);

static const GUID iid_address = {0xf5bbd279, 0x3c86, 0x4b57, {0xa3, 0x1a, 0xb9, 0x46, 0x24, 0x08, 0xfd, 0x01}};
static const GUID iid_statics = {0x5954a819, 0x4a79, 0x4931, {0x82, 0x7c, 0x7f, 0x50, 0x3e, 0x96, 0x32, 0x63}};
#define MAX_SNAPSHOT 1024
static const WCHAR class_name[] = L"Windows.Networking.XboxLive.XboxLiveDeviceAddress";
struct address;
struct address_vtbl
{
    HRESULT(WINAPI *QueryInterface)(struct address *, REFIID, void **);
    ULONG(WINAPI *AddRef)(struct address *);
    ULONG(WINAPI *Release)(struct address *);
    HRESULT(WINAPI *GetIids)(struct address *, ULONG *, IID **);
    HRESULT(WINAPI *GetRuntimeClassName)(struct address *, HSTRING *);
    HRESULT(WINAPI *GetTrustLevel)(struct address *, TrustLevel *);
    HRESULT(WINAPI *add_SnapshotChanged)(struct address *, IUnknown *, EventRegistrationToken *);
    HRESULT(WINAPI *remove_SnapshotChanged)(struct address *, EventRegistrationToken);
    HRESULT(WINAPI *GetSnapshotAsBase64)(struct address *, HSTRING *);
    HRESULT(WINAPI *GetSnapshotAsBuffer)(struct address *, IBuffer **);
    HRESULT(WINAPI *GetSnapshotAsBytes)(struct address *, UINT32, BYTE *, UINT32 *);
    HRESULT(WINAPI *Compare)(struct address *, struct address *, INT32 *);
    HRESULT(WINAPI *get_IsValid)(struct address *, boolean *);
    HRESULT(WINAPI *get_IsLocal)(struct address *, boolean *);
    HRESULT(WINAPI *get_NetworkAccessKind)(struct address *, INT32 *);
};
struct subscription
{
    struct subscription *next;
    IAgileReference *handler;
    INT64 token;
};
struct address
{
    const struct address_vtbl *lpVtbl;
    LONG refs;
    UINT32 size;
    BYTE bytes[MAX_SNAPSHOT];
    SRWLOCK lock;
    struct subscription *handlers;
    INT64 next_token;
};
static HRESULT make_address(UINT32 size, const BYTE *bytes, struct address **out);
static HRESULT WINAPI address_qi(struct address *self, REFIID iid, void **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &iid_address))
        return E_NOINTERFACE;
    *out = self;
    InterlockedIncrement(&self->refs);
    return S_OK;
}
static ULONG WINAPI address_addref(struct address *self) { return InterlockedIncrement(&self->refs); }
static ULONG WINAPI address_release(struct address *self)
{
    ULONG refs = InterlockedDecrement(&self->refs);
    if (!refs)
    {
        struct subscription *entry, *next;
        for (entry = self->handlers; entry; entry = next)
        {
            next = entry->next;
            IAgileReference_Release(entry->handler);
            free(entry);
        }
        free(self);
    }
    return refs;
}
static HRESULT interface_ids(const GUID *id, ULONG *count, IID **out)
{
    if (!count || !out)
        return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out)
        return E_OUTOFMEMORY;
    **out = *id;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI address_ids(struct address *self, ULONG *count, IID **out)
{
    return interface_ids(&iid_address, count, out);
}
static HRESULT WINAPI address_name(struct address *self, HSTRING *out)
{
    if (!out)
        return E_POINTER;
    return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, out);
}
static HRESULT WINAPI address_trust(struct address *self, TrustLevel *out)
{
    if (!out)
        return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}
/* The immutable machine identifier has no connectivity claims to refresh.
 * Retain real subscriptions without inventing network-change notifications. */
static HRESULT WINAPI address_add(struct address *self, IUnknown *handler, EventRegistrationToken *token)
{
    struct subscription *entry;
    HRESULT hr;
    if (!handler || !token)
        return E_INVALIDARG;
    token->value = 0;
    if (!(entry = calloc(1, sizeof(*entry))))
        return E_OUTOFMEMORY;
    hr = RoGetAgileReference(AGILEREFERENCE_DEFAULT, &IID_IUnknown, handler, &entry->handler);
    if (FAILED(hr))
    {
        free(entry);
        return hr;
    }
    AcquireSRWLockExclusive(&self->lock);
    if (self->next_token == INT64_MAX)
    {
        ReleaseSRWLockExclusive(&self->lock);
        IAgileReference_Release(entry->handler);
        free(entry);
        return E_OUTOFMEMORY;
    }
    entry->token = ++self->next_token;
    entry->next = self->handlers;
    self->handlers = entry;
    token->value = entry->token;
    ReleaseSRWLockExclusive(&self->lock);
    return S_OK;
}
static HRESULT WINAPI address_remove(struct address *self, EventRegistrationToken token)
{
    struct subscription **link, *entry;
    AcquireSRWLockExclusive(&self->lock);
    for (link = &self->handlers; *link && (*link)->token != token.value; link = &(*link)->next)
    {
    }
    entry = *link;
    if (entry)
        *link = entry->next;
    ReleaseSRWLockExclusive(&self->lock);
    if (entry)
    {
        IAgileReference_Release(entry->handler);
        free(entry);
    }
    return S_OK;
}
static HRESULT WINAPI address_base64(struct address *self, HSTRING *out)
{
    WCHAR text[2048];
    DWORD count = ARRAY_SIZE(text);
    TRACE("non-secure device snapshot.\n");
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!CryptBinaryToStringW(self->bytes, self->size, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, text, &count))
        return HRESULT_FROM_WIN32(GetLastError());
    return WindowsCreateString(text, wcslen(text), out);
}
static HRESULT WINAPI address_buffer(struct address *self, IBuffer **out)
{
    IBufferFactory *factory = NULL;
    IBufferByteAccess *access = NULL;
    HSTRING name = NULL;
    BYTE *bytes;
    HRESULT hr;
    if (!out)
        return E_POINTER;
    *out = NULL;
    hr = WindowsCreateString(RuntimeClass_Windows_Storage_Streams_Buffer,
                             wcslen(RuntimeClass_Windows_Storage_Streams_Buffer), &name);
    if (SUCCEEDED(hr))
        hr = RoGetActivationFactory(name, &IID_IBufferFactory, (void **)&factory);
    if (SUCCEEDED(hr))
        hr = IBufferFactory_Create(factory, self->size, out);
    if (SUCCEEDED(hr))
        hr = IBuffer_QueryInterface(*out, &IID_IBufferByteAccess, (void **)&access);
    if (SUCCEEDED(hr))
        hr = IBufferByteAccess_Buffer(access, &bytes);
    if (SUCCEEDED(hr))
    {
        memcpy(bytes, self->bytes, self->size);
        hr = IBuffer_put_Length(*out, self->size);
    }
    if (access)
        IBufferByteAccess_Release(access);
    if (factory)
        IBufferFactory_Release(factory);
    WindowsDeleteString(name);
    if (FAILED(hr) && *out)
    {
        IBuffer_Release(*out);
        *out = NULL;
    }
    return hr;
}
static HRESULT WINAPI address_bytes(struct address *self, UINT32 capacity, BYTE *bytes, UINT32 *written)
{
    if (!written)
        return E_POINTER;
    *written = 0;
    if (!bytes && capacity)
        return E_POINTER;
    if (capacity < self->size)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    memcpy(bytes, self->bytes, self->size);
    *written = self->size;
    return S_OK;
}
static HRESULT WINAPI address_compare(struct address *self, struct address *other, INT32 *out)
{
    BYTE bytes[MAX_SNAPSHOT];
    UINT32 size;
    HRESULT hr;
    int order;
    if (!out || !other)
        return E_POINTER;
    *out = 0;
    if (FAILED(hr = other->lpVtbl->GetSnapshotAsBytes(other, sizeof(bytes), bytes, &size)))
        return hr;
    order = memcmp(self->bytes, bytes, min(self->size, size));
    *out = order ? (order > 0 ? 1 : -1) : self->size > size ? 1 : self->size < size ? -1 : 0;
    return S_OK;
}
static HRESULT local_snapshot(BYTE *bytes, UINT32 *size)
{
    char guid[128];
    DWORD count = sizeof(guid);
    LSTATUS error;
    error = RegGetValueA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Cryptography", "MachineGuid",
                         RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, guid, &count);
    if (error)
        return HRESULT_FROM_WIN32(error);
    if (count < 2 || count > sizeof(guid) || guid[count - 1] || strlen(guid) != count - 1)
        return E_INVALIDARG;
    memcpy(bytes, "AAAAAAAAwine:", 13);
    memcpy(bytes + 13, guid, count - 1);
    *size = 13 + count - 1;
    return S_OK;
}
static HRESULT WINAPI address_valid(struct address *self, boolean *out)
{
    if (!out)
        return E_POINTER;
    *out = FALSE;
    return S_OK; /* No Xbox secure-sockets provider. */
}
static HRESULT WINAPI address_local(struct address *self, boolean *out)
{
    BYTE bytes[MAX_SNAPSHOT];
    UINT32 size;
    HRESULT hr;
    if (!out)
        return E_POINTER;
    *out = FALSE;
    if (FAILED(hr = local_snapshot(bytes, &size)))
        return hr;
    *out = size == self->size && !memcmp(bytes, self->bytes, size);
    return S_OK;
}
static HRESULT WINAPI address_network(struct address *self, INT32 *out)
{
    if (!out)
        return E_POINTER;
    *out = 0;
    return E_NOTIMPL; /* No observed secure peer connectivity. */
}
static const struct address_vtbl address_vtbl = {address_qi,     address_addref, address_release, address_ids,
                                                 address_name,   address_trust,  address_add,     address_remove,
                                                 address_base64, address_buffer, address_bytes,   address_compare,
                                                 address_valid,  address_local,  address_network};
static HRESULT make_address(UINT32 size, const BYTE *bytes, struct address **out)
{
    struct address *self;
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!bytes || size <= 8 || size > MAX_SNAPSHOT || memchr(bytes, 0, size))
        return E_INVALIDARG;
    if (memcmp(bytes, "AAAAAAAA", 8))
        return E_NOTIMPL;
    if (!(self = calloc(1, sizeof(*self))))
        return E_OUTOFMEMORY;
    self->lpVtbl = &address_vtbl;
    self->refs = 1;
    self->size = size;
    memcpy(self->bytes, bytes, size);
    InitializeSRWLock(&self->lock);
    *out = self;
    return S_OK;
}
struct statics;
struct statics_vtbl
{
    HRESULT(WINAPI *QueryInterface)(struct statics *, REFIID, void **);
    ULONG(WINAPI *AddRef)(struct statics *);
    ULONG(WINAPI *Release)(struct statics *);
    HRESULT(WINAPI *GetIids)(struct statics *, ULONG *, IID **);
    HRESULT(WINAPI *GetRuntimeClassName)(struct statics *, HSTRING *);
    HRESULT(WINAPI *GetTrustLevel)(struct statics *, TrustLevel *);
    HRESULT(WINAPI *CreateFromSnapshotBase64)(struct statics *, HSTRING, struct address **);
    HRESULT(WINAPI *CreateFromSnapshotBuffer)(struct statics *, IBuffer *, struct address **);
    HRESULT(WINAPI *CreateFromSnapshotBytes)(struct statics *, UINT32, const BYTE *, struct address **);
    HRESULT(WINAPI *GetLocal)(struct statics *, struct address **);
    HRESULT(WINAPI *get_MaxSnapshotBytesSize)(struct statics *, UINT32 *);
};
struct statics
{
    const struct statics_vtbl *lpVtbl;
};
static struct statics address_statics;
static HRESULT WINAPI statics_qi(struct statics *self, REFIID iid, void **out);
static ULONG WINAPI statics_addref(struct statics *self) { return 2; }
static ULONG WINAPI statics_release(struct statics *self) { return 1; }
static HRESULT WINAPI statics_ids(struct statics *self, ULONG *count, IID **out)
{
    return interface_ids(&iid_statics, count, out);
}
static HRESULT WINAPI statics_name(struct statics *self, HSTRING *out) { return address_name(NULL, out); }
static HRESULT WINAPI statics_trust(struct statics *self, TrustLevel *out) { return address_trust(NULL, out); }
static HRESULT WINAPI statics_bytes(struct statics *self, UINT32 size, const BYTE *bytes, struct address **out)
{
    return make_address(size, bytes, out);
}
static HRESULT WINAPI statics_base64(struct statics *self, HSTRING text, struct address **out)
{
    BYTE bytes[MAX_SNAPSHOT];
    DWORD size = sizeof(bytes);
    UINT32 count;
    const WCHAR *str = WindowsGetStringRawBuffer(text, &count);
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!count || count > 2048 || wcslen(str) != count)
        return E_INVALIDARG;
    if (!CryptStringToBinaryW(str, count, CRYPT_STRING_BASE64 | CRYPT_STRING_STRICT, bytes, &size, NULL, NULL))
        return E_INVALIDARG;
    return make_address(size, bytes, out);
}
static HRESULT WINAPI statics_buffer(struct statics *self, IBuffer *buffer, struct address **out)
{
    IBufferByteAccess *access;
    BYTE *bytes;
    UINT32 size;
    HRESULT hr;
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!buffer)
        return E_INVALIDARG;
    if (FAILED(hr = IBuffer_get_Length(buffer, &size)))
        return hr;
    if (size > MAX_SNAPSHOT)
        return E_INVALIDARG;
    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access)))
        return hr;
    hr = IBufferByteAccess_Buffer(access, &bytes);
    if (SUCCEEDED(hr))
        hr = make_address(size, bytes, out);
    IBufferByteAccess_Release(access);
    return hr;
}
static HRESULT WINAPI statics_local(struct statics *self, struct address **out)
{
    BYTE bytes[MAX_SNAPSHOT];
    UINT32 size;
    HRESULT hr;
    TRACE("local non-secure device identifier.\n");
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (FAILED(hr = local_snapshot(bytes, &size)))
        return hr;
    return make_address(size, bytes, out);
}
static HRESULT WINAPI statics_max(struct statics *self, UINT32 *out)
{
    if (!out)
        return E_POINTER;
    *out = MAX_SNAPSHOT;
    return S_OK;
}
static const struct statics_vtbl statics_vtbl = {statics_qi,    statics_addref, statics_release, statics_ids,
                                                 statics_name,  statics_trust,  statics_base64,  statics_buffer,
                                                 statics_bytes, statics_local,  statics_max};
static struct statics address_statics = {&statics_vtbl};
static HRESULT WINAPI factory_qi(IActivationFactory *self, REFIID iid, void **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &iid_statics))
        *out = &address_statics;
    else if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
             IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject))
        *out = self;
    else
        return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *self) { return 2; }
static ULONG WINAPI factory_release(IActivationFactory *self) { return 1; }
static HRESULT WINAPI factory_ids(IActivationFactory *self, ULONG *count, IID **out)
{
    return statics_ids(NULL, count, out);
}
static HRESULT WINAPI factory_name(IActivationFactory *self, HSTRING *out) { return address_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *self, TrustLevel *out) { return address_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *self, IInspectable **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_qi,   factory_addref, factory_release, factory_ids,
                                                    factory_name, factory_trust,  factory_activate};
static IActivationFactory factory = {&factory_vtbl};
static HRESULT WINAPI statics_qi(struct statics *self, REFIID iid, void **out)
{
    return factory_qi(&factory, iid, out);
}
HRESULT xboxlive_device_factory(HSTRING name, void **out)
{
    UINT32 count;
    const WCHAR *text;
    if (!out)
        return E_POINTER;
    *out = NULL;
    text = WindowsGetStringRawBuffer(name, &count);
    if (count != ARRAY_SIZE(class_name) - 1 || memcmp(text, class_name, count * sizeof(WCHAR)))
        return CLASS_E_CLASSNOTAVAILABLE;
    *out = &factory;
    return S_OK;
}
