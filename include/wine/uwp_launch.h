/* Shared storage for UWP launch preferences. */
#ifndef __WINE_UWP_LAUNCH_H
#define __WINE_UWP_LAUNCH_H

#include "appmodel.h"
#include "winreg.h"

static LONG uwp_launch_open_key( REGSAM access, HKEY *key )
{
    static const WCHAR prefix[] = L"Software\\Wine\\UwpLaunch\\";
    WCHAR *path;
    UINT32 length = 0;
    LONG error;

    error = GetCurrentApplicationUserModelId( &length, NULL );
    if (error != ERROR_INSUFFICIENT_BUFFER) return error;
    if (!(path = malloc( (ARRAY_SIZE(prefix) + length) * sizeof(*path) ))) return ERROR_OUTOFMEMORY;
    wcscpy( path, prefix );
    error = GetCurrentApplicationUserModelId( &length, path + ARRAY_SIZE(prefix) - 1 );
    if (!error) error = RegCreateKeyExW( HKEY_CURRENT_USER, path, 0, NULL, 0, access, NULL, key, NULL );
    free( path );
    return error;
}
#endif
