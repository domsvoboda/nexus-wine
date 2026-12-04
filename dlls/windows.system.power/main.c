/* WinRT system power status.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include "initguid.h"
#include "objbase.h"
#include "activation.h"
#include "winstring.h"
#include "winternl.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_System_Power
#include "windows.system.power.h"
#include "windows.system.display.h"

extern IActivationFactory *display_request_factory;

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(power);

struct power_manager
{
    IActivationFactory activation;
    IPowerManagerStatics IPowerManagerStatics_iface;
    LONG ref;
};

static struct power_manager *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct power_manager, activation );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct power_manager *impl = impl_from_activation( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
        *out = iface;
    else if (IsEqualGUID( iid, &IID_IPowerManagerStatics ))
        *out = &impl->IPowerManagerStatics_iface;
    else
        return E_NOINTERFACE;

    IActivationFactory_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_activation(iface)->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_activation(iface)->ref );
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **out )
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc( sizeof(**out) ))) return E_OUTOFMEMORY;
    **out = IID_IPowerManagerStatics;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *out )
{
    const WCHAR *name = RuntimeClass_Windows_System_Power_PowerManager;
    return WindowsCreateString( name, wcslen(name), out );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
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
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};

static struct power_manager *impl_from_statics( IPowerManagerStatics *iface )
{
    return CONTAINING_RECORD( iface, struct power_manager, IPowerManagerStatics_iface );
}

static HRESULT WINAPI statics_QueryInterface( IPowerManagerStatics *iface, REFIID iid, void **out )
{
    return factory_QueryInterface( &impl_from_statics(iface)->activation, iid, out );
}

static ULONG WINAPI statics_AddRef( IPowerManagerStatics *iface )
{
    return factory_AddRef( &impl_from_statics(iface)->activation );
}

static ULONG WINAPI statics_Release( IPowerManagerStatics *iface )
{
    return factory_Release( &impl_from_statics(iface)->activation );
}

static HRESULT WINAPI statics_GetIids( IPowerManagerStatics *iface, ULONG *count, IID **out )
{
    return factory_GetIids( &impl_from_statics(iface)->activation, count, out );
}

static HRESULT WINAPI statics_GetRuntimeClassName( IPowerManagerStatics *iface, HSTRING *out )
{
    return factory_GetRuntimeClassName( &impl_from_statics(iface)->activation, out );
}

static HRESULT WINAPI statics_GetTrustLevel( IPowerManagerStatics *iface, TrustLevel *out )
{
    return factory_GetTrustLevel( &impl_from_statics(iface)->activation, out );
}

static HRESULT WINAPI statics_get_EnergySaverStatus( IPowerManagerStatics *iface, EnergySaverStatus *out )
{
    SYSTEM_POWER_STATUS status;

    if (!out) return E_POINTER;
    if (!GetSystemPowerStatus( &status )) return HRESULT_FROM_WIN32( GetLastError() );
    if (status.BatteryFlag == BATTERY_FLAG_NO_BATTERY) *out = EnergySaverStatus_Disabled;
    else *out = status.SystemStatusFlag ? EnergySaverStatus_On : EnergySaverStatus_Off;
    return S_OK;
}

static BOOL battery_is_discharging(void)
{
    SYSTEM_BATTERY_STATE state;

    return !NtPowerInformation( SystemBatteryState, NULL, 0, &state, sizeof(state) ) && state.Discharging;
}

static HRESULT WINAPI statics_get_BatteryStatus( IPowerManagerStatics *iface, BatteryStatus *out )
{
    SYSTEM_POWER_STATUS status;

    if (!out) return E_POINTER;
    if (!GetSystemPowerStatus( &status )) return HRESULT_FROM_WIN32( GetLastError() );
    if (status.BatteryFlag == BATTERY_FLAG_NO_BATTERY || status.BatteryFlag == BATTERY_FLAG_UNKNOWN)
        *out = BatteryStatus_NotPresent;
    else if (status.BatteryFlag & BATTERY_FLAG_CHARGING) *out = BatteryStatus_Charging;
    else if (status.ACLineStatus == AC_LINE_OFFLINE || battery_is_discharging()) *out = BatteryStatus_Discharging;
    else *out = BatteryStatus_Idle;
    return S_OK;
}

static HRESULT WINAPI statics_get_PowerSupplyStatus( IPowerManagerStatics *iface, PowerSupplyStatus *out )
{
    SYSTEM_POWER_STATUS status;

    if (!out) return E_POINTER;
    if (!GetSystemPowerStatus( &status )) return HRESULT_FROM_WIN32( GetLastError() );
    if (status.ACLineStatus != AC_LINE_ONLINE) *out = PowerSupplyStatus_NotPresent;
    else *out = battery_is_discharging() ? PowerSupplyStatus_Inadequate : PowerSupplyStatus_Adequate;
    return S_OK;
}

static HRESULT WINAPI statics_get_RemainingChargePercent( IPowerManagerStatics *iface, INT32 *out )
{
    SYSTEM_POWER_STATUS status;

    if (!out) return E_POINTER;
    if (!GetSystemPowerStatus( &status )) return HRESULT_FROM_WIN32( GetLastError() );
    *out = status.BatteryLifePercent == BATTERY_PERCENTAGE_UNKNOWN ? 100 : status.BatteryLifePercent;
    return S_OK;
}

static HRESULT WINAPI statics_get_RemainingDischargeTime( IPowerManagerStatics *iface, TimeSpan *out )
{
    SYSTEM_POWER_STATUS status;

    if (!out) return E_POINTER;
    if (!GetSystemPowerStatus( &status )) return HRESULT_FROM_WIN32( GetLastError() );
    out->Duration = status.BatteryLifeTime == BATTERY_LIFE_UNKNOWN ? MAXLONGLONG : status.BatteryLifeTime * 10000000LL;
    return S_OK;
}

static HRESULT WINAPI statics_add_changed( IPowerManagerStatics *iface, IEventHandler_IInspectable *handler,
                                           EventRegistrationToken *token )
{
    FIXME( "iface %p, handler %p, token %p stub.\n", iface, handler, token );
    if (!token) return E_POINTER;
    token->value = 0;
    return E_NOTIMPL;
}

static HRESULT WINAPI statics_remove_changed( IPowerManagerStatics *iface, EventRegistrationToken token )
{
    FIXME( "iface %p, token %s stub.\n", iface, wine_dbgstr_longlong(token.value) );
    return E_NOTIMPL;
}

static const IPowerManagerStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_get_EnergySaverStatus, statics_add_changed, statics_remove_changed,
    statics_get_BatteryStatus, statics_add_changed, statics_remove_changed,
    statics_get_PowerSupplyStatus, statics_add_changed, statics_remove_changed,
    statics_get_RemainingChargePercent, statics_add_changed, statics_remove_changed,
    statics_get_RemainingDischargeTime, statics_add_changed, statics_remove_changed,
};

static struct power_manager power_manager = {{&factory_vtbl}, {&statics_vtbl}, 1};
HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!wcscmp( WindowsGetStringRawBuffer( classid, NULL ), RuntimeClass_Windows_System_Display_DisplayRequest ))
        return IActivationFactory_QueryInterface( display_request_factory, &IID_IActivationFactory, (void **)out );
    if (wcscmp( WindowsGetStringRawBuffer( classid, NULL ), RuntimeClass_Windows_System_Power_PowerManager ))
        return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( &power_manager.activation, &IID_IActivationFactory, (void **)out );
}
