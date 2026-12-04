/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static HSTRING string(const WCHAR *text)
{
    HSTRING result = NULL;
    WindowsCreateString(text, lstrlenW(text), &result);
    return result;
}

int main(void)
{
    IMap_HSTRING_HSTRING *map;
    IMapView_HSTRING_HSTRING *view;
    IMapView_HSTRING_HSTRING *left, *right;
    IIterable_IKeyValuePair_HSTRING_HSTRING *iterable;
    IIterator_IKeyValuePair_HSTRING_HSTRING *iterator;
    IKeyValuePair_HSTRING_HSTRING *pair;
    HSTRING key = string(L"Target"), value = string(L"one"), replacement = string(L"two"), result;
    boolean replaced, found;
    UINT32 size;
    int ret = 0;

    if (FAILED(web_auth_create_string_map(&map))) return 1;
    if (IMap_HSTRING_HSTRING_Lookup(map, key, &result) != E_BOUNDS) ret = 2;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced)) || replaced) ret = 3;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, replacement, &replaced)) || !replaced) ret = 4;
    if (FAILED(IMap_HSTRING_HSTRING_get_Size(map, &size)) || size != 1) ret = 5;
    if (FAILED(IMap_HSTRING_HSTRING_GetView(map, &view))) ret = 14;
    else
    {
        if (FAILED(IMapView_HSTRING_HSTRING_Lookup(view, key, &result))) ret = 15;
        else WindowsDeleteString(result);
        IMapView_HSTRING_HSTRING_Release(view);
    }
    if (FAILED(IMap_HSTRING_HSTRING_HasKey(map, key, &found)) || !found) ret = 6;
    if (FAILED(IMap_HSTRING_HSTRING_QueryInterface(map, &IID_IIterable_IKeyValuePair_HSTRING_HSTRING, (void **)&iterable))) ret = 16;
    else
    {
        if (FAILED(IIterable_IKeyValuePair_HSTRING_HSTRING_First(iterable, &iterator))) ret = 17;
        else
        {
            if (FAILED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current(iterator, &pair))) ret = 18;
            else
            {
                INT32 order;
                if (FAILED(IKeyValuePair_HSTRING_HSTRING_get_Key(pair, &result))) ret = 19;
                else { if (FAILED(WindowsCompareStringOrdinal(result, key, &order)) || order) ret = 20; WindowsDeleteString(result); }
                IKeyValuePair_HSTRING_HSTRING_Release(pair);
            }
            if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 21;
            if (IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent(iterator, &found) != E_CHANGED_STATE) ret = 22;
            IIterator_IKeyValuePair_HSTRING_HSTRING_Release(iterator);
        }
        IIterable_IKeyValuePair_HSTRING_HSTRING_Release(iterable);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, replacement, &replaced))) ret = 23;
    }
    if (FAILED(IMap_HSTRING_HSTRING_Lookup(map, key, &result))) ret = 7;
    else
    {
        INT32 order;
        if (FAILED(WindowsCompareStringOrdinal(result, replacement, &order)) || order) ret = 8;
        WindowsDeleteString(result);
    }
    if (FAILED(IMap_HSTRING_HSTRING_Remove(map, key))) ret = 9;
    if (IMap_HSTRING_HSTRING_Remove(map, key) != E_BOUNDS) ret = 10;
    if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 11;
    {
        HSTRING other = string(L"Policy");
        UINT32 left_size, right_size;
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, other, value, &replaced)) ||
            FAILED(IMap_HSTRING_HSTRING_GetView(map, &view))) ret = 24;
        else
        {
            if (FAILED(IMapView_HSTRING_HSTRING_Split(view, &left, &right)) || !left || !right) ret = 25;
            else
            {
                if (FAILED(IMapView_HSTRING_HSTRING_get_Size(left, &left_size)) ||
                    FAILED(IMapView_HSTRING_HSTRING_get_Size(right, &right_size)) || left_size != 1 || right_size != 1) ret = 26;
                IMapView_HSTRING_HSTRING_Release(left); IMapView_HSTRING_HSTRING_Release(right);
            }
            IMapView_HSTRING_HSTRING_Release(view);
        }
        WindowsDeleteString(other);
    }
    if (FAILED(IMap_HSTRING_HSTRING_Clear(map))) ret = 12;
    if (FAILED(IMap_HSTRING_HSTRING_get_Size(map, &size)) || size) ret = 13;
    IMap_HSTRING_HSTRING_Release(map);
    WindowsDeleteString(key); WindowsDeleteString(value); WindowsDeleteString(replacement);
    return ret;
}
