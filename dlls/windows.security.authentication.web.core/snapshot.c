/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include <wchar.h>
#include "private.h"
#include "request_body.h"

void web_auth_snapshot_clear(struct web_auth_snapshot *snapshot)
{
    if (!snapshot) return;
    WindowsDeleteString(snapshot->scope);
    WindowsDeleteString(snapshot->client_id);
    WindowsDeleteString(snapshot->package_family);
    WindowsDeleteString(snapshot->target);
    WindowsDeleteString(snapshot->policy);
    WindowsDeleteString(snapshot->method);
    WindowsDeleteString(snapshot->url);
    WindowsDeleteString(snapshot->headers);
    if (snapshot->body) { SecureZeroMemory(snapshot->body, snapshot->body_size); free(snapshot->body); }
    SecureZeroMemory(snapshot, sizeof(*snapshot));
}

static BOOL string_equals(HSTRING value, const WCHAR *literal)
{
    UINT32 length;
    const WCHAR *raw = WindowsGetStringRawBuffer(value, &length);
    size_t expected = wcslen(literal);
    return length == expected && !memcmp(raw, literal, length * sizeof(*raw));
}

static HRESULT snapshot_entry(struct web_auth_snapshot *snapshot, HSTRING key, HSTRING value)
{
    HSTRING *slot = NULL;
    if (string_equals(key, L"Target")) { slot = &snapshot->target; snapshot->present |= WEB_AUTH_HAS_TARGET; }
    else if (string_equals(key, L"Policy")) { slot = &snapshot->policy; snapshot->present |= WEB_AUTH_HAS_POLICY; }
    else if (string_equals(key, L"HttpMethod")) { slot = &snapshot->method; snapshot->present |= WEB_AUTH_HAS_METHOD; }
    else if (string_equals(key, L"Url")) { slot = &snapshot->url; snapshot->present |= WEB_AUTH_HAS_URL; }
    else if (string_equals(key, L"RequestHeaders")) { slot = &snapshot->headers; snapshot->present |= WEB_AUTH_HAS_HEADERS; }
    else if (string_equals(key, L"PackageFamilyName")) slot = &snapshot->package_family;
    else if (string_equals(key, L"TitleUpsellFeatures"))
    {
        UINT32 i, length;
        const WCHAR *raw = WindowsGetStringRawBuffer(value, &length);
        /* This is presentation metadata for the provider's optional upsell UI.
         * It cannot grant a privilege or replace authenticated broker claims. */
        if (length > 1024) return E_INVALIDARG;
        for (i = 0; i < length; i++) if (raw[i] < 0x20 || raw[i] > 0x7e) return E_INVALIDARG;
        return S_OK;
    }
    else if (string_equals(key, L"SwitchAccount"))
    {
        if (!WindowsIsStringEmpty(value)) return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        snapshot->switch_account = TRUE;
        return S_OK;
    }
    else if (string_equals(key, L"ForceRefresh"))
    {
        if (string_equals(value, L"true")) snapshot->force_refresh = TRUE;
        else if (!string_equals(value, L"false")) return E_INVALIDARG;
        return S_OK;
    }
    else if (string_equals(key, L"RequestBody"))
    {
        enum web_auth_decode_result result;
        const WCHAR *raw;
        size_t body_size;
        UINT32 length;
        snapshot->present |= WEB_AUTH_HAS_BODY;
        raw = WindowsGetStringRawBuffer(value, &length);
        result = web_auth_decode_request_body((const uint16_t *)raw, length, &snapshot->body, &body_size);
        snapshot->body_size = body_size;
        if (result == WEB_AUTH_DECODE_NO_MEMORY) return E_OUTOFMEMORY;
        if (result == WEB_AUTH_DECODE_TOO_LARGE) return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        return result == WEB_AUTH_DECODE_OK ? S_OK : E_INVALIDARG;
    }
    else return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    return WindowsDuplicateString(value, slot);
}

HRESULT web_auth_snapshot_request(IWebTokenRequest *request, struct web_auth_snapshot *snapshot)
{
    IMap_HSTRING_HSTRING *properties = NULL;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iterable = NULL;
    IIterator_IKeyValuePair_HSTRING_HSTRING *iterator = NULL;
    IKeyValuePair_HSTRING_HSTRING *pair = NULL;
    HSTRING key = NULL, value = NULL;
    boolean current;
    HRESULT hr;
    if (!request || !snapshot) return E_INVALIDARG;
    memset(snapshot, 0, sizeof(*snapshot));
    if (FAILED(hr = IWebTokenRequest_get_Scope(request, &snapshot->scope)) ||
        FAILED(hr = IWebTokenRequest_get_ClientId(request, &snapshot->client_id)) ||
        FAILED(hr = IWebTokenRequest_get_PromptType(request, &snapshot->prompt)) ||
        FAILED(hr = IWebTokenRequest_get_Properties(request, &properties))) goto done;
    if (!properties) { hr = E_UNEXPECTED; goto done; }
    if (FAILED(hr = IMap_HSTRING_HSTRING_QueryInterface(properties, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable))) goto done;
    if (!iterable) { hr = E_UNEXPECTED; goto done; }
    if (FAILED(hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First(iterable, &iterator))) goto done;
    if (!iterator) { hr = E_UNEXPECTED; goto done; }
    if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent(iterator, &current))) goto done;
    while (current)
    {
        if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current(iterator, &pair))) goto done;
        if (!pair) { hr = E_UNEXPECTED; goto done; }
        if (FAILED(hr = IKeyValuePair_HSTRING_HSTRING_get_Key(pair, &key)) ||
            FAILED(hr = IKeyValuePair_HSTRING_HSTRING_get_Value(pair, &value)) ||
            FAILED(hr = snapshot_entry(snapshot, key, value))) goto done;
        WindowsDeleteString(key); key = NULL;
        WindowsDeleteString(value); value = NULL;
        IKeyValuePair_HSTRING_HSTRING_Release(pair); pair = NULL;
        if (FAILED(hr = IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext(iterator, &current))) goto done;
    }
done:
    WindowsDeleteString(key); WindowsDeleteString(value);
    if (pair) IKeyValuePair_HSTRING_HSTRING_Release(pair);
    if (iterator) IIterator_IKeyValuePair_HSTRING_HSTRING_Release(iterator);
    if (iterable) IIterable_IKeyValuePair_HSTRING_HSTRING_Release(iterable);
    if (properties) IMap_HSTRING_HSTRING_Release(properties);
    if (FAILED(hr)) web_auth_snapshot_clear(snapshot);
    return hr;
}

/* A caller's family is only an assertion; activation remains authoritative. */
HRESULT web_auth_snapshot_validate_package(const struct web_auth_snapshot *snapshot, const char *family)
{
    const WCHAR *requested;
    WCHAR actual[257];
    UINT32 length, i;
    SIZE_T actual_length;
    if (!snapshot || !family) return E_INVALIDARG;
    if (WindowsIsStringEmpty(snapshot->package_family)) return S_OK;
    requested = WindowsGetStringRawBuffer(snapshot->package_family, &length);
    actual_length = strlen(family);
    if (actual_length >= ARRAY_SIZE(actual) || length != actual_length) return E_ACCESSDENIED;
    for (i = 0; i < length; i++) actual[i] = (unsigned char)family[i];
    return CompareStringOrdinal(requested, length, actual, length, TRUE) == CSTR_EQUAL ? S_OK : E_ACCESSDENIED;
}
