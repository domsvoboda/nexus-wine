/* WinRT Windows.ApplicationModel.Core private event provider
 *
 * Copyright (C) 2026 XodusNexus contributors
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
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#ifndef __WINE_WINDOWS_APPLICATIONMODEL_COREAPPLICATION_PRIVATE_H
#define __WINE_WINDOWS_APPLICATIONMODEL_COREAPPLICATION_PRIVATE_H

#include "private.h"
#include "roerrorapi.h"

/* ICoreApplicationPrivate, as requested by the actual Microsoft.Internal.FrameworkUdk
 * caller. This is not the public ICoreApplication (0aacf7a4-5e1d-49df-8034-fb6a68bc5ed1)
 * and it must never be aliased to it: the two interfaces have different layouts and
 * different semantics.
 *
 * The two event slots below are the only methods whose ABI is caller-proven, from the
 * x64 FrameworkUdk wrappers at RVA 0x24e90 / 0x25070 (vtable +0x58 / +0x60):
 *
 *   slot 11: HRESULT register( this, IEventHandler<UnhandledErrorDetectedEventArgs *> *handler,
 *                              EventRegistrationToken *token_out );
 *   slot 12: HRESULT unregister( this, EventRegistrationToken token );   token by value
 *
 * Slots 6..10 are the unmeasured private prefix. They are represented as honest
 * E_NOTIMPL stubs so that a caller which happens to use them gets a real failure
 * instead of a fabricated success or a fabricated interface pointer. No method name
 * is claimed for them, and no other private interface is exposed.
 *
 * This is a bounded x64 caller-ABI representation only. It is not a claim of full
 * Windows private-interface conformance, and it does not cover 32-bit or ARM. */
DEFINE_GUID(IID_ICoreApplicationPrivate, 0x17b0e613, 0x942a, 0x422d,
            0x90, 0x4c, 0xf9, 0x0d, 0xc7, 0x1a, 0x7d, 0xae);

typedef struct ICoreApplicationPrivate ICoreApplicationPrivate;

typedef struct ICoreApplicationPrivateVtbl
{
    /* IInspectable */
    HRESULT (WINAPI *QueryInterface)( ICoreApplicationPrivate *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( ICoreApplicationPrivate *iface );
    ULONG (WINAPI *Release)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *GetIids)( ICoreApplicationPrivate *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( ICoreApplicationPrivate *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( ICoreApplicationPrivate *iface, TrustLevel *level );
    /* Slots 6..10: unmeasured private prefix. Honest E_NOTIMPL only. */
    HRESULT (WINAPI *Unmeasured6)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *Unmeasured7)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *Unmeasured8)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *Unmeasured9)( ICoreApplicationPrivate *iface );
    HRESULT (WINAPI *Unmeasured10)( ICoreApplicationPrivate *iface );
    /* Slot 11: FinalUnhandledErrorDetected register. */
    HRESULT (WINAPI *RegisterFinalUnhandledErrorDetected)( ICoreApplicationPrivate *iface,
            IEventHandler_UnhandledErrorDetectedEventArgs *handler, EventRegistrationToken *token );
    /* Slot 12: FinalUnhandledErrorDetected unregister, token passed by value. */
    HRESULT (WINAPI *UnregisterFinalUnhandledErrorDetected)( ICoreApplicationPrivate *iface,
            EventRegistrationToken token );
} ICoreApplicationPrivateVtbl;

struct ICoreApplicationPrivate
{
    const ICoreApplicationPrivateVtbl *lpVtbl;
};

/* Private bridge entry point called by combase's RoReportUnhandledError through a
 * dynamic lookup of the already loaded provider module. This is not a public SDK API
 * and it is deliberately not part of any import library. */
HRESULT WINAPI NexusCoreApplicationReportUnhandledError( IRestrictedErrorInfo *info );

#endif /* __WINE_WINDOWS_APPLICATIONMODEL_COREAPPLICATION_PRIVATE_H */
