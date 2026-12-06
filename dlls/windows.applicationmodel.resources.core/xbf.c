/* Reading primitive values from XBF v2 resource dictionaries.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 *
 * XBF structure informed by XbfTools, Copyright chausner, Apache-2.0:
 * https://github.com/chausner/XbfTools
 */
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "roapi.h"
#define COBJMACROS
#define WIDL_using_Windows_Foundation_Metadata
#include "windows.foundation.metadata.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(resource);

/* Known XBF type indices for the API-contract conditional predicates. */
HRESULT WINAPI __wine_xbf_contract_predicate(UINT16 type, const WCHAR *argument, BOOL *result)
{
    static const WCHAR class_name[] = L"Windows.Foundation.Metadata.ApiInformation";
    static const GUID statics_iid = {0x997439fe,0xf681,0x4a11,{0xb4,0x16,0xc1,0x3a,0x47,0xe8,0xba,0x36}};
    IApiInformationStatics *statics = NULL;
    HSTRING classid = NULL, contract = NULL;
    const WCHAR *comma, *cursor;
    WCHAR *end;
    unsigned long major, minor = 0;
    BOOL has_minor = FALSE;
    boolean present;
    HRESULT hr;
    if (type != 0x8369 && type != 0x836a) return E_NOTIMPL;
    if (!argument || !(comma = wcschr(argument, L',')) || comma == argument) return E_INVALIDARG;
    cursor = comma + 1; major = wcstoul(cursor, &end, 10);
    if (end == cursor || major > 65535) return E_INVALIDARG;
    if (*end == ',') { has_minor = TRUE; cursor = end + 1; minor = wcstoul(cursor, &end, 10); if (end == cursor || minor > 65535) return E_INVALIDARG; }
    if (*end) return E_INVALIDARG;
    if (FAILED(hr = WindowsCreateString(class_name, ARRAY_SIZE(class_name)-1, &classid))) return hr;
    if (SUCCEEDED(hr = WindowsCreateString(argument, comma - argument, &contract)))
        hr = RoGetActivationFactory(classid, &statics_iid, (void **)&statics);
    if (SUCCEEDED(hr)) hr = has_minor ? IApiInformationStatics_IsApiContractPresentByMajorAndMinor(statics, contract, major, minor, &present) :
            IApiInformationStatics_IsApiContractPresentByMajor(statics, contract, major, &present);
    if (SUCCEEDED(hr)) *result = type == 0x836a ? present : !present;
    if (statics) IApiInformationStatics_Release(statics);
    WindowsDeleteString(contract); WindowsDeleteString(classid);
    return hr;
}

struct xbf_cursor { const BYTE *data; SIZE_T length, pos; };
/* XBF framework property index for ResourceDictionary.ThemeDictionaries. */
#define XBF_THEME_DICTIONARIES_PROPERTY 0x82b1
#define XBF_MERGED_DICTIONARIES_PROPERTY 0x82af
static BOOL xbf_skip(struct xbf_cursor *c, SIZE_T size)
{ if (c->pos > c->length || size > c->length - c->pos) return FALSE; c->pos += size; return TRUE; }
static BOOL xbf_u8(struct xbf_cursor *c, BYTE *out)
{ if (!xbf_skip(c, 1)) return FALSE; *out = c->data[c->pos - 1]; return TRUE; }
static BOOL xbf_u16(struct xbf_cursor *c, UINT16 *out)
{ BYTE lo, hi; if (!xbf_u8(c, &lo) || !xbf_u8(c, &hi)) return FALSE; *out = lo | (hi << 8); return TRUE; }
static BOOL xbf_u32(struct xbf_cursor *c, UINT32 *out)
{ UINT16 lo, hi; if (!xbf_u16(c, &lo) || !xbf_u16(c, &hi)) return FALSE; *out = lo | ((UINT32)hi << 16); return TRUE; }
static BOOL xbf_varint(struct xbf_cursor *c, UINT32 *out)
{
    BYTE b;
    unsigned int shift;
    *out = 0;
    for (shift = 0; shift < 35; shift += 7)
    {
        if (!xbf_u8(c, &b) || (shift == 28 && (b & 0xf0))) return FALSE;
        *out |= (UINT32)(b & 0x7f) << shift;
        if (!(b & 0x80)) return TRUE;
    }
    return FALSE;
}
static BOOL xbf_string_index(struct xbf_cursor *c, const WCHAR *key, UINT32 *index, UINT32 *count)
{
    UINT32 length, i;
    SIZE_T key_length = wcslen(key);
    if (!xbf_u32(c, count) || *count > 65535) return FALSE;
    *index = ~0u;
    for (i = 0; i < *count; i++)
    {
        SIZE_T start;
        if (!xbf_u32(c, &length) || length > c->length / 2) return FALSE;
        start = c->pos;
        if (!xbf_skip(c, (SIZE_T)length * 2 + 2)) return FALSE;
        if (length == key_length && !memcmp(c->data + start, key, (SIZE_T)length * 2)) *index = i;
    }
    return TRUE;
}
static BOOL xbf_string_at(struct xbf_cursor *c, UINT32 index, WCHAR **out)
{
    UINT32 count, length, i;
    *out = NULL;
    if (!xbf_u32(c, &count) || index >= count || count > 65535) return FALSE;
    for (i = 0; i < count; ++i)
    {
        if (!xbf_u32(c, &length) || length > (c->length - c->pos) / 2 ||
            (SIZE_T)length * 2 + 2 > c->length - c->pos) return FALSE;
        if (i == index)
        {
            if (!(*out = CoTaskMemAlloc(((SIZE_T)length + 1) * sizeof(**out)))) return FALSE;
            memcpy(*out, c->data + c->pos, (SIZE_T)length * 2);
            (*out)[length] = 0;
            return TRUE;
        }
        if (!xbf_skip(c, (SIZE_T)length * 2 + 2)) return FALSE;
    }
    return FALSE;
}
static BOOL xbf_skip_value(struct xbf_cursor *c)
{
    BYTE type;
    UINT32 length;
    if (!xbf_u8(c, &type)) return FALSE;
    switch (type)
    {
        case 1: case 2: case 10: return TRUE;
        case 3: case 4: case 8: return xbf_skip(c, 4);
        case 5: return xbf_skip(c, 2);
        case 6: return xbf_skip(c, 16);
        case 7: return xbf_skip(c, 8);
        case 9: return xbf_u32(c, &length) && length <= c->length / 2 && xbf_skip(c, (SIZE_T)length * 2);
        case 11: return xbf_skip(c, 6);
        default: return FALSE;
    }
}
static BOOL xbf_skip_pairs(struct xbf_cursor *c, UINT32 count, BOOL extended)
{
    UINT32 i, ignored;
    for (i = 0; i < count; i++)
    {
        if (!xbf_skip(c, 2)) return FALSE;
        if (extended && (!xbf_varint(c, &ignored) || !xbf_varint(c, &ignored) || !xbf_varint(c, &ignored))) return FALSE;
    }
    return TRUE;
}
static BOOL xbf_skip_deferred_dictionary(struct xbf_cursor *c, UINT32 sections)
{
    UINT32 section, kind, count, i, ignored;
    UINT16 reserved;
    if (!xbf_varint(c, &section) || section >= sections || !xbf_u16(c, &reserved) || reserved ||
        !xbf_varint(c, &kind) || (kind != 7 && kind != 10 && kind != 371) ||
        !xbf_varint(c, &count) || count > 65535) return FALSE;
    for (i = 0; i < count; ++i) if (!xbf_skip(c, 2) || !xbf_varint(c, &ignored)) return FALSE;
    if (!xbf_varint(c, &count) || count > 65535 || !xbf_skip_pairs(c, count, FALSE) ||
        !xbf_varint(c, &count) || count > 65535) return FALSE;
    for (i = 0; i < count; ++i) if (!xbf_skip(c, 2) || !xbf_varint(c, &ignored)) return FALSE;
    if (kind == 10)
    {
        UINT32 map, tokens;
        for (map = 0; map < 2; ++map)
        {
            if (!xbf_varint(c, &count) || count > 65535) return FALSE;
            for (i = 0; i < count; ++i)
            {
                if (!xbf_skip(c, 2) || !xbf_varint(c, &tokens) || tokens > 65535) return FALSE;
                while (tokens--) if (!xbf_varint(c, &ignored)) return FALSE;
            }
        }
        if (!xbf_varint(c, &count) || count > 65535) return FALSE;
        for (i = 0; i < count; ++i)
        {
            if (!xbf_varint(c, &ignored) || !xbf_varint(c, &tokens) || tokens > 65535 || !xbf_skip(c, (SIZE_T)tokens * 4)) return FALSE;
        }
    }
    else
    {
        if (kind == 371 && (!xbf_varint(c, &ignored) || ignored)) return FALSE;
        if (!xbf_varint(c, &count) || count > 65535 || !xbf_skip_pairs(c, count, FALSE)) return FALSE;
    }
    return TRUE;
}

/* Enumerate the direct children of a root resource dictionary's merged
 * collection. A scope offset is returned for an inline dictionary body. */
HRESULT WINAPI __wine_xbf_get_merged_entry(const BYTE *data, UINT32 size, UINT32 ordinal, UINT16 *type, UINT32 *scope)
{
    struct xbf_cursor file = {data, size, 0}, root;
    UINT32 metadata, version, sections, start, end, length, seen = 0, depth = 0, objects = 0, merged_parent = 0;
    UINT16 property, value;
    BYTE op;
    SIZE_T base;
    BOOL merged = FALSE;
    if (!data || !type || !scope || size < 84 || memcmp(data, "XBF\0", 4)) return E_INVALIDARG;
    *type = 0; *scope = 0;
    file.pos = 4;
    if (!xbf_u32(&file, &metadata) || !xbf_skip(&file, 4) || !xbf_u32(&file, &version) || version != 2 || metadata > size - 12) return E_FAIL;
    file.pos = 12 + (SIZE_T)metadata;
    if (!xbf_u32(&file, &sections) || !sections || sections > 4096 || !xbf_u32(&file, &start) || !xbf_u32(&file, &end)) return E_FAIL;
    base = 12 + (SIZE_T)metadata;
    if (size - base < 4 || sections > (size - base - 4) / 8) return E_FAIL;
    base += 4 + sections * 8;
    if (start > end || end > size - base) return E_FAIL;
    root.data = data + base + start; root.length = end - start; root.pos = 0;
    while (root.pos < root.length)
    {
        if (!xbf_u8(&root, &op)) return E_FAIL;
        switch (op)
        {
        case 0x03: case 0x12:
            if (!xbf_skip(&root, 2) || !xbf_u32(&root, &length) || length > root.length / 2 || !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
            break;
        case 0x0b:
            if (!xbf_u32(&root, &length) || length > root.length / 2 || !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
            break;
        case 0x13:
            if (!xbf_u16(&root, &property)) return E_FAIL;
            if (!depth && property == XBF_MERGED_DICTIONARIES_PROPERTY) { merged = TRUE; merged_parent = objects; }
            ++depth;
            break;
        case 0x02:
            if (!depth) return E_FAIL;
            if (merged && depth == 1) return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
            --depth;
            break;
        case 0x14: case 0x17:
            if (!xbf_u16(&root, &value)) return E_FAIL;
            if (merged && depth == 1 && objects == merged_parent && seen++ == ordinal)
            {
                *type = value;
                if (op == 0x14) *scope = (UINT32)(base + start + root.pos);
                return S_OK;
            }
            ++objects;
            break;
        case 0x07:
            if (!xbf_skip(&root, 2) || !objects) return E_FAIL;
            --objects;
            break;
        case 0x08: case 0x09:
            if (!objects) return E_FAIL;
            --objects;
            break;
        case 0x21: break;
        case 0x0a:
            if (!xbf_skip_value(&root) || !objects) return E_NOTIMPL;
            --objects;
            break;
        case 0x0f: if (!xbf_skip_deferred_dictionary(&root, sections)) return E_NOTIMPL; break;
        default: return E_NOTIMPL;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

/* Read the root type and optional generated-code connection ID.  The caller
 * must still interpret the rest of the node stream before considering a
 * component loaded. */
HRESULT WINAPI __wine_xbf_root_connection(const BYTE *data, UINT32 size, UINT16 *type, INT32 *connection)
{
    struct xbf_cursor file = {data, size, 0}, root;
    UINT32 metadata_size, version, sections, start, end, length, id;
    SIZE_T base;
    UINT16 ignored;
    BYTE op, value_type;
    if (!data || !type || !connection || size < 84 || memcmp(data, "XBF\0", 4)) return E_INVALIDARG;
    *type = 0; *connection = -1;
    file.pos = 4;
    if (!xbf_u32(&file, &metadata_size) || !xbf_skip(&file, 4) || !xbf_u32(&file, &version) || version != 2 ||
        metadata_size > size - 12) return E_FAIL;
    file.pos = 12 + (SIZE_T)metadata_size;
    if (!xbf_u32(&file, &sections) || !sections || sections > 4096 || !xbf_u32(&file, &start) ||
        !xbf_u32(&file, &end)) return E_FAIL;
    base = 12 + (SIZE_T)metadata_size;
    if (size - base < 4 || sections > (size - base - 4) / 8) return E_FAIL;
    base += 4 + sections * 8;
    if (start > end || end > size - base) return E_FAIL;
    root.data = data + base + start; root.length = end - start; root.pos = 0;
    while (root.pos < root.length)
    {
        if (!xbf_u8(&root, &op)) return E_FAIL;
        if (op == 0x03 || op == 0x12)
        {
            if (!xbf_u16(&root, &ignored) || !xbf_u32(&root, &length) || length > root.length / 2 ||
                !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
        }
        else if (op == 0x0b)
        {
            if (!xbf_u32(&root, &length) || length > root.length / 2 || !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
        }
        else if (op == 0x17)
        {
            if (!xbf_u16(&root, type)) return E_FAIL;
            if (root.pos == root.length || root.data[root.pos] != 0x0c) return S_OK;
            if (!xbf_u8(&root, &op) || !xbf_u8(&root, &value_type) || value_type != 4 || !xbf_u32(&root, &id) || id > INT_MAX) return E_FAIL;
            *connection = id;
            return S_OK;
        }
        else return E_NOTIMPL;
    }
    return E_FAIL;
}

static HRESULT find_resource(const BYTE *data, UINT32 size, const WCHAR *theme, const WCHAR *key, UINT32 *out_offset, UINT32 *out_end,
                             UINT32 theme_ordinal, WCHAR **theme_name, UINT32 scope_offset, BOOL distinguish_merged)
{
    struct xbf_cursor file = {data, size, 0}, root, table;
    UINT32 metadata_size, version, strings_off, high, string_index, string_count, theme_index = ~0u, ignored_count;
    UINT32 sections, start, end, i, section, kind, count, offset, match, ignored, length, collection_depth = 0;
    UINT32 pending_offset = 0, pending_end = 0, themes_seen = 0;
    UINT16 collection_properties[64];
    SIZE_T base;
    UINT16 reserved, string_id;
    BYTE op;
    BOOL nested_match = FALSE;
    if (!data || (!key && !theme_name) || !out_offset || !out_end || size < 84 || memcmp(data, "XBF\0", 4)) return E_INVALIDARG;
    *out_offset = *out_end = 0;
    file.pos = 4;
    if (!xbf_u32(&file, &metadata_size) || !xbf_skip(&file, 4) || !xbf_u32(&file, &version) || version != 2 ||
        !xbf_skip(&file, 4) || !xbf_u32(&file, &strings_off) || !xbf_u32(&file, &high) || high) return E_NOTIMPL;
    if (metadata_size > size - 12 || strings_off > metadata_size) return E_FAIL;
    file.pos = 12 + (SIZE_T)strings_off;
    file.length = 12 + (SIZE_T)metadata_size;
    if (!xbf_string_index(&file, key ? key : L"", &string_index, &string_count)) return E_FAIL;
    if (key && string_index == ~0u) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (theme)
    {
        file.pos = 12 + (SIZE_T)strings_off;
        if (!xbf_string_index(&file, theme, &theme_index, &ignored_count)) return E_FAIL;
        if (theme_index == ~0u) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    table = file; table.length = size; table.pos = 12 + (SIZE_T)metadata_size;
    if (!xbf_u32(&table, &sections) || !sections || sections > 4096 || !xbf_u32(&table, &start) || !xbf_u32(&table, &end)) return E_FAIL;
    base = 12 + (SIZE_T)metadata_size;
    if (size - base < 4 || sections > (size - base - 4) / 8) return E_FAIL;
    base += 4 + sections * 8;
    if (start > end || end > size - base) return E_FAIL;
    root.data = data + base + start; root.length = end - start; root.pos = 0;
    if (scope_offset)
    {
        if (scope_offset < base + start || scope_offset >= base + end) return E_INVALIDARG;
        root.pos = scope_offset - base - start;
    }
    while (root.pos < root.length)
    {
        if (!xbf_u8(&root, &op)) return E_FAIL;
        switch (op)
        {
            case 0x03: case 0x12:
                if (!xbf_skip(&root, 2) || !xbf_u32(&root, &length) || length > root.length / 2 || !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
                break;
            case 0x0b:
                if (!xbf_u32(&root, &length) || length > root.length / 2 || !xbf_skip(&root, (SIZE_T)length * 2)) return E_FAIL;
                break;
            case 0x13:
                if (collection_depth == ARRAY_SIZE(collection_properties) || !xbf_u16(&root, &reserved)) return E_FAIL;
                collection_properties[collection_depth] = reserved;
                ++collection_depth;
                break;
            case 0x14:
                if (!xbf_skip(&root, 2)) return E_FAIL;
                if (theme && collection_depth == 1 && collection_properties[0] == XBF_THEME_DICTIONARIES_PROPERTY) pending_offset = pending_end = 0;
                break;
            case 0x07: case 0x17:
                if (!xbf_skip(&root, 2)) return E_FAIL;
                break;
            case 0x02:
                if (!collection_depth) return E_FAIL;
                --collection_depth;
                break;
            case 0x08: case 0x09:
                if (scope_offset && !collection_depth) goto end_of_scope;
                break;
            case 0x21: break;
            case 0x0a:
                if ((theme || theme_name) && collection_depth == 1 && collection_properties[0] == XBF_THEME_DICTIONARIES_PROPERTY)
                {
                    BYTE key_type;
                    if (!xbf_u8(&root, &key_type) || key_type != 5 || !xbf_u16(&root, &string_id) || string_id >= string_count) return E_NOTIMPL;
                    if (theme_name && themes_seen++ == theme_ordinal)
                    {
                        file.pos = 12 + (SIZE_T)strings_off;
                        return xbf_string_at(&file, string_id, theme_name) ? S_OK : E_FAIL;
                    }
                    if (string_id == theme_index)
                    {
                        if (!pending_end) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
                        *out_offset = pending_offset; *out_end = pending_end;
                        return S_OK;
                    }
                    pending_offset = pending_end = 0;
                }
                else if (!xbf_skip_value(&root)) return E_NOTIMPL;
                break;
            case 0x0f:
                if (!xbf_varint(&root, &section) || section >= sections || !xbf_u16(&root, &reserved) || reserved ||
                    !xbf_varint(&root, &kind) || (kind != 7 && kind != 10 && kind != 371) || !xbf_varint(&root, &count) || count > 65535) return E_NOTIMPL;
                match = ~0u;
                for (i = 0; i < count; i++)
                {
                    if (!xbf_u16(&root, &string_id) || string_id >= string_count || !xbf_varint(&root, &offset)) return E_FAIL;
                    if (string_id == string_index) match = offset;
                }
                if (!xbf_varint(&root, &count) || count > 65535 || !xbf_skip_pairs(&root, count, FALSE) ||
                    !xbf_varint(&root, &count) || count > 65535) return E_FAIL;
                for (i = 0; i < count; i++)
                {
                    if (!xbf_u16(&root, &string_id) || string_id >= string_count || !xbf_varint(&root, &offset)) return E_FAIL;
                    /* Implicit style keys are stored as full type-name strings. */
                    if (string_id == string_index && match == ~0u) match = offset;
                }
                if (kind == 10)
                {
                    UINT32 map, j, tokens, token;
                    UINT32 candidates[128], candidate_count = 0;
                    BOOL candidate_match[128] = {0}, candidate_seen[128] = {0};
                    for (map = 0; map < 2; ++map)
                    {
                        if (!xbf_varint(&root, &count) || count > 65535) return E_FAIL;
                        for (j = 0; j < count; ++j)
                        {
                            if (!xbf_u16(&root, &string_id) || !xbf_varint(&root, &tokens) || tokens > 4096) return E_FAIL;
                            while (tokens--)
                            {
                                if (!xbf_varint(&root, &token)) return E_FAIL;
                                if (!map && string_id == string_index)
                                {
                                    if (candidate_count == ARRAY_SIZE(candidates)) return E_NOTIMPL;
                                    candidates[candidate_count++] = token;
                                }
                            }
                        }
                    }
                    if (!xbf_varint(&root, &count) || count > 65535) return E_FAIL;
                    for (i = 0; i < count; i++)
                    {
                        UINT32 token, predicates, j;
                        UINT16 predicate, argument;
                        if (!xbf_varint(&root, &token) || !xbf_varint(&root, &predicates) || predicates > 128) return E_FAIL;
                        for (j = 0; j < predicates; ++j)
                        {
                            WCHAR *argument_text = NULL;
                            struct xbf_cursor strings = file;
                            UINT32 candidate;
                            BOOL predicate_match = FALSE;
                            HRESULT predicate_hr;
                            if (!xbf_u16(&root, &predicate) || !xbf_u16(&root, &argument)) return E_FAIL;
                            for (candidate = 0; candidate < candidate_count && candidates[candidate] != token; ++candidate) ;
                            if (candidate == candidate_count) continue;
                            strings.pos = 12 + (SIZE_T)strings_off;
                            if (!xbf_string_at(&strings, argument, &argument_text)) return E_FAIL;
                            predicate_hr = __wine_xbf_contract_predicate(predicate, argument_text, &predicate_match);
                            CoTaskMemFree(argument_text);
                            if (FAILED(predicate_hr)) return predicate_hr;
                            if (!candidate_seen[candidate]) candidate_match[candidate] = TRUE;
                            candidate_seen[candidate] = TRUE;
                            candidate_match[candidate] &= predicate_match;
                        }
                    }
                    for (i = 0; i < candidate_count; ++i)
                    {
                        if (!candidate_seen[i]) return E_NOTIMPL;
                        if (!candidate_match[i]) continue;
                        if (match != ~0u) return E_FAIL;
                        match = candidates[i];
                    }
                }
                else
                {
                    if (kind == 371 && (!xbf_varint(&root, &ignored) || ignored)) return E_NOTIMPL;
                    if (!xbf_varint(&root, &count) || count > 65535 || !xbf_skip_pairs(&root, count, FALSE)) return E_FAIL;
                }
                if (match == ~0u) break;
                TRACE("resource %s match %u scope %u depth %u theme %s\n", debugstr_w(key), match, scope_offset, collection_depth, debugstr_w(theme));
                if (theme_name) break;
                if (theme && (collection_depth != 1 || collection_properties[0] != XBF_THEME_DICTIONARIES_PROPERTY)) break;
                /* Merged and theme dictionaries need their own lookup rules.
                 * Do not select the first theme as an application resource. */
                if (!theme && collection_depth) { nested_match = TRUE; break; }
                table.pos = 12 + (SIZE_T)metadata_size + 4 + (SIZE_T)section * 8;
                if (!xbf_u32(&table, &start) || !xbf_u32(&table, &end) || start > end || end > size - base || match >= end - start) return E_FAIL;
                if (theme) { pending_offset = (UINT32)(base + start + match); pending_end = (UINT32)(base + end); break; }
                *out_offset = (UINT32)(base + start + match);
                *out_end = (UINT32)(base + end);
                return S_OK;
            default: return E_NOTIMPL;
        }
    }
end_of_scope:
    if (theme_name) return HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
    return nested_match && !distinguish_merged ? E_NOTIMPL : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
HRESULT WINAPI __wine_xbf_find_resource(const BYTE *data, UINT32 size, const WCHAR *key, UINT32 *out_offset, UINT32 *out_end)
{ return find_resource(data, size, NULL, key, out_offset, out_end, 0, NULL, 0, FALSE); }
HRESULT WINAPI __wine_xbf_find_application_resource(const BYTE *data, UINT32 size, const WCHAR *key, UINT32 *out_offset, UINT32 *out_end)
{ return find_resource(data, size, NULL, key, out_offset, out_end, 0, NULL, 0, TRUE); }
HRESULT WINAPI __wine_xbf_find_theme_resource(const BYTE *data, UINT32 size, const WCHAR *theme, const WCHAR *key, UINT32 *out_offset, UINT32 *out_end)
{ if (!theme || !key) return E_INVALIDARG; return find_resource(data, size, theme, key, out_offset, out_end, 0, NULL, 0, FALSE); }
HRESULT WINAPI __wine_xbf_get_theme_name(const BYTE *data, UINT32 size, UINT32 ordinal, WCHAR **out)
{
    UINT32 offset, end;
    if (!out) return E_POINTER;
    *out = NULL;
    return find_resource(data, size, NULL, NULL, &offset, &end, ordinal, out, 0, FALSE);
}
HRESULT WINAPI __wine_xbf_find_scoped_resource(const BYTE *data, UINT32 size, UINT32 scope_offset,
                                               const WCHAR *theme, const WCHAR *key, UINT32 *offset, UINT32 *end)
{ if (!scope_offset || !key) return E_INVALIDARG; return find_resource(data, size, theme, key, offset, end, 0, NULL, scope_offset, FALSE); }
HRESULT WINAPI __wine_xbf_get_scoped_theme_name(const BYTE *data, UINT32 size, UINT32 scope_offset, UINT32 ordinal, WCHAR **out)
{
    UINT32 offset, end;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!scope_offset) return E_INVALIDARG;
    return find_resource(data, size, NULL, NULL, &offset, &end, ordinal, out, scope_offset, FALSE);
}
HRESULT WINAPI __wine_xbf_lookup_double(const BYTE *data, UINT32 size, const WCHAR *key, double *out)
{
    struct xbf_cursor node;
    UINT32 offset, end;
    UINT16 type;
    BYTE op, value_type, end_op;
    float value;
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    if (FAILED(hr = __wine_xbf_find_resource(data, size, key, &offset, &end))) return hr;
    node.data = data; node.length = end; node.pos = offset;
    if (!xbf_u8(&node, &op) || op != 0x15 || !xbf_u16(&node, &type) || type != 0x8034 ||
        !xbf_u8(&node, &value_type) || value_type != 3 || !xbf_skip(&node, 4)) return E_NOTIMPL;
    memcpy(&value, node.data + node.pos - 4, sizeof(value));
    if (!xbf_u8(&node, &end_op) || end_op != 0x21) return E_NOTIMPL;
    *out = value;
    return S_OK;
}
