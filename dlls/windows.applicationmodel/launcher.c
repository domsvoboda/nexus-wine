/* URI activation support queries.
 *
 * Copyright 2026
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define WIDL_using_Windows_System
#include "private.h"
#include "appmodel.h"
#include "initguid.h"
#include "launcher_private.h"
#include "wine/debug.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(model);

struct launcher_statics
{
    IActivationFactory factory;
    ILauncherStatics2 statics;
    LONG ref;
};
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct launcher_statics *impl = CONTAINING_RECORD(iface, struct launcher_statics, factory);
    TRACE("launcher iid %s.\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ILauncherStatics2)) *out = &impl->statics;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out);
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement(&CONTAINING_RECORD(iface, struct launcher_statics, factory)->ref);
}
static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement(&CONTAINING_RECORD(iface, struct launcher_statics, factory)->ref);
}
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_ILauncherStatics2;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.System.Launcher";
    if (!name) return E_POINTER;
    return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name);
}
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE_( launcher, ILauncherStatics2, struct launcher_statics, impl_from_launcher, statics, &impl->factory )


static HRESULT WINAPI launcher_QueryUriSupportAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
        LaunchQuerySupportType type, IAsyncOperation_LaunchQuerySupportStatus **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI launcher_QueryUriSupportWithPackageFamilyNameAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
        LaunchQuerySupportType type, HSTRING family, IAsyncOperation_LaunchQuerySupportStatus **out )
{
    UINT32 count = 0, length = 0;
    LONG error;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri || (type != LaunchQuerySupportType_Uri && type != LaunchQuerySupportType_UriForResults)) return E_INVALIDARG;
    if (WindowsIsStringEmpty(family)) return launcher_QueryUriSupportAsync(iface, uri, type, out);
    TRACE("query URI for package %s.\n", debugstr_hstring(family));
    error = GetPackagesByPackageFamily(WindowsGetStringRawBuffer(family, NULL), &count, NULL, &length, NULL);
    if (!error && !count) return completed_async_create(&IID_IAsyncOperation_LaunchQuerySupportStatus, S_OK,
            LaunchQuerySupportStatus_AppNotInstalled, (IInspectable **)out);
    if (error != ERROR_INSUFFICIENT_BUFFER && error) return HRESULT_FROM_WIN32(error);
    /* Discovering protocol extensions of an installed package is not implemented. */
    return E_NOTIMPL;
}
static HRESULT WINAPI launcher_LaunchUriForResultsAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
        __x_ABI_CWindows_CSystem_CILauncherOptions *options, IAsyncOperation_LaunchUriResult **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_LaunchUriForResultsWithDataAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
        __x_ABI_CWindows_CSystem_CILauncherOptions *options, IPropertySet *data, IAsyncOperation_LaunchUriResult **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_LaunchUriWithDataAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
        __x_ABI_CWindows_CSystem_CILauncherOptions *options, IPropertySet *data, IAsyncOperation_boolean **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_QueryFileSupportAsync( ILauncherStatics2 *iface, IStorageFile *file,
        IAsyncOperation_LaunchQuerySupportStatus **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_QueryFileSupportWithPackageFamilyNameAsync( ILauncherStatics2 *iface, IStorageFile *file,
        HSTRING family, IAsyncOperation_LaunchQuerySupportStatus **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_FindUriSchemeHandlersAsync( ILauncherStatics2 *iface, HSTRING scheme,
        __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_FindUriSchemeHandlersWithLaunchUriTypeAsync( ILauncherStatics2 *iface, HSTRING scheme,
        LaunchQuerySupportType type, __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo **out ) { return E_NOTIMPL; }
static HRESULT WINAPI launcher_FindFileHandlersAsync( ILauncherStatics2 *iface, HSTRING extension,
        __FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo **out ) { return E_NOTIMPL; }
static const ILauncherStatics2Vtbl launcher_vtbl =
{
    launcher_QueryInterface, launcher_AddRef, launcher_Release, launcher_GetIids,
    launcher_GetRuntimeClassName, launcher_GetTrustLevel, launcher_LaunchUriForResultsAsync,
    launcher_LaunchUriForResultsWithDataAsync, launcher_LaunchUriWithDataAsync,
    launcher_QueryUriSupportAsync, launcher_QueryUriSupportWithPackageFamilyNameAsync,
    launcher_QueryFileSupportAsync, launcher_QueryFileSupportWithPackageFamilyNameAsync,
    launcher_FindUriSchemeHandlersAsync, launcher_FindUriSchemeHandlersWithLaunchUriTypeAsync,
    launcher_FindFileHandlersAsync
};
static struct launcher_statics launcher_statics = {{&factory_vtbl}, {&launcher_vtbl}, 1};
IActivationFactory *launcher_factory = &launcher_statics.factory;
