/* UWP CoreWindow interop shared by the application model and DXGI.
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#ifndef __WINE_UWP_WINDOW_H
#define __WINE_UWP_WINDOW_H

#include "winuser.h"

/* Private protocol for the DXGI presentation window. Capture belongs to its
 * input queue, not the independent input worker's CoreWindow queue. Replies
 * are HRESULTs; the query returns S_FALSE when this window has no capture. */
#define WM_WINE_INDEPENDENT_CAPTURE (WM_APP + 0x4a0)
enum uwp_capture_operation { UWP_CAPTURE_QUERY, UWP_CAPTURE_SET, UWP_CAPTURE_RELEASE };

static inline HRESULT uwp_window_capture(HWND window, enum uwp_capture_operation operation)
{
    DWORD error;
    switch (operation)
    {
    case UWP_CAPTURE_QUERY:
        return GetCapture() == window ? S_OK : S_FALSE;
    case UWP_CAPTURE_SET:
        SetLastError(ERROR_SUCCESS);
        SetCapture(window);
        if (GetCapture() == window) return S_OK;
        error = GetLastError();
        return HRESULT_FROM_WIN32(error ? error : ERROR_ACCESS_DENIED);
    case UWP_CAPTURE_RELEASE:
        if (GetCapture() != window) return S_FALSE;
        if (ReleaseCapture()) return S_OK;
        error = GetLastError();
        return HRESULT_FROM_WIN32(error ? error : ERROR_ACCESS_DENIED);
    default:
        return E_INVALIDARG;
    }
}

/* ICoreWindowInterop is an IUnknown-based Windows interface. */
static const GUID uwp_core_window_interop_iid =
    {0x45d64a29,0xa63e,0x4cb6,{0xb4,0x98,0x57,0x81,0xd2,0x98,0xcb,0x4f}};

struct uwp_window_interop;
struct uwp_window_interop_vtbl
{
    HRESULT (WINAPI *QueryInterface)(struct uwp_window_interop *, REFIID, void **);
    ULONG (WINAPI *AddRef)(struct uwp_window_interop *);
    ULONG (WINAPI *Release)(struct uwp_window_interop *);
    HRESULT (WINAPI *get_WindowHandle)(struct uwp_window_interop *, HWND *);
    HRESULT (WINAPI *put_MessageHandled)(struct uwp_window_interop *, boolean);
};
struct uwp_window_interop { const struct uwp_window_interop_vtbl *lpVtbl; };
#endif
