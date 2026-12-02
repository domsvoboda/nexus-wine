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
#include <math.h>
#include "wine/uwp_launch.h"

WINE_DEFAULT_DEBUG_CHANNEL(twinapi);

HRESULT application_view_for_current_thread(IApplicationView **out);
HRESULT application_view_id_for_window(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, INT32 *out);

struct factory
{
    IActivationFactory IActivationFactory_iface;
    IApplicationViewStatics IApplicationViewStatics_iface;
    IApplicationViewStatics2 IApplicationViewStatics2_iface;
    IApplicationViewStatics3 IApplicationViewStatics3_iface;
    IApplicationViewInteropStatics IApplicationViewInteropStatics_iface;
    LONG ref;
};

static inline struct factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct factory, IActivationFactory_iface);
}

static HRESULT WINAPI activation_factory_QueryInterface(IActivationFactory *iface, REFIID iid,
                                                        void **out)
{
    struct factory *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p stub!\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IActivationFactory_AddRef(&impl->IActivationFactory_iface);
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IApplicationViewStatics))
    {
        IApplicationViewStatics_AddRef(&impl->IApplicationViewStatics_iface);
        *out = &impl->IApplicationViewStatics_iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IApplicationViewStatics2))
    {
        IApplicationViewStatics2_AddRef(&impl->IApplicationViewStatics2_iface);
        *out = &impl->IApplicationViewStatics2_iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IApplicationViewStatics3))
    {
        IApplicationViewStatics3_AddRef(&impl->IApplicationViewStatics3_iface);
        *out = &impl->IApplicationViewStatics3_iface;
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IApplicationViewInteropStatics))
    {
        IApplicationViewInteropStatics_AddRef(&impl->IApplicationViewInteropStatics_iface);
        *out = &impl->IApplicationViewInteropStatics_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI activation_factory_Release(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT WINAPI activation_factory_GetIids(IActivationFactory *iface, ULONG *iid_count,
                                                 IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName(IActivationFactory *iface,
                                                             HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetTrustLevel(IActivationFactory *iface,
                                                       TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_ActivateInstance(IActivationFactory *iface,
                                                          IInspectable **instance)
{
    FIXME("iface %p, instance %p stub!\n", iface, instance);
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    activation_factory_QueryInterface,
    activation_factory_AddRef,
    activation_factory_Release,
    /* IInspectable methods */
    activation_factory_GetIids,
    activation_factory_GetRuntimeClassName,
    activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(statics, IApplicationViewStatics, struct factory, IActivationFactory_iface)

static HRESULT WINAPI statics_Value(IApplicationViewStatics *iface, ApplicationViewState *value)
{
    FIXME("iface %p, value %p stub!\n", iface, value);
    return E_NOTIMPL;
}

static HRESULT WINAPI statics_TryUnsnap(IApplicationViewStatics *iface, boolean *success)
{
    FIXME("iface %p, success %p stub!\n", iface, success);
    return E_NOTIMPL;
}

static const struct IApplicationViewStaticsVtbl statics_vtbl =
{
    statics_QueryInterface,
    statics_AddRef,
    statics_Release,
    /* IInspectable methods */
    statics_GetIids,
    statics_GetRuntimeClassName,
    statics_GetTrustLevel,
    /* IApplicationViewStatics methods */
    statics_Value,
    statics_TryUnsnap,
};

DEFINE_IINSPECTABLE(statics2, IApplicationViewStatics2, struct factory, IActivationFactory_iface)

static HRESULT WINAPI statics2_GetForCurrentView(IApplicationViewStatics2 *iface, IApplicationView **current)
{
    return application_view_for_current_thread(current);
}

static HRESULT WINAPI statics2_get_TerminateAppOnFinalViewClose(IApplicationViewStatics2 *iface, boolean *value)
{
    FIXME("iface %p, value %p stub!\n", iface, value);
    return E_NOTIMPL;
}

static HRESULT WINAPI statics2_put_TerminateAppOnFinalViewClose(IApplicationViewStatics2 *iface, boolean value)
{
    FIXME("iface %p, value %d stub!\n", iface, value);
    return E_NOTIMPL;
}

static const struct IApplicationViewStatics2Vtbl statics2_vtbl =
{
    statics2_QueryInterface,
    statics2_AddRef,
    statics2_Release,
    /* IInspectable methods */
    statics2_GetIids,
    statics2_GetRuntimeClassName,
    statics2_GetTrustLevel,
    /* IApplicationViewStatics2 methods */
    statics2_GetForCurrentView,
    statics2_get_TerminateAppOnFinalViewClose,
    statics2_put_TerminateAppOnFinalViewClose
};

DEFINE_IINSPECTABLE(statics3, IApplicationViewStatics3, struct factory, IActivationFactory_iface)
static HRESULT WINAPI statics3_get_mode(IApplicationViewStatics3 *iface, ApplicationViewWindowingMode *value)
{
    HKEY key;
    DWORD mode = ApplicationViewWindowingMode_Auto, size = sizeof(mode), type;
    LONG error;
    if (!value) return E_POINTER;
    error = uwp_launch_open_key( KEY_READ, &key );
    if (error) return HRESULT_FROM_WIN32(error);
    error = RegQueryValueExW( key, L"Mode", NULL, &type, (BYTE *)&mode, &size );
    RegCloseKey( key );
    if (error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND) return HRESULT_FROM_WIN32(error);
    if (!error && (type != REG_DWORD || size != sizeof(mode))) return E_UNEXPECTED;
    *value = mode;
    return S_OK;
}
static HRESULT WINAPI statics3_set_mode(IApplicationViewStatics3 *iface, ApplicationViewWindowingMode value)
{
    HKEY key;
    DWORD mode = value;
    LONG error;
    if (value != ApplicationViewWindowingMode_Auto && value != ApplicationViewWindowingMode_PreferredLaunchViewSize &&
        value != ApplicationViewWindowingMode_FullScreen)
        return E_NOTIMPL;
    if ((error = uwp_launch_open_key( KEY_WRITE, &key ))) return HRESULT_FROM_WIN32(error);
    error = RegSetValueExW( key, L"Mode", 0, REG_DWORD, (BYTE *)&mode, sizeof(mode) );
    RegCloseKey( key );
    return HRESULT_FROM_WIN32(error);
}
static HRESULT WINAPI statics3_get_size(IApplicationViewStatics3 *iface, Size *value)
{
    HKEY key;
    DWORD size = sizeof(*value), type;
    LONG error;
    if (!value) return E_POINTER;
    if ((error = uwp_launch_open_key( KEY_READ, &key ))) return HRESULT_FROM_WIN32(error);
    error = RegQueryValueExW( key, L"Size", NULL, &type, (BYTE *)value, &size );
    RegCloseKey( key );
    if (error == ERROR_FILE_NOT_FOUND) { value->Width = 800; value->Height = 600; return S_OK; }
    if (error) return HRESULT_FROM_WIN32(error);
    return type == REG_BINARY && size == sizeof(*value) ? S_OK : E_UNEXPECTED;
}
static HRESULT WINAPI statics3_set_size(IApplicationViewStatics3 *iface, Size value)
{
    HKEY key;
    LONG error;
    if (!isfinite(value.Width) || !isfinite(value.Height) || value.Width <= 0 || value.Height <= 0 ||
        value.Width > 32767 || value.Height > 32767) return E_INVALIDARG;
    if ((error = uwp_launch_open_key( KEY_WRITE, &key ))) return HRESULT_FROM_WIN32(error);
    error = RegSetValueExW( key, L"Size", 0, REG_BINARY, (BYTE *)&value, sizeof(value) );
    RegCloseKey( key );
    return HRESULT_FROM_WIN32(error);
}
static const IApplicationViewStatics3Vtbl statics3_vtbl = {statics3_QueryInterface, statics3_AddRef, statics3_Release,
    statics3_GetIids, statics3_GetRuntimeClassName, statics3_GetTrustLevel, statics3_get_mode, statics3_set_mode,
    statics3_get_size, statics3_set_size};

DEFINE_IINSPECTABLE(interop, IApplicationViewInteropStatics, struct factory, IActivationFactory_iface)
static HRESULT WINAPI interop_get_id(IApplicationViewInteropStatics *iface, __x_ABI_CWindows_CUI_CCore_CICoreWindow *window, INT32 *out)
{ return application_view_id_for_window(window, out); }
static const IApplicationViewInteropStaticsVtbl interop_vtbl = {interop_QueryInterface, interop_AddRef, interop_Release,
    interop_GetIids, interop_GetRuntimeClassName, interop_GetTrustLevel, interop_get_id};

static struct factory factory =
{
    {&activation_factory_vtbl},
    {&statics_vtbl},
    {&statics2_vtbl},
    {&statics3_vtbl},
    {&interop_vtbl},
    1,
};

IActivationFactory *application_view_factory = &factory.IActivationFactory_iface;
