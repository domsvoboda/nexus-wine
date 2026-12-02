/* WinRT application cache folders
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "private.h"
#include "appmodel.h"
#include "shlobj.h"

static INIT_ONCE storage_folder_once = INIT_ONCE_STATIC_INIT;
static HRESULT (WINAPI *storage_folder_from_path)( HSTRING path, IStorageFolder **out );

static BOOL CALLBACK load_storage_folder( INIT_ONCE *once, void *param, void **context )
{
    HMODULE module = LoadLibraryExW( L"windows.storage.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 );

    if (!module) return FALSE;
    if (!(storage_folder_from_path = (void *)GetProcAddress(module, "__wine_storage_folder_from_path")))
    {
        FreeLibrary( module );
        return FALSE;
    }
    return TRUE;
}

HRESULT application_data_folder( const WCHAR *name, IStorageFolder **value )
{
    HSTRING full_path;
    WCHAR *base = NULL, *family = NULL, *path = NULL, *cursor;
    UINT32 family_size = 0;
    DWORD error, attributes;
    SIZE_T length;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    error = GetCurrentPackageFamilyName( &family_size, NULL );
    if (error != ERROR_INSUFFICIENT_BUFFER) return error ? HRESULT_FROM_WIN32(error) : E_UNEXPECTED;
    if (!(family = calloc( family_size, sizeof(*family) ))) return E_OUTOFMEMORY;
    if ((error = GetCurrentPackageFamilyName( &family_size, family )))
    {
        hr = HRESULT_FROM_WIN32(error);
        goto done;
    }
    if (!family[0] || wcspbrk( family, L"\\/:" ) || !wcscmp( family, L"." ) || !wcscmp( family, L".." ))
    {
        hr = E_UNEXPECTED;
        goto done;
    }
    if (FAILED(hr = SHGetKnownFolderPath( &FOLDERID_LocalAppData, KF_FLAG_CREATE, NULL, &base ))) goto done;
    length = wcslen(base) + ARRAY_SIZE(L"\\Packages\\") - 1 + wcslen(family) + 1 + wcslen(name) + 1;
    if (!(path = calloc( length, sizeof(*path) )))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    wcscpy( path, base );
    cursor = path + wcslen(path);
    wcscat( path, L"\\Packages\\" );
    wcscat( path, family );
    wcscat( path, L"\\" );
    wcscat( path, name );
    /* Only the known per-user package hierarchy is created. Existing files,
     * missing identity and filesystem errors remain failures. */
    for (++cursor; ; ++cursor)
    {
        WCHAR saved;
        if (*cursor && *cursor != '\\') continue;
        saved = *cursor;
        *cursor = 0;
        error = CreateDirectoryW( path, NULL ) ? ERROR_SUCCESS : GetLastError();
        attributes = GetFileAttributesW( path );
        *cursor = saved;
        if ((error && error != ERROR_ALREADY_EXISTS) || attributes == INVALID_FILE_ATTRIBUTES ||
            !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            hr = HRESULT_FROM_WIN32( error && error != ERROR_ALREADY_EXISTS ? error : ERROR_DIRECTORY );
            goto done;
        }
        if (!saved) break;
    }
    if (!InitOnceExecuteOnce( &storage_folder_once, load_storage_folder, NULL, NULL ))
    {
        hr = HRESULT_FROM_WIN32( ERROR_MOD_NOT_FOUND );
        goto done;
    }
    if (FAILED(hr = WindowsCreateString(path, wcslen(path), &full_path))) goto done;
    hr = storage_folder_from_path( full_path, value );
    WindowsDeleteString( full_path );
done:
    CoTaskMemFree( base );
    free( family );
    free( path );
    return hr;
}
