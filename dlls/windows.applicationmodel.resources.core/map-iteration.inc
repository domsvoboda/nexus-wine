/* Iterate the names and resources declared in the package PRI schema.
 * SPDX-License-Identifier: LGPL-2.1-or-later */

static const IID resource_iterable_iid = {0xbf16482e,0x80ed,0x51f0,{0xb9,0xc9,0x3a,0x80,0x4e,0x2d,0x64,0x03}};
static const IID resource_iterator_iid = {0x7fdcc3d7,0xe13e,0x5f76,{0xaf,0xc6,0x07,0x69,0xc4,0x08,0x63,0x99}};
static const IID resource_pair_iid = {0xbd4b0143,0x3a22,0x5ee2,{0x92,0xed,0x7b,0xc3,0xc1,0x29,0xe5,0x2b}};
static const IID named_resource_iid = {0x1c98c219,0x0b13,0x4240,{0x89,0xa5,0xd4,0x95,0xdc,0x18,0x9a,0x00}};
extern HRESULT enumerate_package_resources(HRESULT (*visit)(const WCHAR *, UINT16, void *), void *context);

struct resource_iterator
{
    struct resource_object object;
    HSTRING *paths;
    UINT32 count, capacity, index;
    SRWLOCK lock;
};

static ULONG WINAPI iterator_release(IInspectable *iface)
{
    struct resource_iterator *iterator = CONTAINING_RECORD(from_object(iface), struct resource_iterator, object);
    ULONG ref = InterlockedDecrement(&iterator->object.ref);
    UINT32 i;
    if (!ref)
    {
        for (i = 0; i < iterator->count; i++) WindowsDeleteString(iterator->paths[i]);
        free(iterator->paths);
        WindowsDeleteString(iterator->object.value);
        free(iterator);
    }
    return ref;
}

static HRESULT WINAPI named_resolve(IInspectable *iface, IResourceCandidate **out)
{
    return resource_candidate_from_path(from_object(iface)->value, NULL, out);
}

static HRESULT WINAPI named_resolve_context(IInspectable *iface, IResourceContext *context, IResourceCandidate **out)
{
    return resource_candidate_from_path(from_object(iface)->value, context, out);
}

static HRESULT WINAPI named_uri(IInspectable *iface, IInspectable **out)
{
    static const WCHAR class_name[] = L"Windows.Foundation.Uri";
    static const WCHAR prefix[] = L"ms-resource://";
    IUriRuntimeClassFactory *factory;
    IUriRuntimeClass *uri;
    HSTRING_HEADER header;
    HSTRING factory_name, text;
    const WCHAR *path, *name;
    WCHAR *buffer;
    UINT32 size = 0, path_length;
    PACKAGE_ID *identity;
    LONG status;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    status = GetCurrentPackageId(&size, NULL);
    if (status != ERROR_INSUFFICIENT_BUFFER) return HRESULT_FROM_WIN32(status);
    if (!(identity = malloc(size))) return E_OUTOFMEMORY;
    if ((status = GetCurrentPackageId(&size, (BYTE *)identity)))
    {
        free(identity);
        return HRESULT_FROM_WIN32(status);
    }
    name = identity->name;
    path = WindowsGetStringRawBuffer(from_object(iface)->value, &path_length);
    if (!(buffer = malloc((ARRAY_SIZE(prefix) + wcslen(name) + 1 + path_length) * sizeof(*buffer))))
    {
        free(identity);
        return E_OUTOFMEMORY;
    }
    wcscpy(buffer, prefix);
    wcscat(buffer, name);
    wcscat(buffer, L"/");
    wcscat(buffer, path);
    hr = WindowsCreateString(buffer, wcslen(buffer), &text);
    free(buffer);
    free(identity);
    if (FAILED(hr)) return hr;
    WindowsCreateStringReference(class_name, ARRAY_SIZE(class_name) - 1, &header, &factory_name);
    if (SUCCEEDED(hr = RoGetActivationFactory(factory_name, &IID_IUriRuntimeClassFactory, (void **)&factory)))
    {
        hr = IUriRuntimeClassFactory_CreateUri(factory, text, &uri);
        if (SUCCEEDED(hr)) *out = (IInspectable *)uri;
        IUriRuntimeClassFactory_Release(factory);
    }
    WindowsDeleteString(text);
    return hr;
}

static HRESULT WINAPI named_get_candidates(IInspectable *iface, IInspectable **out)
{
    WARN("NamedResource Candidates at %s.\n", debugstr_hstring(from_object(iface)->value));
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI named_resolve_all(IInspectable *iface, IInspectable **out)
{
    WARN("NamedResource ResolveAll at %s.\n", debugstr_hstring(from_object(iface)->value));
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI named_all_context(IInspectable *iface, IResourceContext *context, IInspectable **out)
{
    WARN("NamedResource ResolveAllForContext at %s.\n", debugstr_hstring(from_object(iface)->value));
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get_uri)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *get_candidates)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *resolve)(IInspectable *, IResourceCandidate **);
    HRESULT (WINAPI *resolve_context)(IInspectable *, IResourceContext *, IResourceCandidate **);
    HRESULT (WINAPI *resolve_all)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *resolve_all_context)(IInspectable *, IResourceContext *, IInspectable **);
} named_vtbl =
{
    {object_query, object_addref, object_release, object_iids, object_name, object_trust},
    named_uri, named_get_candidates, named_resolve, named_resolve_context,
    named_resolve_all, named_all_context,
};

struct resource_pair
{
    struct resource_object object;
    UINT32 prefix_length;
};

static HRESULT WINAPI pair_key(IInspectable *iface, HSTRING *out)
{
    struct resource_pair *pair = CONTAINING_RECORD(from_object(iface), struct resource_pair, object);
    return WindowsSubstring(pair->object.value, pair->prefix_length, out);
}

static HRESULT WINAPI pair_value(IInspectable *iface, IInspectable **out)
{
    return create_object(&named_vtbl, &named_resource_iid,
            L"Windows.ApplicationModel.Resources.Core.NamedResource", from_object(iface)->value, (void **)out);
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get_key)(IInspectable *, HSTRING *);
    HRESULT (WINAPI *get_value)(IInspectable *, IInspectable **);
} pair_vtbl =
{
    {object_query, object_addref, object_release, object_iids, object_name, object_trust},
    pair_key, pair_value,
};

static HRESULT create_pair(struct resource_iterator *iterator, UINT32 index, IInspectable **out)
{
    struct resource_pair *pair;
    HRESULT hr;
    UINT32 length;

    *out = NULL;
    if (index >= iterator->count) return E_BOUNDS;
    if (!(pair = calloc(1, sizeof(*pair)))) return E_OUTOFMEMORY;
    pair->object.iface.lpVtbl = &pair_vtbl.inspectable;
    pair->object.ref = 1;
    pair->object.iid = &resource_pair_iid;
    pair->object.name = L"Windows.ApplicationModel.Resources.Core.ResourceMapIteratorEntry";
    WindowsGetStringRawBuffer(iterator->object.value, &length);
    pair->prefix_length = length ? length + 1 : 0;
    if (FAILED(hr = WindowsDuplicateString(iterator->paths[index], &pair->object.value)))
    {
        free(pair);
        return hr;
    }
    *out = &pair->object.iface;
    return S_OK;
}

static HRESULT WINAPI iterator_current(IInspectable *iface, IInspectable **out)
{
    struct resource_iterator *iterator = CONTAINING_RECORD(from_object(iface), struct resource_iterator, object);
    HRESULT hr;
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&iterator->lock);
    hr = create_pair(iterator, iterator->index, out);
    ReleaseSRWLockShared(&iterator->lock);
    return hr;
}

static HRESULT WINAPI iterator_has_current(IInspectable *iface, boolean *out)
{
    struct resource_iterator *iterator = CONTAINING_RECORD(from_object(iface), struct resource_iterator, object);
    if (!out) return E_POINTER;
    AcquireSRWLockShared(&iterator->lock);
    *out = iterator->index < iterator->count;
    ReleaseSRWLockShared(&iterator->lock);
    return S_OK;
}

static HRESULT WINAPI iterator_move_next(IInspectable *iface, boolean *out)
{
    struct resource_iterator *iterator = CONTAINING_RECORD(from_object(iface), struct resource_iterator, object);
    if (!out) return E_POINTER;
    AcquireSRWLockExclusive(&iterator->lock);
    if (iterator->index < iterator->count) iterator->index++;
    *out = iterator->index < iterator->count;
    ReleaseSRWLockExclusive(&iterator->lock);
    return S_OK;
}

static HRESULT WINAPI iterator_get_many(IInspectable *iface, UINT32 capacity, IInspectable **values, UINT32 *out)
{
    struct resource_iterator *iterator = CONTAINING_RECORD(from_object(iface), struct resource_iterator, object);
    HRESULT hr = S_OK;
    UINT32 count = 0;
    if (!out || (capacity && !values)) return E_POINTER;
    *out = 0;
    AcquireSRWLockExclusive(&iterator->lock);
    while (count < capacity && iterator->index + count < iterator->count)
    {
        if (FAILED(hr = create_pair(iterator, iterator->index + count, &values[count]))) break;
        count++;
    }
    if (SUCCEEDED(hr))
    {
        iterator->index += count;
        *out = count;
    }
    else while (count) IInspectable_Release(values[--count]);
    ReleaseSRWLockExclusive(&iterator->lock);
    return hr;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *current)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *has_current)(IInspectable *, boolean *);
    HRESULT (WINAPI *move_next)(IInspectable *, boolean *);
    HRESULT (WINAPI *get_many)(IInspectable *, UINT32, IInspectable **, UINT32 *);
} iterator_vtbl =
{
    {object_query, object_addref, iterator_release, object_iids, object_name, object_trust},
    iterator_current, iterator_has_current, iterator_move_next, iterator_get_many,
};

static HRESULT accumulate_resource(const WCHAR *path, UINT16 unused, void *context)
{
    struct resource_iterator *iterator = context;
    HSTRING *paths;
    UINT32 length;
    const WCHAR *prefix = WindowsGetStringRawBuffer(iterator->object.value, &length);
    HRESULT hr;
    if (length && (wcsnicmp(path, prefix, length) || path[length] != '/')) return S_OK;
    if (iterator->count == iterator->capacity)
    {
        if (iterator->capacity > UINT_MAX / (2 * sizeof(*paths))) return E_OUTOFMEMORY;
        iterator->capacity = iterator->capacity ? iterator->capacity * 2 : 32;
        if (!(paths = realloc(iterator->paths, iterator->capacity * sizeof(*paths)))) return E_OUTOFMEMORY;
        iterator->paths = paths;
    }
    if (FAILED(hr = WindowsCreateString(path, wcslen(path), &iterator->paths[iterator->count]))) return hr;
    iterator->count++;
    return S_OK;
}

static int __cdecl compare_resource_paths(const void *left, const void *right)
{
    const WCHAR *first = WindowsGetStringRawBuffer(*(const HSTRING *)left, NULL);
    const WCHAR *second = WindowsGetStringRawBuffer(*(const HSTRING *)right, NULL);
    int order = wcsicmp(first, second);

    return order ? order : wcscmp(first, second);
}

static void deduplicate_resource_paths(struct resource_iterator *iterator)
{
    UINT32 read, used = 1;

    if (iterator->count < 2) return;
    qsort(iterator->paths, iterator->count, sizeof(*iterator->paths), compare_resource_paths);
    for (read = 1; read < iterator->count; ++read)
    {
        const WCHAR *previous = WindowsGetStringRawBuffer(iterator->paths[used - 1], NULL);
        const WCHAR *current = WindowsGetStringRawBuffer(iterator->paths[read], NULL);

        if (!wcsicmp(previous, current)) WindowsDeleteString(iterator->paths[read]);
        else iterator->paths[used++] = iterator->paths[read];
    }
    iterator->count = used;
}

static struct resource_object *from_map_iterable(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct resource_object, iterable);
}

static HRESULT WINAPI iterable_query(IInspectable *iface, REFIID iid, void **out)
{
    return object_query(&from_map_iterable(iface)->iface, iid, out);
}
static ULONG WINAPI iterable_addref(IInspectable *iface) { return object_addref(&from_map_iterable(iface)->iface); }
static ULONG WINAPI iterable_release(IInspectable *iface) { return object_release(&from_map_iterable(iface)->iface); }
static HRESULT WINAPI iterable_iids(IInspectable *iface, ULONG *count, IID **out)
{ return object_iids(&from_map_iterable(iface)->iface, count, out); }
static HRESULT WINAPI iterable_name(IInspectable *iface, HSTRING *out)
{ return object_name(&from_map_iterable(iface)->iface, out); }

static HRESULT WINAPI iterable_first(IInspectable *iface, IInspectable **out)
{
    struct resource_iterator *iterator;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->object.iface.lpVtbl = &iterator_vtbl.inspectable;
    iterator->object.ref = 1;
    iterator->object.iid = &resource_iterator_iid;
    iterator->object.name = L"Windows.ApplicationModel.Resources.Core.ResourceMapIterator";
    if (FAILED(hr = WindowsDuplicateString(from_map_iterable(iface)->value, &iterator->object.value))
        || FAILED(hr = enumerate_package_resources(accumulate_resource, iterator)))
    {
        iterator_release(&iterator->object.iface);
        return hr;
    }
    deduplicate_resource_paths(iterator);
    TRACE("ResourceMap has %u items.\n", iterator->count);
    *out = &iterator->object.iface;
    return S_OK;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *first)(IInspectable *, IInspectable **);
} iterable_vtbl =
{
    {iterable_query, iterable_addref, iterable_release, iterable_iids, iterable_name, object_trust},
    iterable_first,
};
