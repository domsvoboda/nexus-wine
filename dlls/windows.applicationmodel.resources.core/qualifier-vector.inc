/* Expose the selected resource candidate language in a WinRT collection.
 * SPDX-License-Identifier: LGPL-2.1-or-later */

static const IID qualifier_iid = {0x785da5b2,0x4afd,0x4376,{0xa8,0x88,0xc5,0xf9,0xa6,0xb7,0xa0,0x5c}};
static const IID qualifier_view_iid = {0xb82c58dc,0x1cc0,0x53f0,{0xb0,0xf4,0x66,0xef,0x39,0xa8,0x1c,0xd6}};
static const IID qualifier_iterable_iid = {0x2eee68e2,0x687c,0x5f7a,{0xa1,0x4e,0x58,0x8c,0x4d,0x30,0x89,0xe1}};
static const IID qualifier_iterator_iid = {0xfedb74db,0xe74f,0x597a,{0xb9,0xbf,0x70,0x4b,0x0d,0xad,0xca,0x38}};

struct qualifier
{
    struct resource_object object;
    BOOL is_default, is_match;
    DOUBLE score;
};

static HRESULT WINAPI qualifier_name(IInspectable *iface, HSTRING *out)
{
    return WindowsCreateString(L"Language", 8, out);
}

static HRESULT WINAPI qualifier_value(IInspectable *iface, HSTRING *out)
{
    return WindowsDuplicateString(from_object(iface)->value, out);
}

static HRESULT WINAPI qualifier_default(IInspectable *iface, boolean *out)
{
    if (!out) return E_POINTER;
    *out = CONTAINING_RECORD(from_object(iface), struct qualifier, object)->is_default;
    return S_OK;
}

static HRESULT WINAPI qualifier_match(IInspectable *iface, boolean *out)
{
    if (!out) return E_POINTER;
    *out = CONTAINING_RECORD(from_object(iface), struct qualifier, object)->is_match;
    return S_OK;
}

static HRESULT WINAPI qualifier_score(IInspectable *iface, DOUBLE *out)
{
    if (!out) return E_POINTER;
    *out = CONTAINING_RECORD(from_object(iface), struct qualifier, object)->score;
    return S_OK;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get_name)(IInspectable *, HSTRING *);
    HRESULT (WINAPI *get_value)(IInspectable *, HSTRING *);
    HRESULT (WINAPI *get_default)(IInspectable *, boolean *);
    HRESULT (WINAPI *get_match)(IInspectable *, boolean *);
    HRESULT (WINAPI *get_score)(IInspectable *, DOUBLE *);
} qualifier_vtbl =
{
    {object_query, object_addref, object_release, object_iids, object_name, object_trust},
    qualifier_name, qualifier_value, qualifier_default, qualifier_match, qualifier_score,
};

struct qualifier_collection
{
    struct resource_object object;
    IInspectable *item;
    LONG past_end;
};

static struct qualifier_collection *from_qualifier_collection(IInspectable *iface)
{
    return CONTAINING_RECORD(from_object(iface), struct qualifier_collection, object);
}

static ULONG WINAPI qualifier_collection_release(IInspectable *iface)
{
    struct qualifier_collection *collection = from_qualifier_collection(iface);
    ULONG ref = InterlockedDecrement(&collection->object.ref);

    if (!ref)
    {
        if (collection->item) IInspectable_Release(collection->item);
        free(collection);
    }
    return ref;
}

static HRESULT WINAPI qualifier_view_get_at(IInspectable *iface, UINT32 index, IInspectable **out)
{
    struct qualifier_collection *view = from_qualifier_collection(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (index || !view->item) return E_BOUNDS;
    IInspectable_AddRef(view->item);
    *out = view->item;
    return S_OK;
}

static HRESULT WINAPI qualifier_view_size(IInspectable *iface, UINT32 *out)
{
    if (!out) return E_POINTER;
    *out = !!from_qualifier_collection(iface)->item;
    return S_OK;
}

static HRESULT WINAPI qualifier_view_index_of(IInspectable *iface, IInspectable *item, UINT32 *index, boolean *found)
{
    if (!index || !found) return E_POINTER;
    *index = 0;
    *found = item && item == from_qualifier_collection(iface)->item;
    return S_OK;
}

static HRESULT WINAPI qualifier_view_get_many(IInspectable *iface, UINT32 index, UINT32 capacity,
        IInspectable **out, UINT32 *count)
{
    struct qualifier_collection *view = from_qualifier_collection(iface);
    if (!count || (capacity && !out)) return E_POINTER;
    *count = 0;
    if (index > !!view->item) return E_BOUNDS;
    if (!index && capacity && view->item)
    {
        IInspectable_AddRef(view->item);
        out[0] = view->item;
        *count = 1;
    }
    return S_OK;
}

static HRESULT WINAPI qualifier_iterator_current(IInspectable *iface, IInspectable **out)
{
    return qualifier_view_get_at(iface, InterlockedCompareExchange(&from_qualifier_collection(iface)->past_end, 0, 0), out);
}

static HRESULT WINAPI qualifier_iterator_has_current(IInspectable *iface, boolean *out)
{
    struct qualifier_collection *iterator = from_qualifier_collection(iface);
    if (!out) return E_POINTER;
    *out = iterator->item && !InterlockedCompareExchange(&iterator->past_end, 0, 0);
    return S_OK;
}

static HRESULT WINAPI qualifier_iterator_move_next(IInspectable *iface, boolean *out)
{
    if (!out) return E_POINTER;
    InterlockedExchange(&from_qualifier_collection(iface)->past_end, 1);
    *out = FALSE;
    return S_OK;
}

static HRESULT WINAPI qualifier_iterator_get_many(IInspectable *iface, UINT32 capacity,
        IInspectable **out, UINT32 *count)
{
    struct qualifier_collection *iterator = from_qualifier_collection(iface);
    if (!count || (capacity && !out)) return E_POINTER;
    *count = 0;
    if (capacity && iterator->item && !InterlockedExchange(&iterator->past_end, 1))
    {
        IInspectable_AddRef(iterator->item);
        out[0] = iterator->item;
        *count = 1;
    }
    return S_OK;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *current)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *has_current)(IInspectable *, boolean *);
    HRESULT (WINAPI *move_next)(IInspectable *, boolean *);
    HRESULT (WINAPI *get_many)(IInspectable *, UINT32, IInspectable **, UINT32 *);
} qualifier_iterator_vtbl =
{
    {object_query, object_addref, qualifier_collection_release, object_iids, object_name, object_trust},
    qualifier_iterator_current, qualifier_iterator_has_current, qualifier_iterator_move_next,
    qualifier_iterator_get_many,
};

static struct qualifier_collection *from_qualifier_iterable(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct qualifier_collection, object.iterable);
}

static HRESULT WINAPI qualifier_iterator_first(IInspectable *iface, IInspectable **out)
{
    struct qualifier_collection *iterator, *collection = from_qualifier_iterable(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(iterator = calloc(1, sizeof(*iterator)))) return E_OUTOFMEMORY;
    iterator->object.iface.lpVtbl = &qualifier_iterator_vtbl.inspectable;
    iterator->object.ref = 1;
    iterator->object.iid = &qualifier_iterator_iid;
    iterator->object.name = L"Windows.ApplicationModel.Resources.Core.ResourceQualifierVectorViewIterator";
    if ((iterator->item = collection->item)) IInspectable_AddRef(iterator->item);
    *out = &iterator->object.iface;
    return S_OK;
}

static HRESULT WINAPI qualifier_iterable_query(IInspectable *iface, REFIID iid, void **out)
{
    return IInspectable_QueryInterface(&from_qualifier_iterable(iface)->object.iface, iid, out);
}

static ULONG WINAPI qualifier_iterable_addref(IInspectable *iface)
{
    return object_addref(&from_qualifier_iterable(iface)->object.iface);
}

static ULONG WINAPI qualifier_iterable_release(IInspectable *iface)
{
    return qualifier_collection_release(&from_qualifier_iterable(iface)->object.iface);
}

static HRESULT WINAPI qualifier_iterable_iids(IInspectable *iface, ULONG *count, IID **out)
{
    return IInspectable_GetIids(&from_qualifier_iterable(iface)->object.iface, count, out);
}

static HRESULT WINAPI qualifier_iterable_name(IInspectable *iface, HSTRING *out)
{
    return object_name(&from_qualifier_iterable(iface)->object.iface, out);
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *first)(IInspectable *, IInspectable **);
} qualifier_iterable_vtbl =
{
    {qualifier_iterable_query, qualifier_iterable_addref, qualifier_iterable_release,
            qualifier_iterable_iids, qualifier_iterable_name, object_trust},
    qualifier_iterator_first,
};

static HRESULT WINAPI qualifier_view_query(IInspectable *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (!IsEqualIID(iid, &qualifier_iterable_iid)) return object_query(iface, iid, out);
    *out = &from_object(iface)->iterable;
    object_addref(iface);
    return S_OK;
}

static const struct
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *get_at)(IInspectable *, UINT32, IInspectable **);
    HRESULT (WINAPI *size)(IInspectable *, UINT32 *);
    HRESULT (WINAPI *index_of)(IInspectable *, IInspectable *, UINT32 *, boolean *);
    HRESULT (WINAPI *get_many)(IInspectable *, UINT32, UINT32, IInspectable **, UINT32 *);
} qualifier_view_vtbl =
{
    {qualifier_view_query, object_addref, qualifier_collection_release, object_iids, object_name, object_trust},
    qualifier_view_get_at, qualifier_view_size, qualifier_view_index_of, qualifier_view_get_many,
};

static HRESULT create_qualifier_view(struct resource_object *candidate, IInspectable **out)
{
    struct qualifier_collection *view;
    struct qualifier *qualifier;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(view = calloc(1, sizeof(*view)))) return E_OUTOFMEMORY;
    view->object.iface.lpVtbl = &qualifier_view_vtbl.inspectable;
    view->object.iterable.lpVtbl = &qualifier_iterable_vtbl.inspectable;
    view->object.ref = 1;
    view->object.iid = &qualifier_view_iid;
    view->object.name = L"Windows.ApplicationModel.Resources.Core.ResourceQualifierVectorView";

    if (candidate->language)
    {
        if (!(qualifier = calloc(1, sizeof(*qualifier))))
        {
            free(view);
            return E_OUTOFMEMORY;
        }
        qualifier->object.iface.lpVtbl = &qualifier_vtbl.inspectable;
        qualifier->object.ref = 1;
        qualifier->object.iid = &qualifier_iid;
        qualifier->object.name = L"Windows.ApplicationModel.Resources.Core.ResourceQualifier";
        qualifier->is_default = candidate->language_fallback != 0;
        qualifier->is_match = candidate->language_matches;
        qualifier->score = qualifier->is_match ? 1.0 : 0.0;
        if (FAILED(hr = WindowsDuplicateString(candidate->language, &qualifier->object.value)))
        {
            free(qualifier);
            free(view);
            return hr;
        }
        view->item = &qualifier->object.iface;
    }
    *out = &view->object.iface;
    return S_OK;
}
