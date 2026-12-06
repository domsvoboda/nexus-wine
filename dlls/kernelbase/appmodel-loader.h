/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Prepared-package DLL lookup. Reuse the bounded AppModel manifest reader;
 * PATH supplies candidate layouts, never authority to load an unrelated DLL. */
struct prepared_package
{
    WCHAR *root;
    struct package_identity *identity;
    struct package_manifest_metadata metadata;
};

static void prepared_package_free(struct prepared_package *package)
{
    package_metadata_free(&package->metadata);
    package_free(package->identity);
    package_free(package->root);
    memset(package, 0, sizeof(*package));
}
static BOOL prepared_package_read(const WCHAR *root, struct prepared_package *package)
{
    WCHAR *path, *text;
    SIZE_T length = wcslen(root);
    HANDLE file;
    BOOL valid;
    memset(package, 0, sizeof(*package));
    if (length + ARRAY_SIZE(L"\\AppxManifest.xml") > PACKAGE_PATH_LIMIT) return FALSE;
    if (!(path = package_alloc((length + ARRAY_SIZE(L"\\AppxManifest.xml")) * sizeof(WCHAR)))) return FALSE;
    wcscpy(path, root); wcscat(path, L"\\AppxManifest.xml");
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    package_free(path);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    text = package_read_manifest(file);
    CloseHandle(file);
    if (!text) return FALSE;
    package->root = package_alloc((length + 1) * sizeof(WCHAR));
    package->identity = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*package->identity));
    valid = package->root && package->identity;
    if (valid)
    {
        wcscpy(package->root, root);
        valid = package_parse_manifest(text, package->identity, L"", &package->metadata);
    }
    package_free(text);
    if (!valid) prepared_package_free(package);
    return valid;
}
static BOOL prepared_package_matches(const struct prepared_package *package, const struct package_dependency *dependency)
{
    const struct package_identity *id = package->identity;
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return package->metadata.framework && !wcsicmp(id->name, dependency->name) &&
           !wcsicmp(id->publisher, dependency->publisher) && id->version.Version >= dependency->minimum.Version &&
           (id->architecture == info.wProcessorArchitecture || id->architecture == PROCESSOR_ARCHITECTURE_NEUTRAL);
}

HMODULE load_packaged_dependency(const WCHAR *name)
{
    struct prepared_package *packages, candidate;
    struct package_identity *current = package_current();
    struct package_dependency *dependency;
    WCHAR *paths = NULL, *cursor, *end, *separator, *root, *path, *loaded_path = NULL;
    WCHAR *library_name = NULL;
    const WCHAR *basename, *p;
    unsigned int count = 0, i, j;
    DWORD size, got, attributes, error = ERROR_MOD_NOT_FOUND;
    HMODULE module = NULL, loaded;
    SIZE_T length;

    if (!current) { SetLastError(APPMODEL_ERROR_NO_PACKAGE); return NULL; }
    if (!(packages = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 128 * sizeof(*packages))))
    { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    if (!prepared_package_read(current->root, &packages[0])) { error = ERROR_INVALID_DATA; goto done; }
    count = 1;
    /* Resolve the default extension before probing the package filesystem.
     * A dot in a directory name is not a filename extension; a trailing dot
     * in the filename explicitly suppresses the default extension. */
    basename = name;
    for (p = name; *p; ++p) if (*p == '\\' || *p == '/') basename = p + 1;
    if (!wcschr(basename, '.'))
    {
        length = wcslen(name) + ARRAY_SIZE(L".dll");
        if (length > PACKAGE_PATH_LIMIT) { error = ERROR_FILENAME_EXCED_RANGE; goto done; }
        if (!(library_name = package_alloc(length * sizeof(*library_name))))
        { error = ERROR_NOT_ENOUGH_MEMORY; goto done; }
        wcscpy(library_name, name); wcscat(library_name, L".dll");
        name = library_name;
    }
    size = GetEnvironmentVariableW(L"PATH", NULL, 0);
    if (size > PACKAGE_PATH_LIMIT) goto done;
    if (!size) size = 1;
    if (!(paths = package_alloc(size * sizeof(*paths)))) { error = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    got = GetEnvironmentVariableW(L"PATH", paths, size);
    if (got >= size) goto done;
    if (!got) paths[0] = 0;

    /* Breadth-first, preserving declaration order. A candidate must satisfy a
     * dependency of a package already in the graph. Name/version checks also
     * stop cycles without recursively trusting arbitrary PATH entries. */
    for (i = 0; i < count; ++i)
    {
        for (dependency = packages[i].metadata.dependencies; dependency; dependency = dependency->next)
        {
            for (j = 1; j < count; ++j) if (prepared_package_matches(&packages[j], dependency)) break;
            if (j < count) continue;
            for (cursor = paths; *cursor; cursor = end)
            {
                separator = wcschr(cursor, ';');
                end = separator ? separator + 1 : cursor + wcslen(cursor);
                if (separator) *separator = 0;
                root = cursor;
                if (*root && root[1] == ':' && (root[2] == '\\' || root[2] == '/') &&
                    prepared_package_read(root, &candidate))
                {
                    if (prepared_package_matches(&candidate, dependency))
                    {
                        if (separator) *separator = ';';
                        if (count == 128)
                        { prepared_package_free(&candidate); error = ERROR_NOT_ENOUGH_MEMORY; goto done; }
                        packages[count++] = candidate;
                        break;
                    }
                    prepared_package_free(&candidate);
                }
                /* Restore the separators so each dependency sees all paths. */
                if (separator) *separator = ';';
            }
        }
    }
    /* Loaded-module lookup precedes graph search. Hold a reference while
     * checking its path so concurrent FreeLibrary cannot unload the module.
     * A matching name from outside this graph must never be adopted. */
    if (GetModuleHandleExW(0, name, &loaded))
    {
        if (!(loaded_path = package_alloc(PACKAGE_PATH_LIMIT * sizeof(*loaded_path))))
        { FreeLibrary(loaded); error = ERROR_NOT_ENOUGH_MEMORY; goto done; }
        got = GetModuleFileNameW(loaded, loaded_path, PACKAGE_PATH_LIMIT);
        if (got && got < PACKAGE_PATH_LIMIT)
        {
            for (i = 0; i < count; ++i)
            {
                length = wcslen(packages[i].root);
                while (length && (packages[i].root[length - 1] == '\\' || packages[i].root[length - 1] == '/')) --length;
                if (got > length && loaded_path[length] == '\\' &&
                    CompareStringOrdinal(loaded_path, length, packages[i].root, length, TRUE) == CSTR_EQUAL)
                { module = loaded; error = ERROR_SUCCESS; goto done; }
            }
        }
        FreeLibrary(loaded);
        error = ERROR_MOD_NOT_FOUND;
        goto done;
    }
    for (i = 0; i < count; ++i)
    {
        length = wcslen(packages[i].root) + wcslen(name) + 2;
        if (length > PACKAGE_PATH_LIMIT) { error = ERROR_FILENAME_EXCED_RANGE; goto done; }
        if (!(path = package_alloc(length * sizeof(*path)))) { error = ERROR_NOT_ENOUGH_MEMORY; goto done; }
        wcscpy(path, packages[i].root); wcscat(path, L"\\"); wcscat(path, name);
        attributes = GetFileAttributesW(path);
        error = GetLastError();
        if (attributes != INVALID_FILE_ATTRIBUTES)
        {
            module = LoadLibraryExW(path, NULL, 0);
            error = GetLastError();
            package_free(path);
            goto done; /* Preserve an existing package DLL's loader failure. */
        }
        package_free(path);
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) goto done;
        error = ERROR_MOD_NOT_FOUND;
    }
done:
    for (i = 0; i < count; ++i) prepared_package_free(&packages[i]);
    package_free(library_name); package_free(loaded_path); package_free(paths); package_free(packages);
    SetLastError(error);
    return module;
}
