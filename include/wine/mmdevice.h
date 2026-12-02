/* MMDevice interface path helpers.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __WINE_MMDEVICE_H
#define __WINE_MMDEVICE_H

#define MMDEVICE_INTERFACE_PREFIX L"\\\\?\\SWD#MMDEVAPI#"
/* An endpoint ID is "{0.0.0.00000000}.{endpoint GUID}". */
#define MMDEVICE_ENDPOINT_ID_LENGTH 55

static inline void mmdevice_copy_endpoint_id( WCHAR *id, const WCHAR *path )
{
    lstrcpynW( id, path + ARRAY_SIZE(MMDEVICE_INTERFACE_PREFIX) - 1, MMDEVICE_ENDPOINT_ID_LENGTH + 1 );
}

#endif
