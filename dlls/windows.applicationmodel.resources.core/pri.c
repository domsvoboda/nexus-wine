/* Read qualified embedded resources from prepared package resource indexes.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#define COBJMACROS
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winerror.h"
#include "appmodel.h"
#include "d3d11.h"
#include "objbase.h"
#include "winstring.h"
#include "wine/debug.h"
#include "resource-language.h"
WINE_DEFAULT_DEBUG_CHANNEL(resource);

struct pri_view { const BYTE *data; SIZE_T size; };

static BOOL range(struct pri_view v, SIZE_T offset, SIZE_T size)
{ return offset <= v.size && size <= v.size - offset; }
static BOOL get16(struct pri_view v, SIZE_T offset, UINT16 *out)
{ if (!range(v, offset, 2)) return FALSE; *out = v.data[offset] | (v.data[offset+1] << 8); return TRUE; }
static BOOL get32(struct pri_view v, SIZE_T offset, UINT32 *out)
{
    UINT16 lo, hi;
    if (!get16(v, offset, &lo) || !get16(v, offset + 2, &hi)) return FALSE;
    *out = lo | ((UINT32)hi << 16); return TRUE;
}
static BOOL section(struct pri_view file, UINT16 index, struct pri_view *out)
{
    UINT16 count;
    UINT32 toc, data, offset, length;
    SIZE_T entry;
    if (!get16(file, 24, &count) || index >= count || !get32(file, 16, &toc) || !get32(file, 20, &data)) return FALSE;
    if (!range(file, toc, (SIZE_T)index * 32)) return FALSE;
    entry = (SIZE_T)toc + (SIZE_T)index * 32;
    if (!get32(file, entry + 24, &offset) || !get32(file, entry + 28, &length) ||
        length < 40 || !range(file, data, offset) || !range(file, (SIZE_T)data + offset, length)) return FALSE;
    out->data = file.data + data + offset + 32;
    out->size = length - 40;
    return TRUE;
}
typedef HRESULT (*schema_visitor)(const WCHAR *path, UINT16 item, void *context);

static HRESULT schema_walk(struct pri_view schema, BOOL subtree, schema_visitor visit, void *context)
{
    UINT16 versions, unique_len, name_len, parent, path_len, offset_lo, index;
    UINT32 scopes, items, unicode_len, ascii_len, offset;
    SIZE_T header, nodes, scope_table, unicode, ascii, node, pos, length, total;
    WCHAR path[32768], segment[32768];
    UINT i, j, depth;
    BYTE flags;
    BOOL extended;
    HRESULT hr;
    if (!get16(schema, 0, &versions) || versions != 1 || !get16(schema, 2, &unique_len) ||
        !get16(schema, 4, &name_len) || !range(schema, 8, 16)) return E_FAIL;
    extended = !memcmp(schema.data + 8, "[def_hnamesx]  ", 15);
    if (!get32(schema, 36, &scopes) || !get32(schema, 40, &items) ||
        scopes > 65535 || items > 65535) return E_FAIL;
    header = 44 + ((SIZE_T)unique_len + name_len) * 2 + 2;
    if (!get32(schema, header + 4, &offset) || offset != scopes + items ||
        !get32(schema, header + 16, &unicode_len)) return E_FAIL;
    ascii_len = 0;
    if (extended && !get32(schema, header + 24, &ascii_len)) return E_FAIL;
    nodes = header + (extended ? 28 : 24);
    total = (SIZE_T)scopes + items;
    if (total > 65535 || !range(schema, nodes, total * 12)) return E_FAIL;
    scope_table = nodes + total * 12;
    if (!range(schema, scope_table, (SIZE_T)scopes * 8 + (SIZE_T)items * 2)) return E_FAIL;
    unicode = scope_table + (SIZE_T)scopes * 8 + (SIZE_T)items * 2;
    if (unicode_len > schema.size / 2 || !range(schema, unicode, (SIZE_T)unicode_len * 2)) return E_FAIL;
    ascii = unicode + (SIZE_T)unicode_len * 2;
    if (!range(schema, ascii, ascii_len)) return E_FAIL;
    for (i = 0; i < total; i++)
    {
        node = nodes + (SIZE_T)i * 12;
        flags = schema.data[node + 7];
        if (!!(flags & 0x10) != !!subtree) continue;
        if (!get16(schema, node + 10, &index)) return E_FAIL;
        path[0] = 0; j = i;
        for (depth = 0; depth < 64; depth++)
        {
            node = nodes + (SIZE_T)j * 12;
            if (!get16(schema, node, &parent) || !get16(schema, node + 2, &path_len) ||
                !get16(schema, node + 8, &offset_lo)) return E_FAIL;
            if (!path_len) break;
            flags = schema.data[node + 7];
            offset = offset_lo | ((UINT32)(flags & 15) << 16);
            length = 0;
            if (flags & 0x20)
            {
                if (offset >= ascii_len) return E_FAIL;
                pos = ascii + offset;
                while (pos < ascii + ascii_len && schema.data[pos])
                {
                    if (length + 1 >= ARRAY_SIZE(segment)) return E_FAIL;
                    segment[length++] = schema.data[pos++];
                }
                if (pos == ascii + ascii_len) return E_FAIL;
            }
            else
            {
                UINT16 ch;
                if (offset >= unicode_len) return E_FAIL;
                pos = unicode + (SIZE_T)offset * 2;
                do
                {
                    if (!get16(schema, pos, &ch) || pos >= ascii) return E_FAIL;
                    pos += 2;
                    if (ch) { if (length + 1 >= ARRAY_SIZE(segment)) return E_FAIL; segment[length++] = ch; }
                } while (ch);
            }
            segment[length] = 0;
            if (length + wcslen(path) + 2 >= ARRAY_SIZE(path)) return E_FAIL;
            if (*path) { memmove(path + length + 1, path, (wcslen(path) + 1) * sizeof(WCHAR)); path[length] = '/'; }
            else path[length] = 0;
            memcpy(path, segment, length * sizeof(WCHAR));
            if (parent >= total) return E_FAIL;
            j = parent;
        }
        if (depth == 64) return E_FAIL;
        if ((hr = visit(path, index, context)) != S_OK) return hr;
    }
    return S_OK;
}

struct schema_lookup
{
    const WCHAR *requested;
    UINT16 *item;
};

static HRESULT schema_match(const WCHAR *path, UINT16 item, void *context)
{
    struct schema_lookup *lookup = context;
    if (wcsicmp(path, lookup->requested)) return S_OK;
    *lookup->item = item;
    return S_FALSE;
}

static BOOL schema_find(struct pri_view schema, const WCHAR *requested, UINT16 *item, BOOL subtree)
{
    struct schema_lookup lookup = {requested, item};
    while (*lookup.requested == '/' || *lookup.requested == '\\') lookup.requested++;
    return schema_walk(schema, subtree, schema_match, &lookup) == S_FALSE;
}

/* Query the runtime's actual D3D capability only when a PRI decision needs it.
 * A failed device query never claims support for a graphics qualifier. */
static unsigned int resource_graphics_level(void)
{
    HRESULT (WINAPI *create_device)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT,
                                   const D3D_FEATURE_LEVEL *, UINT, UINT, ID3D11Device **,
                                   D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
    ID3D11Device *device = NULL;
    D3D_FEATURE_LEVEL level;
    HMODULE module;
    HRESULT hr;
    if (!(module = LoadLibraryW(L"d3d11.dll"))) return 0;
    create_device = (void *)GetProcAddress(module, "D3D11CreateDevice");
    hr = create_device ? create_device(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0,
                                      D3D11_SDK_VERSION, &device, &level, NULL) : E_NOTIMPL;
    if (device) ID3D11Device_Release(device);
    FreeLibrary(module);
    if (FAILED(hr)) return 0;
    return level >= D3D_FEATURE_LEVEL_11_0 ? 11 : level >= D3D_FEATURE_LEVEL_10_0 ? 10 : 9;
}

/* Select the best supported qualifier set. Unknown qualifiers are not silently
 * treated as matches; their declared fallback score is used instead. */
static BOOL select_decision(struct pri_view decisions, UINT16 decision, UINT16 *selected, unsigned int *selected_score, const WCHAR *language_override, struct selected_resource_language *resolved_language)
{
    UINT16 distinct, qualifiers, sets, count, indices, chars, first, alternatives, set, set_count;
    UINT16 set_first, qualifier, distinct_id, kind, fallback, priority, ch;
    UINT32 string_offset;
    SIZE_T set_table, qualifier_table, distinct_table, index_table, strings, pos;
    WCHAR default_language[LOCALE_NAME_MAX_LENGTH], value[128];
    struct selected_resource_language candidate_language;
    const WCHAR *language = language_override;
    unsigned int i, j, k, score, best = 0, graphics = ~0u, requested, scale = MulDiv(GetDpiForSystem(), 100, 96);
    WCHAR *end;
    BOOL have_best = FALSE;
    int target_size = GetSystemMetrics(SM_CXSMICON);
    HIGHCONTRASTW contrast = {.cbSize = sizeof(contrast)};
    BOOL high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    if (!get16(decisions, 0, &distinct) || !get16(decisions, 2, &qualifiers) ||
        !get16(decisions, 4, &sets) || !get16(decisions, 6, &count) ||
        !get16(decisions, 8, &indices) || !get16(decisions, 10, &chars) || decision >= count ||
        !get16(decisions, 12 + (SIZE_T)decision * 4, &first) ||
        !get16(decisions, 12 + (SIZE_T)decision * 4 + 2, &alternatives) || !alternatives ||
        first > indices || alternatives > indices - first)
        return FALSE;
    set_table = 12 + (SIZE_T)count * 4;
    qualifier_table = set_table + (SIZE_T)sets * 4;
    distinct_table = qualifier_table + (SIZE_T)qualifiers * 8;
    index_table = distinct_table + (SIZE_T)distinct * 12;
    strings = index_table + (SIZE_T)indices * 2;
    if (!range(decisions, strings, (SIZE_T)chars * 2)) return FALSE;
    if (!language)
    {
        if (!GetUserDefaultLocaleName(default_language, ARRAY_SIZE(default_language))) default_language[0] = 0;
        language = default_language;
    }
    for (i = 0; i < alternatives; ++i)
    {
        memset(&candidate_language, 0, sizeof(candidate_language));
        if (!get16(decisions, index_table + (SIZE_T)(first + i) * 2, &set) || set >= sets ||
            !get16(decisions, set_table + (SIZE_T)set * 4, &set_first) ||
            !get16(decisions, set_table + (SIZE_T)set * 4 + 2, &set_count) ||
            set_first > indices || set_count > indices - set_first) return FALSE;
        score = 1000;
        for (j = 0; j < set_count; ++j)
        {
            if (!get16(decisions, index_table + (SIZE_T)(set_first + j) * 2, &qualifier) || qualifier >= qualifiers ||
                !get16(decisions, qualifier_table + (SIZE_T)qualifier * 8, &distinct_id) || distinct_id >= distinct ||
                !get16(decisions, qualifier_table + (SIZE_T)qualifier * 8 + 2, &priority) ||
                !get16(decisions, qualifier_table + (SIZE_T)qualifier * 8 + 4, &fallback) ||
                !get16(decisions, distinct_table + (SIZE_T)distinct_id * 12 + 2, &kind) ||
                !get32(decisions, distinct_table + (SIZE_T)distinct_id * 12 + 8, &string_offset) || string_offset >= chars) return FALSE;
            pos = strings + (SIZE_T)string_offset * 2;
            for (k = 0; k + 1 < ARRAY_SIZE(value); ++k)
            {
                if (pos >= strings + (SIZE_T)chars * 2 || !get16(decisions, pos, &ch)) return FALSE;
                pos += 2;
                if (!(value[k] = ch)) break;
            }
            if (k + 1 == ARRAY_SIZE(value)) return FALSE;
            TRACE("candidate %u qualifier %u value %s fallback %u priority %u\n", i, kind, debugstr_w(value), fallback, priority);
            if (!kind)
            {
                const SIZE_T length = wcslen(value);
                const BOOL exact = !wcsicmp(value, language);
                const BOOL parent = !exact && length && !wcsnicmp(value, language, length) && language[length] == '-';

                lstrcpynW(candidate_language.name, value, ARRAY_SIZE(candidate_language.name));
                candidate_language.fallback = fallback;
                candidate_language.matches = exact || parent;
                if (candidate_language.matches)
                {
                    score += (exact ? 2000 : 1500) + priority;
                    continue;
                }
                if (!fallback) { score = 0; break; }
                score -= min(score - 1, 1000 - min(fallback, 1000));
            }
            else if (kind == 2)
            {
                requested = wcstoul(value, &end, 10);
                if (*end || requested < 50 || requested > 1000) { score = 0; break; }
                score += 1000 - min(abs((int)scale - (int)requested), 999) + priority;
            }
            else if (kind == 4)
            {
                requested = wcstoul(value, &end, 10);
                if (*end || requested < 1 || requested > 1024 || target_size <= 0) { score = 0; break; }
                score += 1024 - min(abs(target_size - (int)requested), 1023) + priority;
            }
            else if (kind == 8)
            {
                requested = !wcsicmp(value, L"DX9") ? 9 : !wcsicmp(value, L"DX10") ? 10 : !wcsicmp(value, L"DX11") ? 11 : 0;
                if (graphics == ~0u) graphics = resource_graphics_level();
                if (!requested || requested > graphics) { score = 0; break; }
                score += requested * 100 + priority;
            }
            else if (kind == 1 && !high_contrast && wcsicmp(value, L"standard")) { score = 0; break; }
            else if ((kind == 1 && !high_contrast && !wcsicmp(value, L"standard")) ||
                     (kind == 5 && !wcsicmp(value, L"LTR")) ||
                     (kind == 7 && !wcsicmp(value, L"UNPLATED")) ||
                     (kind == 10 && !wcsicmp(value, L"Desktop"))) score += 1000 + priority;
            else if (fallback) score -= min(score - 1, 1000 - min(fallback, 1000));
            else { score = 0; break; }
        }
        if (score && (!have_best || score > best))
        {
            *selected = i;
            best = score;
            have_best = TRUE;
            if (resolved_language) *resolved_language = candidate_language;
        }
    }
    TRACE("decision %u selected %u score %u\n", decision, have_best ? *selected : 0, best);
    if (have_best) *selected_score = best;
    return have_best;
}

static HRESULT read_map(struct pri_view file, struct pri_view map, const WCHAR *name,
                        BYTE **out, UINT32 *out_size, UINT32 *out_type, unsigned int *score, const WCHAR *language, struct selected_resource_language *resolved_language)
{
    struct pri_view schema, decisions, data;
    UINT16 env_len, schema_index, schema_ref, decision_index, types, dirs, groups;
    UINT16 first, group, count, start, decision, candidate;
    UINT16 data_index, section_index, string_count, blob_count, item, value_type, selected;
    UINT32 items, candidates, large, value_kind, offset, size, selected_candidate;
    SIZE_T types_off, dirs_off, groups_off, items_off, candidates_off, payload, pos;
    BYTE locator, type_index;
    unsigned int i;
    if (!get16(map, 0, &env_len) || !get16(map, 4, &schema_index) || !get16(map, 6, &schema_ref) ||
        !get16(map, 8, &decision_index) || !get16(map, 10, &types) || !get16(map, 12, &dirs) ||
        !get16(map, 14, &groups) || !get32(map, 16, &items) || !get32(map, 20, &candidates) ||
        !get32(map, 28, &large) || !section(file, schema_index, &schema) ||
        !section(file, decision_index, &decisions) || !schema_find(schema, name, &item, FALSE))
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    types_off = 32 + (SIZE_T)env_len + schema_ref;
    dirs_off = types_off + (SIZE_T)types * 8;
    groups_off = dirs_off + (SIZE_T)dirs * 4;
    items_off = groups_off + (SIZE_T)groups * 4;
    if (items > map.size / 4 || !range(map, types_off, (SIZE_T)types * 8) ||
        !range(map, dirs_off, (SIZE_T)dirs * 4) || !range(map, groups_off, (SIZE_T)groups * 4) ||
        !range(map, items_off, (SIZE_T)items * 4)) return E_FAIL;
    candidates_off = items_off + (SIZE_T)items * 4;
    if (!range(map, candidates_off, large)) return E_FAIL;
    candidates_off += large;
    if (candidates > map.size / 8 || !range(map, candidates_off, (SIZE_T)candidates * 8)) return E_FAIL;
    for (i = 0; i < dirs; i++)
    {
        if (!get16(map, dirs_off + i * 4, &first) || !get16(map, dirs_off + i * 4 + 2, &group)) return E_FAIL;
        if (group < groups)
        {
            if (!get16(map, groups_off + group * 4, &count) || !get16(map, groups_off + group * 4 + 2, &start)) return E_FAIL;
        }
        else { count = 1; start = group - groups; }
        if (item < first || (UINT32)item - first >= count) continue;
        pos = (SIZE_T)start + item - first;
        if (pos >= items || !get16(map, items_off + pos * 4, &decision) ||
            !get16(map, items_off + pos * 4 + 2, &candidate)) return E_FAIL;
        if (!select_decision(decisions, decision, &selected, score, language, resolved_language)) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        selected_candidate = (UINT32)candidate + selected;
        if (selected_candidate >= candidates) return E_FAIL;
        pos = candidates_off + (SIZE_T)selected_candidate * 8;
        locator = map.data[pos]; type_index = map.data[pos + 1];
        if (locator != 1 || type_index >= types || !get32(map, types_off + (SIZE_T)type_index * 8 + 4, &value_kind) ||
            !get16(map, pos + 2, &value_type) || value_type || !get16(map, pos + 4, &data_index) ||
            !get16(map, pos + 6, &section_index) || !section(file, section_index, &data) ||
            !get16(data, 4, &string_count) || !get16(data, 6, &blob_count)) return E_NOTIMPL;
        if (data_index < string_count)
        {
            UINT16 short_offset, short_size;
            if (!get16(data, 12 + (SIZE_T)data_index * 4, &short_offset) ||
                !get16(data, 12 + (SIZE_T)data_index * 4 + 2, &short_size)) return E_FAIL;
            offset = short_offset; size = short_size;
        }
        else
        {
            data_index -= string_count;
            if (data_index >= blob_count || !get32(data, 12 + (SIZE_T)string_count * 4 + (SIZE_T)data_index * 8, &offset) ||
                !get32(data, 12 + (SIZE_T)string_count * 4 + (SIZE_T)data_index * 8 + 4, &size)) return E_FAIL;
        }
        payload = 12 + (SIZE_T)string_count * 4 + (SIZE_T)blob_count * 8;
        if (!range(data, payload, offset) || !range(data, payload + offset, size)) return E_FAIL;
        if (!(*out = CoTaskMemAlloc(size))) return E_OUTOFMEMORY;
        memcpy(*out, data.data + payload + offset, size);
        *out_size = size; *out_type = value_kind;
        return S_OK;
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static WCHAR *resource_handle_path(HANDLE file)
{
    DWORD size = GetFinalPathNameByHandleW(file, NULL, 0, 0), got;
    WCHAR *path;
    if (!size || size > 32768 || !(path = malloc(size * sizeof(*path)))) return NULL;
    got = GetFinalPathNameByHandleW(file, path, size, 0);
    if (!got || got >= size) { free(path); return NULL; }
    return path;
}

/* A PRI may name build metadata that was not shipped. Check the selected
 * file's Windows path and existence. The backend also checks host-side file
 * ownership and symlinks before starting a prepared-layout consumer. */
static HRESULT validate_file_resource(const WCHAR *root, const BYTE *data, UINT32 size)
{
    HANDLE file = INVALID_HANDLE_VALUE, directory = INVALID_HANDLE_VALUE;
    WCHAR *path = NULL, *relative = NULL, *file_path = NULL, *root_path = NULL;
    BY_HANDLE_FILE_INFORMATION info;
    SIZE_T root_length = wcslen(root), length;
    int chars;
    HRESULT hr = E_INVALIDARG;
    DWORD error;
    if (!size || data[size - 1] || memchr(data, 0, size - 1) ||
        data[0] == '/' || data[0] == '\\' || strchr((const char *)data, ':') || strstr((const char *)data, "..")) return hr;
    chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, size, NULL, 0);
    if (chars < 2 || chars > 32768 || root_length + chars + 1 > 32768) return hr;
    if (!(relative = malloc(chars * sizeof(*relative))) || !(path = malloc((root_length + chars + 1) * sizeof(*path))))
    { hr = E_OUTOFMEMORY; goto done; }
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, size, relative, chars);
    wcscpy(path, root); wcscat(path, L"\\"); wcscat(path, relative);
    file = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        error = GetLastError();
        if (!error) error = ERROR_INVALID_DATA;
        hr = HRESULT_FROM_WIN32(error == ERROR_PATH_NOT_FOUND ? ERROR_FILE_NOT_FOUND : error);
        goto done;
    }
    if (!GetFileInformationByHandle(file, &info) || (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) goto done;
    directory = CreateFileW(root, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (directory == INVALID_HANDLE_VALUE || !(file_path = resource_handle_path(file)) || !(root_path = resource_handle_path(directory)))
    { hr = E_FAIL; goto done; }
    length = wcslen(root_path);
    if (!length || wcslen(file_path) <= length || _wcsnicmp(file_path, root_path, length) ||
        (root_path[length - 1] != '\\' && file_path[length] != '\\'))
    { hr = E_ACCESSDENIED; goto done; }
    hr = S_OK;
done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (directory != INVALID_HANDLE_VALUE) CloseHandle(directory);
    free(path); free(relative); free(file_path); free(root_path);
    return hr;
}

static HRESULT open_resource_index(const WCHAR *root, struct pri_view *view, UINT16 *count, BYTE **out)
{
    static const WCHAR suffix[] = L"\\resources.pri";
    WCHAR *path = NULL;
    HANDLE file = INVALID_HANDLE_VALUE;
    BYTE *bytes = NULL;
    DWORD size, read;
    HRESULT hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    *out = NULL;
    if (wcslen(root) > 32767) return E_INVALIDARG;
    if (!(path = malloc((wcslen(root) + ARRAY_SIZE(suffix)) * sizeof(*path)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(path, root); wcscat(path, suffix);
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE || (size = GetFileSize(file, NULL)) == INVALID_FILE_SIZE || size < 48 || size > 64 * 1024 * 1024) goto done;
    if (!(bytes = malloc(size))) { hr = E_OUTOFMEMORY; goto done; }
    if (!ReadFile(file, bytes, size, &read, NULL) || read != size) goto done;
    view->data = bytes;
    view->size = size;
    if (memcmp(bytes, "mrm_pri2", 8) || !get16(*view, 24, count))
    {
        hr = E_NOTIMPL;
        goto done;
    }
    *out = bytes;
    bytes = NULL;
    hr = S_OK;
done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    free(bytes);
    free(path);
    return hr;
}

static HRESULT next_resource_map(struct pri_view view, UINT16 count, UINT32 *index, struct pri_view *map)
{
    UINT32 toc;
    SIZE_T entry;

    if (!get32(view, 16, &toc)) return E_FAIL;
    while (*index < count)
    {
        entry = (SIZE_T)*index * 32;
        if (!range(view, toc, entry) || !range(view, toc + entry, 16)) return E_FAIL;
        if (!memcmp(view.data + toc + entry, "[mrm_res_map2_]", 15))
            return section(view, (*index)++, map) ? S_OK : E_FAIL;
        ++*index;
    }
    return S_FALSE;
}

static HRESULT resource_from_root(const WCHAR *root, const WCHAR *name, BYTE **out, UINT32 *out_size, UINT32 *out_type, unsigned int *score, BOOL subtree, const WCHAR *language, struct selected_resource_language *resolved_language)
{
    BYTE *bytes;
    struct pri_view view, map;
    UINT32 i = 0;
    UINT16 count;
    HRESULT hr;

    if (!root || !name || !out || !out_size || !out_type) return E_INVALIDARG;
    *out = NULL; *out_size = 0; *out_type = 0;
    if (FAILED(hr = open_resource_index(root, &view, &count, &bytes))) return hr;
    while ((hr = next_resource_map(view, count, &i, &map)) == S_OK)
    {
        if (subtree)
        {
            struct pri_view schema;
            UINT16 schema_index, item;
            if (!get16(map, 4, &schema_index) || !section(view, schema_index, &schema)) { hr = E_FAIL; break; }
            hr = schema_find(schema, name, &item, TRUE) ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            *score = 0;
        }
        else hr = read_map(view, map, name, out, out_size, out_type, score, language, resolved_language);
        if (SUCCEEDED(hr) && *out_type == 5)
        {
            hr = validate_file_resource(root, *out, *out_size);
            if (FAILED(hr)) { CoTaskMemFree(*out); *out = NULL; *out_size = 0; *out_type = 0; }
        }
        if (hr != HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) break;
    }
    free(bytes);
    return hr == S_FALSE ? HRESULT_FROM_WIN32(ERROR_NOT_FOUND) : hr;
}

HRESULT WINAPI __wine_get_resource_from_root(const WCHAR *root, const WCHAR *name, BYTE **out, UINT32 *out_size, UINT32 *out_type)
{
    unsigned int score;
    return resource_from_root(root, name, out, out_size, out_type, &score, FALSE, NULL, NULL);
}

typedef HRESULT (*resource_root_visitor)(const WCHAR *root, BOOL primary, void *context);

static HRESULT visit_package_resource_roots(resource_root_visitor visit, void *context)
{
    const HRESULT not_found = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    WCHAR *root, *paths, *cursor, *separator;
    unsigned int count = 0;
    UINT32 len = 0;
    DWORD length, got;
    HRESULT hr, result;

    if (GetCurrentPackagePath(&len, NULL) != ERROR_INSUFFICIENT_BUFFER || !len || len > 32768)
        return not_found;
    if (!(root = malloc(len * sizeof(*root)))) return E_OUTOFMEMORY;
    result = GetCurrentPackagePath(&len, root) ? not_found : visit(root, TRUE, context);
    free(root);
    if (FAILED(result) && result != not_found) return result;

    /* Only installation-owned resource roots supplied by the backend. */
    length = GetEnvironmentVariableW(L"XODUS_RESOURCE_PATH", NULL, 0);
    if (!length) return result;
    if (length > 32768) return E_INVALIDARG;
    if (!(paths = malloc(length * sizeof(*paths)))) return E_OUTOFMEMORY;
    got = GetEnvironmentVariableW(L"XODUS_RESOURCE_PATH", paths, length);
    if (!got || got >= length) { result = E_INVALIDARG; goto done; }
    for (cursor = paths; cursor; cursor = separator ? separator + 1 : NULL)
    {
        separator = wcschr(cursor, ';');
        if (separator) *separator = 0;
        if (++count > 128 || !*cursor || cursor[1] != ':' || (cursor[2] != '\\' && cursor[2] != '/'))
        {
            result = E_INVALIDARG;
            break;
        }
        hr = visit(cursor, FALSE, context);
        if (hr == not_found) continue;
        result = hr;
        if (FAILED(hr)) break;
    }
done:
    free(paths);
    return result;
}

struct resource_lookup
{
    const WCHAR *name, *language;
    BOOL subtree, found, resource_selected, ambiguous;
    struct selected_resource_language *resolved_language;
    UINT32 best, size, type;
    BYTE *data;
};

static HRESULT resolve_resource_root(const WCHAR *root, BOOL primary, void *context)
{
    struct resource_lookup *lookup = context;
    struct selected_resource_language language = {0};
    UINT32 size, type;
    unsigned int score = 0;
    BYTE *candidate;
    HRESULT hr;

    hr = resource_from_root(root, lookup->name, &candidate, &size, &type, &score, lookup->subtree,
            lookup->language, lookup->resolved_language ? &language : NULL);
    if (FAILED(hr)) return hr;
    /* Compare PRI decisions across layouts rather than using directory order. */
    if (!lookup->found || score > lookup->best)
    {
        CoTaskMemFree(lookup->data);
        lookup->data = candidate;
        lookup->size = size;
        lookup->type = type;
        lookup->best = score;
        lookup->found = TRUE;
        lookup->resource_selected = !primary;
        lookup->ambiguous = FALSE;
        if (lookup->resolved_language) *lookup->resolved_language = language;
    }
    else
    {
        if (lookup->resource_selected && score == lookup->best &&
            (size != lookup->size || type != lookup->type || (size && memcmp(candidate, lookup->data, size))))
            lookup->ambiguous = TRUE;
        CoTaskMemFree(candidate);
    }
    return S_OK;
}

static HRESULT package_resource(const WCHAR *name, BYTE **out, UINT32 *out_size, UINT32 *out_type, BOOL subtree,
        const WCHAR *language, struct selected_resource_language *resolved_language)
{
    struct resource_lookup lookup = {.name = name, .language = language, .subtree = subtree,
            .resolved_language = resolved_language};
    HRESULT hr;

    if (!name || !out || !out_size || !out_type) return E_INVALIDARG;
    *out = NULL; *out_size = 0; *out_type = 0;
    hr = visit_package_resource_roots(resolve_resource_root, &lookup);
    if (SUCCEEDED(hr) && lookup.ambiguous) hr = HRESULT_FROM_WIN32(ERROR_DUP_NAME);
    if (FAILED(hr)) CoTaskMemFree(lookup.data);
    else
    {
        *out = lookup.data;
        *out_size = lookup.size;
        *out_type = lookup.type;
    }
    return hr;
}

HRESULT WINAPI __wine_get_package_resource(const WCHAR *name, BYTE **out, UINT32 *out_size, UINT32 *out_type)
{
    return package_resource(name, out, out_size, out_type, FALSE, NULL, NULL);
}

HRESULT package_resource_for_language(const WCHAR *name, const WCHAR *language, BYTE **out,
        UINT32 *out_size, UINT32 *out_type, struct selected_resource_language *resolved_language)
{
    memset(resolved_language, 0, sizeof(*resolved_language));
    return package_resource(name, out, out_size, out_type, FALSE, language, resolved_language);
}

HRESULT package_resource_map_exists(const WCHAR *name)
{
    BYTE *data = NULL;
    UINT32 size, type;
    HRESULT hr = package_resource(name, &data, &size, &type, TRUE, NULL, NULL);
    CoTaskMemFree(data);
    return hr;
}


HRESULT WINAPI __wine_get_framework_resource(const WCHAR *framework, const WCHAR *name, BYTE **out, UINT32 *out_size, UINT32 *out_type)
{
    HRESULT (WINAPI *find_framework)(const WCHAR *, WCHAR **);
    WCHAR *root = NULL;
    HMODULE combase;
    HRESULT hr;
    if (!framework || !name || !out || !out_size || !out_type) return E_INVALIDARG;
    *out = NULL; *out_size = 0; *out_type = 0;
    if (!(combase = GetModuleHandleW(L"combase.dll")) ||
        !(find_framework = (void *)GetProcAddress(combase, "__wine_get_framework_package_path"))) return E_NOTIMPL;
    if (FAILED(hr = find_framework(framework, &root))) return hr;
    hr = __wine_get_resource_from_root(root, name, out, out_size, out_type);
    CoTaskMemFree(root);
    return hr;
}

struct resource_enumeration
{
    schema_visitor visit;
    void *context;
};

static HRESULT enumerate_root_resources(const WCHAR *root, BOOL primary, void *context)
{
    struct resource_enumeration *enumeration = context;
    struct pri_view view, map, schema;
    UINT16 count, schema_index;
    UINT32 i = 0;
    BYTE *bytes;
    HRESULT hr;

    if (FAILED(hr = open_resource_index(root, &view, &count, &bytes))) return hr;
    while ((hr = next_resource_map(view, count, &i, &map)) == S_OK)
    {
        if (!get16(map, 4, &schema_index) || !section(view, schema_index, &schema))
        {
            hr = E_FAIL;
            break;
        }
        if (FAILED(hr = schema_walk(schema, FALSE, enumeration->visit, enumeration->context))) break;
    }
    free(bytes);
    return hr == S_FALSE ? S_OK : hr;
}

HRESULT enumerate_package_resources(schema_visitor visit, void *context)
{
    struct resource_enumeration enumeration = {visit, context};

    return visit_package_resource_roots(enumerate_root_resources, &enumeration);
}
