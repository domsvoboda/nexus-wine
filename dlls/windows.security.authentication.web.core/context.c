/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

#include "initguid.h"
#define WIDL_using_Windows_Data_Json
#include "windows.data.json.h"

static HRESULT ascii_context(HSTRING input, char *output, SIZE_T capacity)
{
    const WCHAR *text;
    UINT32 i, length;
    text = WindowsGetStringRawBuffer(input, &length);
    if (!length || length >= capacity) return E_INVALIDARG;
    for (i = 0; i < length; ++i)
    {
        WCHAR c = text[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' || c == '{' || c == '}')) return E_INVALIDARG;
        output[i] = (char)c;
    }
    output[length] = 0;
    return S_OK;
}

static HRESULT json_title(IJsonValue *value, UINT32 *out)
{
    HSTRING text = NULL;
    DOUBLE number;
    HRESULT hr;
    UINT32 i, length, base = 10, result = 0;
    const WCHAR *raw;
    if (SUCCEEDED(IJsonValue_GetNumber(value, &number)))
    {
        if (!(number >= 1.0 && number <= 4294967295.0)) return E_INVALIDARG;
        result = (UINT32)number;
        if ((DOUBLE)result != number) return E_INVALIDARG;
        *out = result;
        return S_OK;
    }
    if (FAILED(hr = IJsonValue_GetString(value, &text))) return E_INVALIDARG;
    raw = WindowsGetStringRawBuffer(text, &length);
    i = 0;
    if (length > 2 && raw[0] == '0' && (raw[1] == 'x' || raw[1] == 'X')) { base = 16; i = 2; }
    if (i == length) { hr = E_INVALIDARG; goto done; }
    for (; i < length; ++i)
    {
        UINT32 digit;
        if (raw[i] >= '0' && raw[i] <= '9') digit = raw[i] - '0';
        else if (base == 16 && raw[i] >= 'a' && raw[i] <= 'f') digit = raw[i] - 'a' + 10;
        else if (base == 16 && raw[i] >= 'A' && raw[i] <= 'F') digit = raw[i] - 'A' + 10;
        else { hr = E_INVALIDARG; goto done; }
        if (digit >= base || result > (0xffffffffu - digit) / base) { hr = E_INVALIDARG; goto done; }
        result = result * base + digit;
    }
    if (!result) { hr = E_INVALIDARG; goto done; }
    *out = result; hr = S_OK;
done:
    WindowsDeleteString(text);
    return hr;
}

/* A caller-provided client remains an assertion until the broker validates the
 * package/title/client tuple. A missing client is never replaced by a default. */
HRESULT web_auth_parse_context(HSTRING package, HSTRING request_client, const char *bytes, UINT32 size,
        struct web_auth_package_context *out)
{
    static const WCHAR json_class[] = L"Windows.Data.Json.JsonValue";
    IJsonValueStatics *factory = NULL;
    IJsonValue *root = NULL, *title = NULL;
    IJsonObject *object = NULL;
    HSTRING name = NULL, json = NULL, title_key = NULL, client_key = NULL, config_client = NULL;
    WCHAR *wide = NULL;
    INT32 order;
    int count;
    HRESULT hr;
    if (!out) return E_POINTER;
    memset(out, 0, sizeof(*out));
    if (!bytes || !size || size > 65536) return E_INVALIDARG;
    /* Packaged Xbox configuration may begin with a UTF-8 signature. Keep the
     * JSON parser strict while accepting that transport encoding marker. */
    if (size >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3)) { bytes += 3; size -= 3; }
    if (FAILED(hr = ascii_context(package, out->package_family, sizeof(out->package_family)))) goto done;
    if (!(count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, size, NULL, 0))) { hr = E_INVALIDARG; goto done; }
    if (!(wide = malloc((SIZE_T)count * sizeof(*wide)))) { hr = E_OUTOFMEMORY; goto done; }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, size, wide, count) != count) { hr = E_INVALIDARG; goto done; }
    if (FAILED(hr = WindowsCreateString(json_class, ARRAY_SIZE(json_class) - 1, &name)) ||
        FAILED(hr = WindowsCreateString(wide, count, &json)) ||
        FAILED(hr = WindowsCreateString(L"TitleId", 7, &title_key)) ||
        FAILED(hr = WindowsCreateString(L"ClientId", 8, &client_key)) ||
        FAILED(hr = RoGetActivationFactory(name, &IID_IJsonValueStatics, (void **)&factory)) ||
        FAILED(hr = IJsonValueStatics_Parse(factory, json, &root)) ||
        FAILED(hr = IJsonValue_GetObject(root, &object)) ||
        FAILED(hr = IJsonObject_GetNamedValue(object, title_key, &title)) ||
        FAILED(hr = json_title(title, &out->title_id))) goto done;
    hr = IJsonObject_GetNamedString(object, client_key, &config_client);
    if (hr == WEB_E_JSON_VALUE_NOT_FOUND) hr = S_OK;
    if (FAILED(hr)) goto done;
    if (!WindowsIsStringEmpty(request_client) && !WindowsIsStringEmpty(config_client))
    {
        if (FAILED(hr = WindowsCompareStringOrdinal(request_client, config_client, &order))) goto done;
        if (order) { hr = E_INVALIDARG; goto done; }
    }
    if (WindowsIsStringEmpty(request_client)) request_client = config_client;
    if (WindowsIsStringEmpty(request_client)) { hr = S_FALSE; goto done; }
    hr = ascii_context(request_client, out->client_id, sizeof(out->client_id));
done:
    if (FAILED(hr)) memset(out, 0, sizeof(*out));
    if (title) IJsonValue_Release(title);
    if (object) IJsonObject_Release(object);
    if (root) IJsonValue_Release(root);
    if (factory) IJsonValueStatics_Release(factory);
    WindowsDeleteString(name); WindowsDeleteString(json); WindowsDeleteString(title_key);
    WindowsDeleteString(client_key); WindowsDeleteString(config_client);
    free(wide);
    return hr;
}

HRESULT web_auth_package_context(HSTRING request_client, struct web_auth_package_context *out)
{
    static const WCHAR config_name[] = L"\\xboxservices.config";
    WCHAR *root = NULL, *family = NULL, *path = NULL;
    HSTRING package = NULL;
    HANDLE file = INVALID_HANDLE_VALUE;
    LARGE_INTEGER length;
    DWORD got, offset;
    UINT32 root_length = 0, family_length = 0;
    char *bytes = NULL;
    LONG error;
    HRESULT hr;

    if (!out) return E_POINTER;
    memset(out, 0, sizeof(*out));
    error = GetCurrentPackagePath(&root_length, NULL);
    if (error != ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32(error ? error : ERROR_NOT_FOUND);
    error = GetCurrentPackageFamilyName(&family_length, NULL);
    if (error != ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32(error ? error : ERROR_NOT_FOUND);
    if (!root_length || root_length > 32768 || !family_length || family_length > 257) return E_INVALIDARG;
    if (!(root = malloc((SIZE_T)root_length * sizeof(*root))) ||
        !(family = malloc((SIZE_T)family_length * sizeof(*family))) ||
        !(path = malloc(((SIZE_T)root_length + ARRAY_SIZE(config_name)) * sizeof(*path))))
    { hr = E_OUTOFMEMORY; goto done; }
    if ((error = GetCurrentPackagePath(&root_length, root)) ||
        (error = GetCurrentPackageFamilyName(&family_length, family)))
    { hr = HRESULT_FROM_WIN32(error); goto done; }
    wcscpy(path, root);
    wcscat(path, config_name);
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) { error = GetLastError(); hr = HRESULT_FROM_WIN32(error ? error : ERROR_FILE_NOT_FOUND); goto done; }
    if (GetFileType(file) != FILE_TYPE_DISK || !GetFileSizeEx(file, &length) || length.QuadPart <= 0 || length.QuadPart > 65536)
    { hr = E_INVALIDARG; goto done; }
    if (!(bytes = malloc((SIZE_T)length.QuadPart))) { hr = E_OUTOFMEMORY; goto done; }
    offset = 0;
    while (offset < (DWORD)length.QuadPart)
    {
        if (!ReadFile(file, bytes + offset, (DWORD)length.QuadPart - offset, &got, NULL) || !got)
        { error = GetLastError(); hr = HRESULT_FROM_WIN32(error ? error : ERROR_READ_FAULT); goto done; }
        offset += got;
    }
    if (FAILED(hr = WindowsCreateString(family, lstrlenW(family), &package))) goto done;
    hr = web_auth_parse_context(package, request_client, bytes, offset, out);
done:
    if (FAILED(hr)) memset(out, 0, sizeof(*out));
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    WindowsDeleteString(package);
    free(bytes); free(root); free(family); free(path);
    return hr;
}
