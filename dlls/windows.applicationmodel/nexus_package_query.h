/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Wine-internal package query interface.
 *
 * This is NOT a Windows API. It is a private contract between the Wine
 * windows.applicationmodel module (which owns the authenticated Package,
 * PackageId, metadata and iterable implementations) and Wine's own
 * appxdeploymentclient module, which serves the public
 * Windows.Management.Deployment.PackageManager runtime class.
 *
 * The interface is exposed by querying the EXISTING
 * Windows.ApplicationModel.Package activation factory, so no new public export
 * and no new import dependency is introduced. A consumer that cannot obtain it
 * (for example a native windows.applicationmodel without this Wine extension)
 * must report the feature as unsupported rather than inventing a result.
 */
#ifndef __WINE_NEXUS_PACKAGE_QUERY_H
#define __WINE_NEXUS_PACKAGE_QUERY_H

/* Self-contained: both modules include this before their own WinRT headers.
 * COBJMACROS is required for the IIterable<Package> alias block. */
#include <stdarg.h>
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_Foundation_Collections
#include "windows.applicationmodel.h"

/* PackageTypes values from windows.management.deployment.idl. Re-stated here so
 * this header stays usable from both modules without pulling in the WinRT IDL
 * header in a fixed order. */
#define NEXUS_PACKAGE_TYPE_NONE      0x00000000u
#define NEXUS_PACKAGE_TYPE_MAIN      0x00000001u
#define NEXUS_PACKAGE_TYPE_FRAMEWORK 0x00000002u
#define NEXUS_PACKAGE_TYPE_RESOURCE  0x00000004u
#define NEXUS_PACKAGE_TYPE_BUNDLE    0x00000008u
#define NEXUS_PACKAGE_TYPE_XAP       0x00000010u
#define NEXUS_PACKAGE_TYPE_OPTIONAL  0x00000020u
#define NEXUS_PACKAGE_TYPE_ALL       0xffffffffu

/* Classes this catalog can classify truthfully. Xap and Bundle have no source
 * here; a query restricted to them is reported as unsupported. */
#define NEXUS_PACKAGE_TYPE_SUPPORTED (NEXUS_PACKAGE_TYPE_MAIN | NEXUS_PACKAGE_TYPE_FRAMEWORK | \
                                      NEXUS_PACKAGE_TYPE_RESOURCE | NEXUS_PACKAGE_TYPE_OPTIONAL)

/* {5f0c1e2a-8b47-4c1d-9a3e-6d2b7c4f8e10}
 *
 * Defined here as a static constant rather than through DEFINE_GUID: both the
 * owner and the consumer translation units include this header, and neither
 * wants a second translation unit or an exported GUID. Each module gets its
 * own private copy, which is exactly what a Wine-internal interface needs. */
static const GUID IID_INexusPackageQuery =
    {0x5f0c1e2a, 0x8b47, 0x4c1d, {0x9a, 0x3e, 0x6d, 0x2b, 0x7c, 0x4f, 0x8e, 0x10}};

typedef struct INexusPackageQuery INexusPackageQuery;

typedef struct INexusPackageQueryVtbl
{
    /* IInspectable */
    HRESULT (WINAPI *QueryInterface)( INexusPackageQuery *iface, REFIID iid, void **out );
    ULONG   (WINAPI *AddRef)( INexusPackageQuery *iface );
    ULONG   (WINAPI *Release)( INexusPackageQuery *iface );
    HRESULT (WINAPI *GetIids)( INexusPackageQuery *iface, ULONG *count, IID **iids );
    HRESULT (WINAPI *GetRuntimeClassName)( INexusPackageQuery *iface, HSTRING *name );
    HRESULT (WINAPI *GetTrustLevel)( INexusPackageQuery *iface, TrustLevel *level );
    /* Enumerate the authenticated registration catalog for one user.
     *
     * sid      NULL or empty means the current user. An explicit current-user
     *          SID takes the same path. Any other SID is E_ACCESSDENIED: this
     *          catalog is HKCU-scoped and there is no cross-user store.
     * types    PackageTypes mask. None (0) is the default inventorying value,
     *          not "empty"; All (0xffffffff) is valid.
     * out      Receives a refcounted IIterable<Package>. Set to NULL on failure.
     *
     * Returns S_OK only after the catalog was actually enumerated. An empty
     * list is returned only when the catalog really contained no matching
     * authenticated record; read or authentication failures are propagated. */
    HRESULT (WINAPI *FindByTypes)( INexusPackageQuery *iface, const WCHAR *sid, UINT32 types,
                                   IIterable_Package **out );
} INexusPackageQueryVtbl;

struct INexusPackageQuery
{
    const INexusPackageQueryVtbl *lpVtbl;
};

#endif /* __WINE_NEXUS_PACKAGE_QUERY_H */
