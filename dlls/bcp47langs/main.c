/*
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winstring.h"
#include "appmodel.h"
#include "shlwapi.h"
#include "xmllite.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcp47langs);

#define MAX_PACKAGE_LANGUAGES 256

struct language_tag
{
    WCHAR name[LOCALE_NAME_MAX_LENGTH];
    BOOL selected;
};

static BOOL xml_name(IXmlReader *reader, const WCHAR *local_name)
{
    static const WCHAR foundation[] = L"http://schemas.microsoft.com/appx/manifest/foundation/windows10";
    const WCHAR *name, *ns;

    return IXmlReader_GetLocalName(reader, &name, NULL) == S_OK && name && !wcscmp(name, local_name) &&
           IXmlReader_GetNamespaceUri(reader, &ns, NULL) == S_OK && ns && !wcscmp(ns, foundation);
}

static HRESULT read_application_languages(const WCHAR *manifest, struct language_tag *tags, UINT *count)
{
    static const GUID reader_iid = {0x7279fc81,0x709d,0x4095,{0xb6,0x3d,0x69,0xfe,0x4b,0x0d,0x90,0x30}};
    BOOL package = FALSE, resources = FALSE;
    IXmlReader *reader = NULL;
    XmlNodeType node;
    IStream *stream;
    HRESULT hr;

    if (FAILED(hr = SHCreateStreamOnFileEx(manifest, STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, NULL, &stream)))
        return hr;
    if (FAILED(hr = CreateXmlReader(&reader_iid, (void **)&reader, NULL))) goto done;
    if (FAILED(hr = IXmlReader_SetProperty(reader, XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(hr = IXmlReader_SetInput(reader, (IUnknown *)stream))) goto done;

    while ((hr = IXmlReader_Read(reader, &node)) == S_OK)
    {
        UINT depth, length;
        const WCHAR *value;
        if (node != XmlNodeType_Element) continue;
        if (FAILED(hr = IXmlReader_GetDepth(reader, &depth))) goto done;
        if (!depth) package = xml_name(reader, L"Package");
        else if (depth == 1) resources = package && xml_name(reader, L"Resources");
        else if (depth == 2 && resources && xml_name(reader, L"Resource"))
        {
            hr = IXmlReader_MoveToAttributeByName(reader, L"Language", NULL);
            if (FAILED(hr)) goto done;
            if (hr == S_OK)
            {
                hr = IXmlReader_GetValue(reader, &value, &length);
                if (FAILED(hr)) goto done;
                if (length && length < LOCALE_NAME_MAX_LENGTH && IsValidLocaleName(value))
                {
                    UINT i;
                    for (i = 0; i < *count; i++)
                        if (CompareStringOrdinal(tags[i].name, -1, value, -1, TRUE) == CSTR_EQUAL) break;
                    if (i == *count)
                    {
                        if (i == MAX_PACKAGE_LANGUAGES)
                        {
                            hr = HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW);
                            goto done;
                        }
                        memcpy(tags[i].name, value, (length + 1) * sizeof(WCHAR));
                        ++*count;
                    }
                }
                if (FAILED(hr = IXmlReader_MoveToElement(reader))) goto done;
            }
        }
    }
    if (hr == S_FALSE) hr = *count ? S_OK : HRESULT_FROM_WIN32(ERROR_RESOURCE_LANG_NOT_FOUND);
done:
    if (reader) IXmlReader_Release(reader);
    IStream_Release(stream);
    return hr;
}

HRESULT WINAPI GetApplicationLanguages(const WCHAR *package, WCHAR delimiter, HSTRING *result)
{
    static const WCHAR manifest_name[] = L"\\AppxManifest.xml";
    WCHAR family[256], *manifest = NULL, *prefs = NULL, *out = NULL;
    UINT32 size = ARRAY_SIZE(family);
    DWORD pref_size = 0, pref_count = 0;
    struct language_tag *tags = NULL;
    UINT count = 0, used = 0, i;
    const WCHAR *user;
    LONG status;
    HRESULT hr;

    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!delimiter) return E_INVALIDARG;
    status = GetCurrentPackageFamilyName(&size, family);
    if (status != ERROR_SUCCESS) return HRESULT_FROM_WIN32(status);
    /* Only read declared languages for the current image's package identity.
     * Querying a different installed package requires a real registrar API. */
    if (package && CompareStringOrdinal(package, -1, family, -1, TRUE) != CSTR_EQUAL) return E_NOTIMPL;

    size = 0;
    status = GetCurrentPackagePath(&size, NULL);
    if (status != ERROR_INSUFFICIENT_BUFFER) return status ? HRESULT_FROM_WIN32(status) : E_UNEXPECTED;
    if (!size || size > 32767 - ARRAY_SIZE(manifest_name)) return E_INVALIDARG;
    hr = E_OUTOFMEMORY;
    if (!(manifest = HeapAlloc(GetProcessHeap(), 0, (size + ARRAY_SIZE(manifest_name)) * sizeof(WCHAR))) ||
        !(tags = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, MAX_PACKAGE_LANGUAGES * sizeof(*tags))) ||
        !(out = HeapAlloc(GetProcessHeap(), 0, MAX_PACKAGE_LANGUAGES * LOCALE_NAME_MAX_LENGTH * sizeof(WCHAR)))) goto done;

    status = GetCurrentPackagePath(&size, manifest);
    if (status != ERROR_SUCCESS) { hr = HRESULT_FROM_WIN32(status); goto done; }
    wcscat(manifest, manifest_name);
    if (FAILED(hr = read_application_languages(manifest, tags, &count))) goto done;
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &pref_count, NULL, &pref_size))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }
    if (!pref_size || pref_size > 65536) { hr = E_UNEXPECTED; goto done; }
    if (!(prefs = HeapAlloc(GetProcessHeap(), 0, pref_size * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &pref_count, prefs, &pref_size))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    /* Prefer exact user-list matches and then match by primary language and
     * script inferred by NLS, preserving declared order for regional ties.
     * This bounded path does not implement Windows' full distance table or
     * per-app override persistence. No matching preference means the first
     * available package language, never a hard-coded locale. */
    for (user = prefs; *user; user += wcslen(user) + 1)
    {
        int best = -1;
        WCHAR script[LOCALE_NAME_MAX_LENGTH], other_script[LOCALE_NAME_MAX_LENGTH];
        const WCHAR *sep = wcschr(user, '-');
        UINT prefix = sep ? sep - user : wcslen(user);

        if (!GetLocaleInfoEx(user, LOCALE_SSCRIPTS, script, ARRAY_SIZE(script))) *script = 0;
        for (i = 0; i < count; i++)
        {
            const WCHAR *tag = tags[i].name;
            if (CompareStringOrdinal(user, -1, tag, -1, TRUE) == CSTR_EQUAL) { best = i; break; }
            if (best >= 0 || wcslen(tag) <= prefix || tag[prefix] != '-' ||
                CompareStringOrdinal(user, prefix, tag, prefix, TRUE) != CSTR_EQUAL) continue;
            if (*script && GetLocaleInfoEx(tag, LOCALE_SSCRIPTS, other_script, ARRAY_SIZE(other_script)) &&
                !wcscmp(script, other_script)) best = i;
        }
        if (best >= 0 && !tags[best].selected)
        {
            UINT length = wcslen(tags[best].name);
            tags[best].selected = TRUE;
            if (used) out[used++] = delimiter;
            memcpy(out + used, tags[best].name, length * sizeof(WCHAR));
            used += length;
        }
    }
    if (!used)
    {
        used = wcslen(tags[0].name);
        memcpy(out, tags[0].name, used * sizeof(WCHAR));
    }
    hr = WindowsCreateString(out, used, result);
    TRACE("current package selected %u characters from %u declared languages, hr %#lx\n", used, count, hr);
done:
    HeapFree(GetProcessHeap(), 0, prefs);
    HeapFree(GetProcessHeap(), 0, out);
    HeapFree(GetProcessHeap(), 0, tags);
    HeapFree(GetProcessHeap(), 0, manifest);
    return hr;
}

HRESULT WINAPI GetFontFallbackLanguageList(const WCHAR *lang, size_t buffer_length, WCHAR *buffer,
                                           size_t *required_buffer_length)
{
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    size_t lang_length;

    FIXME("lang %s, buffer_length %Iu, buffer %p, required_buffer_length %p stub!\n",
          wine_dbgstr_w(lang), buffer_length, buffer, required_buffer_length);

    if (!buffer_length || !buffer)
        return E_INVALIDARG;

    if (!lang)
    {
        if (!GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH))
            return E_FAIL;

        lang = locale;
    }

    /* Return the original language as the fallback language list */
    lang_length = wcslen(lang) + 1;
    *required_buffer_length = lang_length;
    if (buffer_length < lang_length)
        return E_NOT_SUFFICIENT_BUFFER;

    memcpy(buffer, lang, lang_length * sizeof(WCHAR));
    return S_OK;
}

HRESULT WINAPI LanguageListAsMuiForm(WCHAR input_delimiter, HSTRING input, WCHAR output_delimiter, HSTRING *result)
{
    struct language_tag *tags;
    WCHAR name[LOCALE_NAME_MAX_LENGTH], *out;
    const WCHAR *text;
    UINT32 length;
    UINT count = 0, pos = 0, used = 0;
    HRESULT hr = E_INVALIDARG;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!input) return E_POINTER;
    text = WindowsGetStringRawBuffer(input, &length);
    if (!length || length > 65536) return E_INVALIDARG;
    if (!(tags = HeapAlloc(GetProcessHeap(), 0, MAX_PACKAGE_LANGUAGES * sizeof(*tags)))) return E_OUTOFMEMORY;
    if (!(out = HeapAlloc(GetProcessHeap(), 0, (MAX_PACKAGE_LANGUAGES * LOCALE_NAME_MAX_LENGTH + 1) * sizeof(WCHAR))))
    {
        HeapFree(GetProcessHeap(), 0, tags);
        return E_OUTOFMEMORY;
    }

    while (pos < length)
    {
        UINT start = pos, len, i;
        WCHAR *extension;
        while (pos < length && text[pos] != input_delimiter && text[pos]) pos++;
        len = pos - start;
        if (pos < length && !text[pos] && input_delimiter) goto done;
        if (pos < length) pos++;
        if (!len || len >= ARRAY_SIZE(name)) continue;
        memcpy(name, text + start, len * sizeof(WCHAR));
        name[len] = 0;
        /* Locale extensions are not MUI language qualifiers. Keep script and
         * region subtags, and canonicalize through the runtime NLS database. */
        for (extension = wcschr(name, '-'); extension && extension[1]; extension = wcschr(extension + 1, '-'))
        {
            if (extension[2] == '-') { *extension = 0; break; }
        }
        if (!IsValidLocaleName(name)) continue;
        if (count == MAX_PACKAGE_LANGUAGES) { hr = HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW); goto done; }
        if (!GetLocaleInfoEx(name, LOCALE_SNAME, tags[count].name, ARRAY_SIZE(tags[count].name))) continue;
        for (i = 0; i < count; i++)
            if (CompareStringOrdinal(tags[i].name, -1, tags[count].name, -1, TRUE) == CSTR_EQUAL) break;
        if (i != count) continue;
        len = wcslen(tags[count++].name);
        if (used) out[used++] = output_delimiter;
        memcpy(out + used, tags[count - 1].name, len * sizeof(WCHAR));
        used += len;
    }
    /* HSTRING's separate terminator completes the double-NUL MULTI_SZ. */
    if (used)
    {
        if (!output_delimiter) out[used++] = 0;
        hr = WindowsCreateString(out, used, result);
    }
    TRACE("MUI conversion selected %u languages, hr %#lx\n", count, hr);
done:
    HeapFree(GetProcessHeap(), 0, out);
    HeapFree(GetProcessHeap(), 0, tags);
    return hr;
}

HRESULT WINAPI GetUserLanguages(WCHAR delim, HSTRING *langs)
{
    FIXME("%lc, %p\n", delim, langs);
    return S_OK;
}
