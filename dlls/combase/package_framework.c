/* Resolve declared framework classes from externally supplied package layouts.
 *
 * This does not register packages or claim that they are installed. The Windows
 * PATH supplied by Wine is searched for unpacked framework package directories;
 * their identities must satisfy a direct dependency in the application manifest.
 *
 * Copyright 2026
 * This library is free software; you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License as published by the Free
 * Software Foundation; either version 2.1, or any later version.
 */
#define COBJMACROS
#include <stdlib.h>
#include <wchar.h>
#include "objbase.h"
#include "appmodel.h"
#include "package_private.h"

struct dependency { struct dependency *next; WCHAR *name, *publisher; ULONGLONG minimum; };
HRESULT package_get_activation_from_root(const WCHAR *, const WCHAR *, WCHAR **);

void package_manifest_close(struct package_manifest_reader *reader)
{
    if (reader->reader) IXmlReader_Release(reader->reader);
    if (reader->stream) IStream_Release(reader->stream);
    if (reader->module) FreeLibrary(reader->module);
}
HRESULT package_manifest_open(const WCHAR *root, struct package_manifest_reader *reader)
{
    static const WCHAR suffix[] = L"\\AppxManifest.xml";
    HRESULT (WINAPI *create_reader)(REFIID, void **, IMalloc *);
    WCHAR *path;
    HANDLE file = INVALID_HANDLE_VALUE;
    HGLOBAL memory = NULL;
    DWORD size, read;
    BYTE *bytes;
    HRESULT hr = E_FAIL;
    memset(reader, 0, sizeof(*reader));
    if (!(path = malloc((wcslen(root) + ARRAY_SIZE(suffix)) * sizeof(*path)))) return E_OUTOFMEMORY;
    wcscpy(path, root); wcscat(path, suffix);
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    free(path);
    if (file == INVALID_HANDLE_VALUE) return E_FAIL;
    if ((size = GetFileSize(file, NULL)) == INVALID_FILE_SIZE || !size || size > 1024 * 1024) goto done;
    if (!(memory = GlobalAlloc(GMEM_MOVEABLE, size))) { hr = E_OUTOFMEMORY; goto done; }
    if (!(bytes = GlobalLock(memory))) goto done;
    if (!ReadFile(file, bytes, size, &read, NULL) || read != size) { GlobalUnlock(memory); goto done; }
    GlobalUnlock(memory);
    if (FAILED(hr = CreateStreamOnHGlobal(memory, TRUE, &reader->stream))) goto done;
    memory = NULL;
    if (!(reader->module = LoadLibraryW(L"xmllite.dll")) ||
        !(create_reader = (void *)GetProcAddress(reader->module, "CreateXmlReader"))) { hr = E_FAIL; goto done; }
    if (FAILED(hr = create_reader(&IID_IXmlReader, (void **)&reader->reader, NULL))) goto done;
    if (SUCCEEDED(hr = IXmlReader_SetProperty(reader->reader, XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)))
        hr = IXmlReader_SetInput(reader->reader, (IUnknown *)reader->stream);
done:
    if (memory) GlobalFree(memory);
    CloseHandle(file);
    if (FAILED(hr)) { package_manifest_close(reader); memset(reader, 0, sizeof(*reader)); }
    return hr;
}
static BOOL attribute(IXmlReader *reader, const WCHAR *name, WCHAR **out)
{
    const WCHAR *value;
    *out = NULL;
    if (IXmlReader_MoveToAttributeByName(reader, name, NULL) != S_OK) return FALSE;
    if (SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL))) *out = wcsdup(value);
    IXmlReader_MoveToElement(reader);
    return *out != NULL;
}
static BOOL parse_version(const WCHAR *text, ULONGLONG *version)
{
    unsigned int part, digits, i;
    ULONGLONG result = 0;
    const WCHAR *p = text;
    for (i = 0; i < 4; ++i)
    {
        part = digits = 0;
        while (*p >= '0' && *p <= '9')
        {
            if (++digits > 5 || (part = part * 10 + *p++ - '0') > 65535) return FALSE;
        }
        if (!digits || (i != 3 && *p++ != '.') || (i == 3 && *p)) return FALSE;
        result = (result << 16) | part;
    }
    *version = result; return TRUE;
}
BOOL package_manifest_foundation_namespace(const WCHAR *uri)
{
    return !wcscmp(uri, L"http://schemas.microsoft.com/appx/manifest/foundation/windows10") ||
           !wcscmp(uri, L"http://schemas.microsoft.com/appx/2010/manifest") ||
           !wcscmp(uri, L"http://schemas.microsoft.com/appx/2013/manifest");
}
static void free_dependencies(struct dependency *dependency)
{
    struct dependency *next;
    while (dependency) { next = dependency->next; free(dependency->name); free(dependency->publisher); free(dependency); dependency = next; }
}
static HRESULT read_dependencies(const WCHAR *root, struct dependency **out)
{
    struct package_manifest_reader state;
    struct dependency *dependency, **tail = out;
    XmlNodeType type;
    const WCHAR *name, *uri;
    WCHAR *minimum;
    UINT depth, dependencies_depth = ~0u, count = 0;
    HRESULT hr;
    *out = NULL;
    if (FAILED(hr = package_manifest_open(root, &state))) return hr;
    while ((hr = IXmlReader_Read(state.reader, &type)) == S_OK)
    {
        if (FAILED(hr = IXmlReader_GetDepth(state.reader, &depth))) break;
        if (type != XmlNodeType_Element && type != XmlNodeType_EndElement) continue;
        if (FAILED(hr = IXmlReader_GetLocalName(state.reader, &name, NULL)) ||
            FAILED(hr = IXmlReader_GetNamespaceUri(state.reader, &uri, NULL))) break;
        if (!package_manifest_foundation_namespace(uri)) continue;
        if (type == XmlNodeType_Element && depth == 1 && !wcscmp(name, L"Dependencies")) dependencies_depth = depth;
        else if (type == XmlNodeType_EndElement && depth == dependencies_depth) dependencies_depth = ~0u;
        else if (type == XmlNodeType_Element && dependencies_depth != ~0u && depth == dependencies_depth + 1 &&
                 !wcscmp(name, L"PackageDependency"))
        {
            if (++count > 128 || !(dependency = calloc(1, sizeof(*dependency)))) { hr = E_OUTOFMEMORY; break; }
            minimum = NULL;
            if (!attribute(state.reader, L"Name", &dependency->name) ||
                !attribute(state.reader, L"Publisher", &dependency->publisher) ||
                !attribute(state.reader, L"MinVersion", &minimum) || !parse_version(minimum, &dependency->minimum))
            { free(minimum); free_dependencies(dependency); hr = E_FAIL; break; }
            free(minimum); *tail = dependency; tail = &dependency->next;
        }
    }
    package_manifest_close(&state);
    if (hr == S_FALSE) return S_OK;
    free_dependencies(*out); *out = NULL; return hr;
}
static BOOL framework_matches(const WCHAR *root, const struct dependency *dependencies, const WCHAR *wanted)
{
    struct package_manifest_reader state;
    const struct dependency *dependency;
    XmlNodeType type;
    const WCHAR *name, *uri, *value;
    WCHAR *identity_name = NULL, *publisher = NULL, *version_text = NULL, *architecture = NULL;
    ULONGLONG version = 0;
    UINT depth, framework_depth = ~0u;
    BOOL framework = FALSE, valid = FALSE, identity = FALSE;
    HRESULT hr;
    if (FAILED(package_manifest_open(root, &state))) return FALSE;
    while ((hr = IXmlReader_Read(state.reader, &type)) == S_OK)
    {
        if (FAILED(IXmlReader_GetDepth(state.reader, &depth))) break;
        if (type == XmlNodeType_Text && framework_depth != ~0u && depth == framework_depth + 1 &&
            SUCCEEDED(IXmlReader_GetValue(state.reader, &value, NULL)) && !wcsicmp(value, L"true")) framework = TRUE;
        if (type != XmlNodeType_Element && type != XmlNodeType_EndElement) continue;
        if (FAILED(IXmlReader_GetLocalName(state.reader, &name, NULL)) || FAILED(IXmlReader_GetNamespaceUri(state.reader, &uri, NULL))) break;
        if (!package_manifest_foundation_namespace(uri)) continue;
        if (type == XmlNodeType_Element && depth == 1 && !wcscmp(name, L"Identity"))
        {
            if (identity || !attribute(state.reader, L"Name", &identity_name) ||
                !attribute(state.reader, L"Publisher", &publisher) || !attribute(state.reader, L"Version", &version_text) ||
                !attribute(state.reader, L"ProcessorArchitecture", &architecture) || !parse_version(version_text, &version)) break;
            identity = TRUE;
        }
        else if (type == XmlNodeType_Element && depth == 2 && !wcscmp(name, L"Framework")) framework_depth = depth;
        else if (type == XmlNodeType_EndElement && depth == framework_depth) framework_depth = ~0u;
    }
    if (hr == S_FALSE && identity && framework &&
#ifdef _WIN64
        (!wcsicmp(architecture, L"x64") || !wcsicmp(architecture, L"neutral")))
#else
        (!wcsicmp(architecture, L"x86") || !wcsicmp(architecture, L"neutral")))
#endif
        for (dependency = dependencies; dependency; dependency = dependency->next)
            if ((!wanted || !wcsicmp(identity_name, wanted)) && !wcsicmp(identity_name, dependency->name) && !wcsicmp(publisher, dependency->publisher) &&
                version >= dependency->minimum) { valid = TRUE; break; }
    free(identity_name); free(publisher); free(version_text); free(architecture); package_manifest_close(&state); return valid;
}
HRESULT package_get_framework_activation(const WCHAR *root, const WCHAR *classid, WCHAR **out)
{
    struct dependency *dependencies = NULL;
    WCHAR *paths = NULL, *cursor, *next;
    DWORD size;
    HRESULT hr = REGDB_E_CLASSNOTREG;
    *out = NULL;
    if (FAILED(read_dependencies(root, &dependencies)) || !dependencies) goto done;
    size = GetEnvironmentVariableW(L"PATH", NULL, 0);
    if (!size || size > 32768 || !(paths = malloc(size * sizeof(*paths)))) goto done;
    if (!GetEnvironmentVariableW(L"PATH", paths, size)) goto done;
    for (cursor = paths; cursor && *cursor; cursor = next)
    {
        next = wcschr(cursor, ';'); if (next) *next++ = 0;
        if (!cursor[0] || !cursor[1] || !cursor[2] || cursor[1] != ':' || (cursor[2] != '\\' && cursor[2] != '/')) continue;
        if (!framework_matches(cursor, dependencies, NULL)) continue;
        hr = package_get_activation_from_root(cursor, classid, out);
        if (hr != REGDB_E_CLASSNOTREG) break;
    }
done:
    free(paths); free_dependencies(dependencies); return hr;
}

/* Resolve only a framework declared by the calling package and satisfying
 * its identity, publisher, version and architecture requirements. */
HRESULT WINAPI __wine_get_framework_package_path(const WCHAR *name, WCHAR **out)
{
    struct dependency *dependencies = NULL;
    WCHAR *root = NULL, *paths = NULL, *cursor, *next;
    UINT32 root_len = 0;
    DWORD size;
    HRESULT hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    if (!name || !out) return E_INVALIDARG;
    *out = NULL;
    if (!*name || GetCurrentPackagePath(&root_len, NULL) != ERROR_INSUFFICIENT_BUFFER || !root_len || root_len > 32768) return hr;
    if (!(root = malloc(root_len * sizeof(*root)))) return E_OUTOFMEMORY;
    if (GetCurrentPackagePath(&root_len, root)) goto done;
    if (FAILED(hr = read_dependencies(root, &dependencies))) goto done;
    hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (!dependencies) goto done;
    size = GetEnvironmentVariableW(L"PATH", NULL, 0);
    if (!size || size > 32768) goto done;
    if (!(paths = malloc(size * sizeof(*paths)))) { hr = E_OUTOFMEMORY; goto done; }
    if (!GetEnvironmentVariableW(L"PATH", paths, size)) goto done;
    for (cursor = paths; cursor && *cursor; cursor = next)
    {
        next = wcschr(cursor, ';'); if (next) *next++ = 0;
        if (!cursor[0] || !cursor[1] || !cursor[2] || cursor[1] != ':' || (cursor[2] != '\\' && cursor[2] != '/')) continue;
        if (!framework_matches(cursor, dependencies, name)) continue;
        size = (wcslen(cursor) + 1) * sizeof(*cursor);
        if (!(*out = CoTaskMemAlloc(size))) { hr = E_OUTOFMEMORY; break; }
        memcpy(*out, cursor, size);
        hr = S_OK;
        break;
    }
done:
    free(root); free(paths); free_dependencies(dependencies);
    return hr;
}
