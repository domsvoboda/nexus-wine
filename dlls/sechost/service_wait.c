/*
 * Service-state waiting fallback.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 */

#include <stdarg.h>
#define WINADVAPI
#include "windef.h"
#include "winbase.h"
#include "winsvc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(service);

DWORD WINAPI WaitServiceState( SC_HANDLE service, DWORD mask, DWORD timeout, HANDLE cancel )
{
    SERVICE_STATUS_PROCESS status;
    ULONGLONG start = GetTickCount64(), elapsed;
    DWORD size, wait;

    TRACE( "%p, mask %#lx, timeout %lu, cancel %p\n", service, mask, timeout, cancel );
    /* Return only a state actually reported by SCM. This polling fallback
     * handles stable states, not notification/deletion subscriptions, and can
     * miss transitions shorter than its polling interval. */
    if (!mask || (mask & ~0x7f))
    {
        SetLastError( ERROR_NOT_SUPPORTED );
        return 0;
    }
    for (;;)
    {
        if (!QueryServiceStatusEx( service, SC_STATUS_PROCESS_INFO, (BYTE *)&status, sizeof(status), &size ))
            return 0;
        if (status.dwCurrentState < SERVICE_STOPPED || status.dwCurrentState > SERVICE_PAUSED)
        {
            SetLastError( ERROR_INVALID_DATA );
            return 0;
        }
        if (mask & (1u << (status.dwCurrentState - 1))) return status.dwCurrentState;
        elapsed = GetTickCount64() - start;
        if (timeout != INFINITE && elapsed >= timeout)
        {
            SetLastError( ERROR_TIMEOUT );
            return 0;
        }
        wait = timeout == INFINITE ? 50 : min( 50, timeout - (DWORD)elapsed );
        if (cancel)
        {
            DWORD ret = WaitForSingleObject( cancel, wait );
            if (ret == WAIT_FAILED) return 0;
            if (ret != WAIT_TIMEOUT)
            {
                SetLastError( ERROR_CANCELLED );
                return 0;
            }
        }
        else Sleep( wait );
    }
}
