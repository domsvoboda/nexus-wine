/* WinRT Windows.UI.ViewManagement.ApplicationView implementation
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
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

#include "private.h"

/* Wine has no automatic Xbox layout scaling. Keep the application's preference
 * per process, independently of ApplicationView and the host monitor's DPI. */
struct scaling_factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewScalingStatics IApplicationViewScalingStatics_iface;
    LONG ref;
    LONG disabled;
};

static struct scaling_factory *impl_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct scaling_factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct scaling_factory *impl = impl_from_factory(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID(iid, &IID_IApplicationViewScalingStatics))
        *out = &impl->IApplicationViewScalingStatics_iface;
    else return E_NOINTERFACE;
    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&impl_from_factory(iface)->ref);
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&impl_from_factory(iface)->ref);
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = CoTaskMemAlloc(sizeof(**iids));
    if (!*iids) return E_OUTOFMEMORY;
    **iids = IID_IApplicationViewScalingStatics;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *out)
{
    const WCHAR *name = RuntimeClass_Windows_UI_ViewManagement_ApplicationViewScaling;
    if (!out) return E_POINTER;
    return WindowsCreateString(name, wcslen(name), out);
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **out)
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

DEFINE_IINSPECTABLE(statics, IApplicationViewScalingStatics, struct scaling_factory, IActivationFactory_iface)

static HRESULT WINAPI statics_get_DisableLayoutScaling(IApplicationViewScalingStatics *iface, boolean *out)
{
    struct scaling_factory *impl = impl_from_IApplicationViewScalingStatics(iface);
    if (!out) return E_POINTER;
    *out = !!InterlockedCompareExchange(&impl->disabled, 0, 0);
    return S_OK;
}

static HRESULT WINAPI statics_TrySetDisableLayoutScaling(IApplicationViewScalingStatics *iface,
                                                       boolean disabled, boolean *success)
{
    struct scaling_factory *impl = impl_from_IApplicationViewScalingStatics(iface);
    if (!success) return E_POINTER;
    InterlockedExchange(&impl->disabled, !!disabled);
    *success = TRUE;
    return S_OK;
}

static const IApplicationViewScalingStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_get_DisableLayoutScaling, statics_TrySetDisableLayoutScaling
};

static struct scaling_factory scaling_factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *application_view_scaling_factory = &scaling_factory.IActivationFactory_iface;
