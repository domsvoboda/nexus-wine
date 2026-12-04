/* WinRT activation of classes declared by an unpacked application package.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */
#define COBJMACROS
#include <stdlib.h>
#include <wchar.h>
#include "objbase.h"
#include "appmodel.h"
#include "initguid.h"
#include "package_private.h"
static BOOL valid_relative_path(const WCHAR *path)
{
    const WCHAR *p = path, *start = path;
    if (!*path || *path == '/' || *path == '\\') return FALSE;
    for (;; p++)
    {
        if (*p == ':' || *p == '?' || *p == '*') return FALSE;
        if (!*p || *p == '/' || *p == '\\')
        {
            if (p == start || (p - start == 1 && *start == '.') ||
                (p - start == 2 && start[0] == '.' && start[1] == '.')) return FALSE;
            if (!*p) return TRUE;
            start = p + 1;
        }
    }
}

/* Resolve in-process servers declared by one unpacked package. */
HRESULT package_get_activation_from_root(const WCHAR *root, const WCHAR *classid, WCHAR **out)
{
    WCHAR *server = NULL, *result = NULL;
    UINT depth, extension_depth = ~0u, server_depth = ~0u, path_depth = ~0u;
    BOOL found = FALSE;
    XmlNodeType type;
    struct package_manifest_reader state = {0};
    IXmlReader *reader;
    HRESULT hr = REGDB_E_CLASSNOTREG;
    const WCHAR *name, *uri, *value;

    *out = NULL;
    hr = package_manifest_open(root, &state);
    if (FAILED(hr)) { if (hr != E_OUTOFMEMORY) hr = REGDB_E_CLASSNOTREG; goto done; }
    hr = REGDB_E_CLASSNOTREG;
    reader = state.reader;
    while (IXmlReader_Read(reader, &type) == S_OK)
    {
        if (FAILED(IXmlReader_GetDepth(reader, &depth))) break;
        if (type == XmlNodeType_Text && depth == path_depth + 1)
        {
            if (SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL)))
            {
                free(server);
                server = wcsdup(value);
                if (!server) { hr = E_OUTOFMEMORY; goto done; }
            }
        }
        if (type != XmlNodeType_Element && type != XmlNodeType_EndElement) continue;
        if (FAILED(IXmlReader_GetLocalName(reader, &name, NULL)) ||
            FAILED(IXmlReader_GetNamespaceUri(reader, &uri, NULL))) break;
        if (!package_manifest_foundation_namespace(uri)) continue;
        if (type == XmlNodeType_Element)
        {
            if (!wcscmp(name, L"Extension") && IXmlReader_MoveToAttributeByName(reader, L"Category", NULL) == S_OK)
            {
                if (SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL)) &&
                    !wcscmp(value, L"windows.activatableClass.inProcessServer")) extension_depth = depth;
                IXmlReader_MoveToElement(reader);
            }
            else if (!wcscmp(name, L"InProcessServer") && depth == extension_depth + 1)
            {
                server_depth = depth; found = FALSE; free(server); server = NULL;
            }
            else if (!wcscmp(name, L"Path") && depth == server_depth + 1) path_depth = depth;
            else if (!wcscmp(name, L"ActivatableClass") && depth == server_depth + 1 &&
                     IXmlReader_MoveToAttributeByName(reader, L"ActivatableClassId", NULL) == S_OK)
            {
                if (SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL)) && !wcscmp(value, classid)) found = TRUE;
                IXmlReader_MoveToElement(reader);
            }
        }
        else if (depth == path_depth) path_depth = ~0u;
        else if (depth == server_depth)
        {
            if (found && server && valid_relative_path(server))
            {
                if (!(result = malloc((wcslen(root) + wcslen(server) + 2) * sizeof(*result)))) { hr = E_OUTOFMEMORY; goto done; }
                wcscpy(result, root); wcscat(result, L"\\"); wcscat(result, server);
                *out = result; hr = S_OK; goto done;
            }
            server_depth = ~0u;
        }
        else if (depth == extension_depth) extension_depth = ~0u;
    }
done:
    package_manifest_close(&state);
    free(server);
    return hr;
}

HRESULT package_get_framework_activation(const WCHAR *root, const WCHAR *classid, WCHAR **out);
static HRESULT package_get_activation_library_uncached(const WCHAR *classid, WCHAR **out)
{
    UINT32 len = 0;
    WCHAR *root;
    HRESULT hr;
    *out = NULL;
    if (GetCurrentPackagePath(&len, NULL) != ERROR_INSUFFICIENT_BUFFER || !len || len > 32768) return REGDB_E_CLASSNOTREG;
    if (!(root = malloc(len * sizeof(*root)))) return E_OUTOFMEMORY;
    if (GetCurrentPackagePath(&len, root)) { free(root); return REGDB_E_CLASSNOTREG; }
    hr = package_get_activation_from_root(root, classid, out);
    if (hr == REGDB_E_CLASSNOTREG) hr = package_get_framework_activation(root, classid, out);
    free(root);
    return hr;
}

/* Package and dependency manifests do not change during a packaged process.
 * Remember successful and absent class lookups: repeatedly parsing every
 * manifest for a frequently requested system factory can dominate startup. */
struct package_class_cache_entry
{
    struct package_class_cache_entry *next;
    WCHAR *classid, *path;
    HRESULT result;
};
static SRWLOCK package_class_cache_lock = SRWLOCK_INIT;
static struct package_class_cache_entry *package_class_cache;

HRESULT package_get_activation_library(const WCHAR *classid, WCHAR **out)
{
    struct package_class_cache_entry *entry, *candidate;
    WCHAR *path = NULL;
    HRESULT hr;
    *out = NULL;
    AcquireSRWLockShared(&package_class_cache_lock);
    for (entry = package_class_cache; entry; entry = entry->next)
        if (!wcscmp(entry->classid, classid)) break;
    if (entry)
    {
        hr = entry->result;
        if (entry->path && !(*out = wcsdup(entry->path))) hr = E_OUTOFMEMORY;
        ReleaseSRWLockShared(&package_class_cache_lock);
        return hr;
    }
    ReleaseSRWLockShared(&package_class_cache_lock);
    hr = package_get_activation_library_uncached(classid, &path);
    if ((hr == S_OK || hr == REGDB_E_CLASSNOTREG) && (candidate = calloc(1, sizeof(*candidate))))
    {
        candidate->classid = wcsdup(classid);
        candidate->path = path ? wcsdup(path) : NULL;
        candidate->result = hr;
        if (candidate->classid && (!path || candidate->path))
        {
            AcquireSRWLockExclusive(&package_class_cache_lock);
            candidate->next = package_class_cache;
            package_class_cache = candidate;
            ReleaseSRWLockExclusive(&package_class_cache_lock);
        }
        else { free(candidate->classid); free(candidate->path); free(candidate); }
    }
    *out = path;
    return hr;
}
