/*
 * Copyright 2024 Rémi Bernon for CodeWeavers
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

#include <stddef.h>
#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "devpropdef.h"
#include "devfiltertypes.h"
#include "devquery.h"
#include "hidusage.h"
#include "ddk/hidsdi.h"

#include "initguid.h"
#include "gameinput.h"
#include "devpkey.h"
#include "ddk/hidclass.h"
#include "xinput.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ginput);

DEFINE_GUID( GUID_DEVINTERFACE_WINEXINPUT,0x6c53d5fd,0x6480,0x440f,0xb6,0x18,0x47,0x67,0x50,0xc5,0xe1,0xa6 );

static CRITICAL_SECTION game_input_cs;
static CRITICAL_SECTION_DEBUG game_input_cs_debug =
{
    0, 0, &game_input_cs,
    { &game_input_cs_debug.ProcessLocksList, &game_input_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": game_input_cs") }
};
static CRITICAL_SECTION game_input_cs = { &game_input_cs_debug, -1, 0, 0, 0, 0 };
static struct game_input *game_input;
static DWORD (WINAPI *xinput_get_reading)( const WCHAR *, XINPUT_STATE *, LARGE_INTEGER *, ULONGLONG *, BOOL );
static void (WINAPI *xinput_set_state)( const WCHAR *, XINPUT_VIBRATION * );
static ULONGLONG (WINAPI *xinput_watch_reports)( HANDLE );
static LARGE_INTEGER counter_frequency;

static BOOL WINAPI init_xinput( INIT_ONCE *once, void *param, void **context )
{
    HMODULE module = LoadLibraryExW( L"xinput1_3.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 );
    HMODULE self;

    if (!module) return FALSE;
    if (!(xinput_get_reading = (void *)GetProcAddress( module, "__wine_xinput_get_report_for_path" )) ||
        !(xinput_set_state = (void *)GetProcAddress( module, "__wine_xinput_set_state_for_path" )) ||
        !(xinput_watch_reports = (void *)GetProcAddress( module, "__wine_xinput_watch_reports" )) ||
        /* Wine's DevQuery may still dispatch an already queued notification after close. */
        !GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            (const WCHAR *)init_xinput, &self ))
    {
        FreeLibrary( module );
        return FALSE;
    }
    QueryPerformanceFrequency( &counter_frequency );
    return TRUE;
}

static uint64_t counter_to_timestamp( LARGE_INTEGER counter )
{
    uint64_t ticks = counter.QuadPart, freq = counter_frequency.QuadPart;

    return ticks / freq * 1000000 + ticks % freq * 1000000 / freq;
}

static uint64_t current_timestamp(void)
{
    LARGE_INTEGER counter;

    QueryPerformanceCounter( &counter );
    return counter_to_timestamp( counter );
}

#define MAX_CALLBACKS 64

static HRESULT unimplemented_v3( const char *method, const void *iface )
{
    FIXME( "%s iface %p stub!\n", method, iface );
    return E_NOTIMPL;
}

struct reading_baseline
{
    GameInputCallbackToken token;
    ULONGLONG serial;
    XINPUT_GAMEPAD state;
};

struct device
{
    IGameInputDevice_v0 IGameInputDevice_v0_iface;
    IGameInputDevice_v3 IGameInputDevice_v3_iface;
    LONG refcount;
    WCHAR path[MAX_PATH];
    struct list entry;

    GameInputDeviceStatus status;
    GameInputDeviceInfo_v0 info_v0;
    struct reading_baseline baseline[MAX_CALLBACKS];
};

static struct device *device_from_IGameInputDevice_v0( IGameInputDevice_v0 *iface )
{
    return CONTAINING_RECORD( iface, struct device, IGameInputDevice_v0_iface );
}

static struct device *device_from_IGameInputDevice_v3( IGameInputDevice_v3 *iface )
{
    return CONTAINING_RECORD( iface, struct device, IGameInputDevice_v3_iface );
}

static HRESULT WINAPI game_input_device_v0_QueryInterface( IGameInputDevice_v0 *iface, REFIID iid, void **out )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );

    TRACE( "device %p, iid %s, out %p.\n", device, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IGameInputDevice_v0 ) || IsEqualGUID( iid, &IID_IUnknown )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IGameInputDevice_v3 )) *out = &device->IGameInputDevice_v3_iface;
    if (*out)
    {
        IGameInputDevice_v0_AddRef( iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI game_input_device_v0_AddRef( IGameInputDevice_v0 *iface )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );
    ULONG ref = InterlockedIncrement( &device->refcount );
    TRACE( "device %p increasing refcount to %lu.\n", device, ref );
    return ref;
}

static ULONG WINAPI game_input_device_v0_Release( IGameInputDevice_v0 *iface )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );
    ULONG ref = InterlockedDecrement( &device->refcount );
    TRACE( "device %p decreasing refcount to %lu.\n", device, ref );
    if (!ref) free( device );
    return ref;
};

static const GameInputDeviceInfo_v0 *WINAPI game_input_device_v0_GetDeviceInfo( IGameInputDevice_v0 *iface )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );
    TRACE( "device %p.\n", device );
    return &device->info_v0;
}

static GameInputDeviceStatus WINAPI game_input_device_v0_GetDeviceStatus( IGameInputDevice_v0 *iface )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );
    GameInputDeviceStatus status;

    EnterCriticalSection( &game_input_cs );
    status = device->status;
    LeaveCriticalSection( &game_input_cs );
    return status;
}

static void WINAPI game_input_device_v0_GetBatteryState( IGameInputDevice_v0 *iface, GameInputBatteryState *state )
{
    FIXME( "device %p, state %p stub!\n", device_from_IGameInputDevice_v0( iface ), state );
}

static HRESULT WINAPI game_input_device_v0_CreateForceFeedbackEffect( IGameInputDevice_v0 *iface, uint32_t index, const GameInputForceFeedbackParams *params,
                                                                  IGameInputForceFeedbackEffect_v0 **effect )
{
    FIXME( "device %p, index %u, params %p, effect %p stub!\n", device_from_IGameInputDevice_v0( iface ), index, params, effect );
    return E_NOTIMPL;
}

static bool WINAPI game_input_device_v0_IsForceFeedbackMotorPoweredOn( IGameInputDevice_v0 *iface, uint32_t index )
{
    FIXME( "device %p, index %u stub!\n", device_from_IGameInputDevice_v0( iface ), index );
    return FALSE;
}

static void WINAPI game_input_device_v0_SetForceFeedbackMotorGain( IGameInputDevice_v0 *iface, uint32_t index, float gain )
{
    FIXME( "device %p, index %u, gain %f stub!\n", device_from_IGameInputDevice_v0( iface ), index, gain );
}

static HRESULT WINAPI game_input_device_v0_SetHapticMotorState( IGameInputDevice_v0 *iface, uint32_t index, const GameInputHapticFeedbackParams *params )
{
    FIXME( "device %p, index %u, params %p stub!\n", device_from_IGameInputDevice_v0( iface ), index, params );
    return E_NOTIMPL;
}

static WORD motor_speed( float intensity )
{
    if (!(intensity > 0.0f)) return 0;
    if (intensity >= 1.0f) return 65535;
    return intensity * 65535.0f + 0.5f;
}

static void WINAPI game_input_device_v0_SetRumbleState( IGameInputDevice_v0 *iface, const GameInputRumbleParams *params )
{
    struct device *device = device_from_IGameInputDevice_v0( iface );
    XINPUT_VIBRATION vibration = {0};

    if (!(game_input_device_v0_GetDeviceStatus( iface ) & GameInputDeviceConnected)) return;
    if (params)
    {
        vibration.wLeftMotorSpeed = motor_speed( params->lowFrequency );
        vibration.wRightMotorSpeed = motor_speed( params->highFrequency );
    }
    xinput_set_state( device->path, &vibration );
}

static void WINAPI game_input_device_v0_SetInputSynchronizationState( IGameInputDevice_v0 *iface, bool enabled )
{
    FIXME( "device %p, enabled %d stub!\n", device_from_IGameInputDevice_v0( iface ), enabled );
}

static void WINAPI game_input_device_v0_SendInputSynchronizationHint( IGameInputDevice_v0 *iface )
{
    FIXME( "device %p stub!\n", device_from_IGameInputDevice_v0( iface ) );
}

static void WINAPI game_input_device_v0_PowerOff( IGameInputDevice_v0 *iface )
{
    FIXME( "device %p stub!\n", device_from_IGameInputDevice_v0( iface ) );
}

static HRESULT WINAPI game_input_device_v0_CreateRawDeviceReport( IGameInputDevice_v0 *iface, uint32_t report_id, GameInputRawDeviceReportKind report_kind,
                                                              IGameInputRawDeviceReport_v0 **report )
{
    FIXME( "device %p, report_id %u, report_kind %#x, report %p stub!\n", device_from_IGameInputDevice_v0( iface ), report_id, report_kind, report );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_device_v0_GetRawDeviceFeature( IGameInputDevice_v0 *iface, uint32_t report_id, IGameInputRawDeviceReport_v0 **report )
{
    FIXME( "device %p, report_id %u, report %p stub!\n", device_from_IGameInputDevice_v0( iface ), report_id, report );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_device_v0_SetRawDeviceFeature( IGameInputDevice_v0 *iface, IGameInputRawDeviceReport_v0 *report )
{
    FIXME( "device %p, report %p stub!\n", device_from_IGameInputDevice_v0( iface ), report );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_device_v0_SendRawDeviceOutput( IGameInputDevice_v0 *iface, IGameInputRawDeviceReport_v0 *report )
{
    FIXME( "device %p, report %p stub!\n", device_from_IGameInputDevice_v0( iface ), report );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_device_v0_SendRawDeviceOutputWithResponse( IGameInputDevice_v0 *iface, IGameInputRawDeviceReport_v0 *request_report,
                                                                        IGameInputRawDeviceReport_v0 **response_report )
{
    FIXME( "device %p, request_report %p, response_report %p stub!\n", device_from_IGameInputDevice_v0( iface ), request_report, response_report );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_device_v0_ExecuteRawDeviceIoControl( IGameInputDevice_v0 *iface, uint32_t control_code, size_t input_buffer_size, const void *input_buffer,
                                                                  size_t output_buffer_size, void *output_buffer, size_t *output_size )
{
    FIXME( "device %p, control_code %u, input_buffer_size %Iu, input_buffer %p, output_buffer_size %Iu, output_buffer %p, output_size %p stub!\n",
           device_from_IGameInputDevice_v0( iface ), control_code, input_buffer_size, input_buffer, output_buffer_size, output_buffer, output_size );
    return E_NOTIMPL;
}

static bool WINAPI game_input_device_v0_AcquireExclusiveRawDeviceAccess( IGameInputDevice_v0 *iface, uint64_t timeout_us )
{
    FIXME( "device %p, timeout_us %I64u stub!\n", device_from_IGameInputDevice_v0( iface ), timeout_us );
    return FALSE;
}

static void WINAPI game_input_device_v0_ReleaseExclusiveRawDeviceAccess( IGameInputDevice_v0 *iface )
{
    FIXME( "device %p stub!\n", device_from_IGameInputDevice_v0( iface ) );
}

static const IGameInputDevice_v0Vtbl game_input_device_v0_vtbl =
{
    game_input_device_v0_QueryInterface,
    game_input_device_v0_AddRef,
    game_input_device_v0_Release,
    game_input_device_v0_GetDeviceInfo,
    game_input_device_v0_GetDeviceStatus,
    game_input_device_v0_GetBatteryState,
    game_input_device_v0_CreateForceFeedbackEffect,
    game_input_device_v0_IsForceFeedbackMotorPoweredOn,
    game_input_device_v0_SetForceFeedbackMotorGain,
    game_input_device_v0_SetHapticMotorState,
    game_input_device_v0_SetRumbleState,
    game_input_device_v0_SetInputSynchronizationState,
    game_input_device_v0_SendInputSynchronizationHint,
    game_input_device_v0_PowerOff,
    game_input_device_v0_CreateRawDeviceReport,
    game_input_device_v0_GetRawDeviceFeature,
    game_input_device_v0_SetRawDeviceFeature,
    game_input_device_v0_SendRawDeviceOutput,
    game_input_device_v0_SendRawDeviceOutputWithResponse,
    game_input_device_v0_ExecuteRawDeviceIoControl,
    game_input_device_v0_AcquireExclusiveRawDeviceAccess,
    game_input_device_v0_ReleaseExclusiveRawDeviceAccess,
};

static HRESULT WINAPI game_input_device_v3_QueryInterface( IGameInputDevice_v3 *iface, REFIID iid, void **out )
{
    return game_input_device_v0_QueryInterface( &device_from_IGameInputDevice_v3( iface )->IGameInputDevice_v0_iface, iid, out );
}

static ULONG WINAPI game_input_device_v3_AddRef( IGameInputDevice_v3 *iface )
{
    return game_input_device_v0_AddRef( &device_from_IGameInputDevice_v3( iface )->IGameInputDevice_v0_iface );
}

static ULONG WINAPI game_input_device_v3_Release( IGameInputDevice_v3 *iface )
{
    return game_input_device_v0_Release( &device_from_IGameInputDevice_v3( iface )->IGameInputDevice_v0_iface );
}

static HRESULT WINAPI game_input_device_v3_GetDeviceInfo( IGameInputDevice_v3 *iface, const GameInputDeviceInfo_v3 **info )
{
    /* v0's partial info doesn't provide the application-local IDs or v3 descriptors. */
    if (!info) return E_POINTER;
    *info = NULL;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_device_v3_GetHapticInfo( IGameInputDevice_v3 *iface, GameInputHapticInfo *info )
{
    if (!info) return E_POINTER;
    memset( info, 0, sizeof(*info) );
    return unimplemented_v3( __func__, iface );
}

static GameInputDeviceStatus WINAPI game_input_device_v3_GetDeviceStatus( IGameInputDevice_v3 *iface )
{
    return game_input_device_v0_GetDeviceStatus( &device_from_IGameInputDevice_v3( iface )->IGameInputDevice_v0_iface );
}

static HRESULT WINAPI game_input_device_v3_CreateForceFeedbackEffect( IGameInputDevice_v3 *iface, uint32_t motor,
        const GameInputForceFeedbackParams *params, IGameInputForceFeedbackEffect_v3 **effect )
{
    if (!effect) return E_POINTER;
    *effect = NULL;
    return unimplemented_v3( __func__, iface );
}

static bool WINAPI game_input_device_v3_IsForceFeedbackMotorPoweredOn( IGameInputDevice_v3 *iface, uint32_t motor )
{
    return false;
}

static void WINAPI game_input_device_v3_SetForceFeedbackMotorGain( IGameInputDevice_v3 *iface, uint32_t motor, float gain )
{
    unimplemented_v3( __func__, iface );
}

static void WINAPI game_input_device_v3_SetRumbleState( IGameInputDevice_v3 *iface, const GameInputRumbleParams *params )
{
    game_input_device_v0_SetRumbleState( &device_from_IGameInputDevice_v3( iface )->IGameInputDevice_v0_iface, params );
}

static HRESULT WINAPI game_input_device_v3_DirectInputEscape( IGameInputDevice_v3 *iface, uint32_t command,
        const void *input, uint32_t in_size, void *output, uint32_t out_size, uint32_t *size )
{
    if (size) *size = 0;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_device_v3_CreateInputMapper( IGameInputDevice_v3 *iface, IGameInputMapper **mapper )
{
    if (!mapper) return E_POINTER;
    *mapper = NULL;
    return unimplemented_v3( __func__, iface );
}

#define DEVICE_EXTRA_COUNT(method) \
static HRESULT WINAPI game_input_device_v3_##method( IGameInputDevice_v3 *iface, GameInputKind kind, uint32_t *count ) \
{ \
    if (!count) return E_POINTER; \
    *count = 0; \
    return unimplemented_v3( __func__, iface ); \
}
#define DEVICE_EXTRA_INDEXES(method) \
static HRESULT WINAPI game_input_device_v3_##method( IGameInputDevice_v3 *iface, GameInputKind kind, uint32_t count, uint8_t *indexes ) \
{ \
    return unimplemented_v3( __func__, iface ); \
}
DEVICE_EXTRA_COUNT(GetExtraAxisCount)
DEVICE_EXTRA_COUNT(GetExtraButtonCount)
DEVICE_EXTRA_INDEXES(GetExtraAxisIndexes)
DEVICE_EXTRA_INDEXES(GetExtraButtonIndexes)
#undef DEVICE_EXTRA_COUNT
#undef DEVICE_EXTRA_INDEXES

static HRESULT WINAPI game_input_device_v3_CreateRawDeviceReport( IGameInputDevice_v3 *iface, uint32_t id,
        GameInputRawDeviceReportKind kind, IGameInputRawDeviceReport_v3 **report )
{
    if (!report) return E_POINTER;
    *report = NULL;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_device_v3_SendRawDeviceOutput( IGameInputDevice_v3 *iface, IGameInputRawDeviceReport_v3 *report )
{
    return unimplemented_v3( __func__, iface );
}

static const IGameInputDevice_v3Vtbl game_input_device_v3_vtbl =
{
    game_input_device_v3_QueryInterface,
    game_input_device_v3_AddRef,
    game_input_device_v3_Release,
    game_input_device_v3_GetDeviceInfo,
    game_input_device_v3_GetHapticInfo,
    game_input_device_v3_GetDeviceStatus,
    game_input_device_v3_CreateForceFeedbackEffect,
    game_input_device_v3_IsForceFeedbackMotorPoweredOn,
    game_input_device_v3_SetForceFeedbackMotorGain,
    game_input_device_v3_SetRumbleState,
    game_input_device_v3_DirectInputEscape,
    game_input_device_v3_CreateInputMapper,
    game_input_device_v3_GetExtraAxisCount,
    game_input_device_v3_GetExtraButtonCount,
    game_input_device_v3_GetExtraAxisIndexes,
    game_input_device_v3_GetExtraButtonIndexes,
    game_input_device_v3_CreateRawDeviceReport,
    game_input_device_v3_SendRawDeviceOutput,
};

static BOOL matches_device_interface( const DEV_OBJECT *object, const GUID *iid )
{
    for (UINT i = 0; i < object->cPropertyCount; i++)
    {
        const DEVPROPERTY *prop = object->pProperties + i;
        if (memcmp( &DEVPKEY_DeviceInterface_ClassGuid, &prop->CompKey.Key, sizeof(prop->CompKey.Key) )) continue;
        return IsEqualGUID( prop->Buffer, iid );
    }

    return FALSE;
}

static struct device *device_create( struct list *devices, const DEV_OBJECT *object )
{
    const WCHAR *device_path = object->pszObjectId;
    PHIDP_PREPARSED_DATA preparsed;
    struct device *device = NULL;
    USHORT rumble_count = 0;
    HIDD_ATTRIBUTES attr;
    HIDP_CAPS caps;
    HANDLE file;
    bool has_rumble;
    NTSTATUS status;

    if (!matches_device_interface( object, &GUID_DEVINTERFACE_WINEXINPUT ) ||
        wcslen( device_path ) >= MAX_PATH)
        return NULL;

    TRACE( "device_path %s\n", debugstr_w( device_path ) );

    file = CreateFileW(device_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;

    if (!HidD_GetAttributes( file, &attr ) || !HidD_GetPreparsedData( file, &preparsed )) goto done;
    status = HidP_GetCaps( preparsed, &caps );
    /* Query the descriptor without copying value caps. A dual-motor report
     * contains two intensity usages, not a single combined capability. */
    has_rumble = HidP_GetSpecificValueCaps( HidP_Output, HID_USAGE_PAGE_HAPTICS, 0, HID_USAGE_HAPTICS_INTENSITY,
                                           NULL, &rumble_count, preparsed ) == HIDP_STATUS_BUFFER_TOO_SMALL && rumble_count >= 2;
    HidD_FreePreparsedData( preparsed );

    if (status != HIDP_STATUS_SUCCESS || caps.UsagePage != HID_USAGE_PAGE_GENERIC || caps.Usage != HID_USAGE_GENERIC_GAMEPAD)
        goto done;

    if (!(device = calloc( 1, sizeof(*device) ))) goto done;
    device->IGameInputDevice_v0_iface.lpVtbl = &game_input_device_v0_vtbl;
    device->IGameInputDevice_v3_iface.lpVtbl = &game_input_device_v3_vtbl;
    device->refcount = 1;
    wcscpy( device->path, device_path );

    device->info_v0.infoSize = sizeof(device->info_v0);
    device->info_v0.vendorId = attr.VendorID;
    device->info_v0.productId = attr.ProductID;
    device->info_v0.revisionNumber = attr.VersionNumber;
    device->info_v0.usage.page = caps.UsagePage;
    device->info_v0.usage.id = caps.Usage;
    device->info_v0.deviceFamily = GameInputFamilyXbox360;
    device->info_v0.capabilities = GameInputDeviceCapabilityNone;
    device->info_v0.supportedInput = GameInputKindGamepad;
    device->info_v0.supportedRumbleMotors = has_rumble ? GameInputRumbleLowFrequency | GameInputRumbleHighFrequency : GameInputRumbleNone;

    list_add_tail( devices, &device->entry );

    TRACE( "created device %p\n", device );
done:
    CloseHandle( file );
    return device;
}

struct device_callback
{
    struct list entry;

    IGameInputDevice_v0 *device;
    GameInputKind input_kind;
    GameInputDeviceStatus status_filter;
    GameInputCallbackToken token;
    bool pending;
    bool stopped;

    void *context;
    GameInputDeviceCallback_v0 callback;
    GameInputDeviceCallback_v3 callback_v3;
    DWORD thread;
};

static void device_callback_notify( struct device_callback *entry, struct device *device, CONDITION_VARIABLE *completed,
                                    GameInputDeviceStatus new_status, GameInputDeviceStatus old_status, uint64_t stamp )
{
    /* dispatch_cs serializes device changes and enumeration. Keep this list node
     * alive while user code runs, but allow other threads to stop the callback. */
    entry->thread = GetCurrentThreadId();
    LeaveCriticalSection( &game_input_cs );
    if (entry->callback_v3)
        entry->callback_v3( entry->token, entry->context, &device->IGameInputDevice_v3_iface, stamp, new_status, old_status );
    else
        entry->callback( entry->token, entry->context, &device->IGameInputDevice_v0_iface, stamp, new_status, old_status );
    EnterCriticalSection( &game_input_cs );
    entry->thread = 0;
    WakeAllConditionVariable( completed );
}

static HRESULT device_callback_create( IGameInputDevice_v0 *device, GameInputKind input_kind, GameInputDeviceStatus status_filter,
                                       void *context, GameInputDeviceCallback_v0 callback, struct device_callback **out )
{
    struct device_callback *entry;

    if (!(entry = calloc( 1, sizeof(*entry) ))) return E_OUTOFMEMORY;
    if ((entry->device = device)) IGameInputDevice_v0_AddRef( entry->device );
    entry->input_kind = input_kind;
    entry->status_filter = status_filter;
    entry->context = context;
    entry->callback = callback;

    *out = entry;
    return S_OK;
}

static void device_callback_destroy( struct device_callback *entry )
{
    list_remove( &entry->entry );
    if (entry->device) IGameInputDevice_v0_Release( entry->device );
    free( entry );
}

struct reading_callback
{
    GameInputCallbackToken token;
    IGameInputDevice_v0 *device;
    GameInputReadingCallback_v0 callback;
    void *context;
    float threshold;
    bool stopped, running;
    ULONGLONG start;
};

struct input_notification
{
    struct list entry;
    IGameInputReading_v0 *reading;
    bool overrun;
    struct device *device;
    GameInputCallbackToken token;
    GameInputDeviceStatus current, previous;
    uint64_t stamp;
};

struct game_input
{
    IGameInput_v0 IGameInput_v0_iface;
    IGameInput_v3 IGameInput_v3_iface;
    LONG refcount;

    HDEVQUERY query;
    HANDLE initialized;
    HRESULT initialization_status;
    struct list devices;
    struct list callbacks;
    CRITICAL_SECTION dispatch_cs;
    CONDITION_VARIABLE completed;
    struct reading_callback readers[MAX_CALLBACKS];
    unsigned int callback_count, reader_count;
    HANDLE report_event;
    PTP_WAIT report_wait;
    ULONGLONG cursor;
    bool dispatching;
    DWORD reader_thread;
    IGameInputDispatcher IGameInputDispatcher_iface;
    ULONG dispatcher_refs;
    HANDLE dispatch_event;
    struct list notifications;
};

static GameInputCallbackToken next_callback_token;

static HANDLE work_event( struct game_input *impl )
{
    return impl->dispatcher_refs ? impl->dispatch_event : impl->report_event;
}

static void release_notification( struct input_notification *item )
{
    if (item->reading) IGameInputReading_v0_Release( item->reading );
    else IGameInputDevice_v0_Release( &item->device->IGameInputDevice_v0_iface );
    free( item );
}

/* Token zero denotes shared readings. They are filtered at delivery, and
 * only discarded as a group when the last reader stops. */
static void discard_notifications( struct game_input *impl, GameInputCallbackToken token )
{
    struct input_notification *item, *next;

    if (!impl->dispatch_event) return;
    LIST_FOR_EACH_ENTRY_SAFE( item, next, &impl->notifications, struct input_notification, entry )
    {
        if (item->token != token) continue;
        list_remove( &item->entry );
        release_notification( item );
    }
    if (impl->dispatcher_refs && list_empty( &impl->notifications ))
    {
        ResetEvent( impl->dispatch_event );
        if (impl->reader_count && xinput_watch_reports( impl->dispatch_event ) > impl->cursor) SetEvent( impl->dispatch_event );
    }
}

static struct game_input *impl_from_v0_IGameInput( IGameInput_v0 *iface )
{
    return CONTAINING_RECORD( iface, struct game_input, IGameInput_v0_iface );
}

static HRESULT WINAPI game_input_v0_QueryInterface( IGameInput_v0 *iface, REFIID iid, void **out )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );

    TRACE( "impl %p, iid %s, out %p.\n", impl, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IGameInput_v0 )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IGameInput_v3 )) *out = &impl->IGameInput_v3_iface;
    if (*out)
    {
        IGameInput_v0_AddRef( iface );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI game_input_v0_AddRef( IGameInput_v0 *iface )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    ULONG ref;

    EnterCriticalSection( &game_input_cs );
    ref = ++impl->refcount;
    LeaveCriticalSection( &game_input_cs );

    TRACE( "impl %p increasing refcount to %lu.\n", impl, ref );

    return ref;
}

static ULONG WINAPI game_input_v0_Release( IGameInput_v0 *iface )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    ULONG ref;

    EnterCriticalSection( &game_input_cs );
    if (!(ref = --impl->refcount))
    {
        game_input = NULL;
        if (impl->reader_count) xinput_watch_reports( NULL );
        if (impl->report_wait) SetThreadpoolWait( impl->report_wait, NULL, NULL );
    }
    LeaveCriticalSection( &game_input_cs );

    TRACE( "impl %p decreasing refcount to %lu.\n", impl, ref );

    if (!ref)
    {
        struct list *ptr;
        unsigned int i;

        if (impl->report_wait)
        {
            WaitForThreadpoolWaitCallbacks( impl->report_wait, TRUE );
            CloseThreadpoolWait( impl->report_wait );
        }
        if (impl->report_event) CloseHandle( impl->report_event );
        if (impl->dispatch_event)
        {
            while ((ptr = list_head( &impl->notifications )))
            {
                list_remove( ptr );
                release_notification( LIST_ENTRY( ptr, struct input_notification, entry ) );
            }
            CloseHandle( impl->dispatch_event );
        }
        for (i = 0; i < MAX_CALLBACKS; ++i)
            if (impl->readers[i].device) IGameInputDevice_v0_Release( impl->readers[i].device );
        DeleteCriticalSection( &impl->dispatch_cs );

        /* Queued notifications check the active query under game_input_cs before using impl. */
        DevCloseObjectQuery( impl->query );
        while ((ptr = list_head( &impl->callbacks )))
            device_callback_destroy( LIST_ENTRY( ptr, struct device_callback, entry ) );

        EnterCriticalSection( &game_input_cs );
        while ((ptr = list_head( &impl->devices )))
        {
            struct device *device = LIST_ENTRY(ptr, struct device, entry);
            device->status = GameInputDeviceNoStatus;
            list_remove( &device->entry );
            IGameInputDevice_v0_Release( &device->IGameInputDevice_v0_iface );
        }
        LeaveCriticalSection( &game_input_cs );

        CloseHandle( impl->initialized );
        free( impl );
    }

    return ref;
}

struct gamepad_reading
{
    IGameInputReading_v0 IGameInputReading_v0_iface;
    IGameInputReading_v3 IGameInputReading_v3_iface;
    LONG refcount;
    IGameInputDevice_v0 *device;
    uint64_t timestamp;
    ULONGLONG serial;
    XINPUT_STATE state;
};

static struct gamepad_reading *reading_from_iface( IGameInputReading_v0 *iface )
{
    return CONTAINING_RECORD( iface, struct gamepad_reading, IGameInputReading_v0_iface );
}

static HRESULT WINAPI reading_QueryInterface( IGameInputReading_v0 *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IGameInputReading_v0 )) *out = iface;
    else if (IsEqualGUID( iid, &IID_IGameInputReading_v3 )) *out = &reading_from_iface( iface )->IGameInputReading_v3_iface;
    else return E_NOINTERFACE;
    IGameInputReading_v0_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI reading_AddRef( IGameInputReading_v0 *iface )
{
    return InterlockedIncrement( &reading_from_iface( iface )->refcount );
}

static ULONG WINAPI reading_Release( IGameInputReading_v0 *iface )
{
    struct gamepad_reading *reading = reading_from_iface( iface );
    ULONG ref = InterlockedDecrement( &reading->refcount );

    if (!ref)
    {
        IGameInputDevice_v0_Release( reading->device );
        free( reading );
    }
    return ref;
}

static GameInputKind WINAPI reading_GetInputKind( IGameInputReading_v0 *iface )
{
    return GameInputKindGamepad;
}

static uint64_t WINAPI reading_GetSequenceNumber( IGameInputReading_v0 *iface, GameInputKind kind )
{
    return kind & GameInputKindGamepad ? reading_from_iface( iface )->state.dwPacketNumber : 0;
}

static uint64_t WINAPI reading_GetTimestamp( IGameInputReading_v0 *iface )
{
    return reading_from_iface( iface )->timestamp;
}

static void WINAPI reading_GetDevice( IGameInputReading_v0 *iface, IGameInputDevice_v0 **out )
{
    if (!out) return;
    *out = reading_from_iface( iface )->device;
    IGameInputDevice_v0_AddRef( *out );
}

static bool WINAPI reading_GetRawReport( IGameInputReading_v0 *iface, IGameInputRawDeviceReport_v0 **out )
{
    if (out) *out = NULL;
    return false;
}

/* This is a mapped gamepad reading, not a raw HID, keyboard or mouse reading. */
#define READING_COUNT(method) static uint32_t WINAPI reading_##method( IGameInputReading_v0 *iface ) { return 0; }
#define READING_ARRAY(method, type) static uint32_t WINAPI reading_##method( IGameInputReading_v0 *iface, uint32_t count, type *out ) { return 0; }
#define READING_OTHER(method, type) static bool WINAPI reading_##method( IGameInputReading_v0 *iface, type *out ) { return false; }
READING_COUNT(GetControllerAxisCount)
READING_ARRAY(GetControllerAxisState, float)
READING_COUNT(GetControllerButtonCount)
READING_ARRAY(GetControllerButtonState, bool)
READING_COUNT(GetControllerSwitchCount)
READING_ARRAY(GetControllerSwitchState, GameInputSwitchPosition)
READING_COUNT(GetKeyCount)
READING_ARRAY(GetKeyState, GameInputKeyState)
READING_OTHER(GetMouseState, GameInputMouseState_v0)
READING_COUNT(GetTouchCount)
READING_ARRAY(GetTouchState, GameInputTouchState)
READING_OTHER(GetMotionState, GameInputMotionState)
READING_OTHER(GetArcadeStickState, GameInputArcadeStickState)
READING_OTHER(GetFlightStickState, GameInputFlightStickState)
READING_OTHER(GetRacingWheelState, GameInputRacingWheelState)
READING_OTHER(GetUiNavigationState, GameInputUiNavigationState)
#undef READING_OTHER
#undef READING_ARRAY
#undef READING_COUNT

static float normalize_axis( SHORT value )
{
    return value < 0 ? value / 32768.0f : value / 32767.0f;
}

static bool WINAPI reading_GetGamepadState( IGameInputReading_v0 *iface, GameInputGamepadState *out )
{
    static const struct { WORD xinput; GameInputGamepadButtons gameinput; } buttons[] =
    {
        { XINPUT_GAMEPAD_DPAD_UP, GameInputGamepadDPadUp },
        { XINPUT_GAMEPAD_DPAD_DOWN, GameInputGamepadDPadDown },
        { XINPUT_GAMEPAD_DPAD_LEFT, GameInputGamepadDPadLeft },
        { XINPUT_GAMEPAD_DPAD_RIGHT, GameInputGamepadDPadRight },
        { XINPUT_GAMEPAD_START, GameInputGamepadMenu },
        { XINPUT_GAMEPAD_BACK, GameInputGamepadView },
        { XINPUT_GAMEPAD_LEFT_THUMB, GameInputGamepadLeftThumbstick },
        { XINPUT_GAMEPAD_RIGHT_THUMB, GameInputGamepadRightThumbstick },
        { XINPUT_GAMEPAD_LEFT_SHOULDER, GameInputGamepadLeftShoulder },
        { XINPUT_GAMEPAD_RIGHT_SHOULDER, GameInputGamepadRightShoulder },
        { XINPUT_GAMEPAD_A, GameInputGamepadA },
        { XINPUT_GAMEPAD_B, GameInputGamepadB },
        { XINPUT_GAMEPAD_X, GameInputGamepadX },
        { XINPUT_GAMEPAD_Y, GameInputGamepadY },
    };
    const XINPUT_GAMEPAD *state = &reading_from_iface( iface )->state.Gamepad;
    unsigned int i;

    if (!out) return false;
    TRACE( "gamepad reading %p.\n", iface );
    out->buttons = GameInputGamepadNone;
    for (i = 0; i < ARRAY_SIZE(buttons); ++i)
        if (state->wButtons & buttons[i].xinput) out->buttons |= buttons[i].gameinput;
    out->leftTrigger = state->bLeftTrigger / 255.0f;
    out->rightTrigger = state->bRightTrigger / 255.0f;
    out->leftThumbstickX = normalize_axis( state->sThumbLX );
    out->leftThumbstickY = normalize_axis( state->sThumbLY );
    out->rightThumbstickX = normalize_axis( state->sThumbRX );
    out->rightThumbstickY = normalize_axis( state->sThumbRY );
    return true;
}

static const IGameInputReading_v0Vtbl reading_vtbl =
{
    reading_QueryInterface,
    reading_AddRef,
    reading_Release,
    reading_GetInputKind,
    reading_GetSequenceNumber,
    reading_GetTimestamp,
    reading_GetDevice,
    reading_GetRawReport,
    reading_GetControllerAxisCount,
    reading_GetControllerAxisState,
    reading_GetControllerButtonCount,
    reading_GetControllerButtonState,
    reading_GetControllerSwitchCount,
    reading_GetControllerSwitchState,
    reading_GetKeyCount,
    reading_GetKeyState,
    reading_GetMouseState,
    reading_GetTouchCount,
    reading_GetTouchState,
    reading_GetMotionState,
    reading_GetArcadeStickState,
    reading_GetFlightStickState,
    reading_GetGamepadState,
    reading_GetRacingWheelState,
    reading_GetUiNavigationState,
};

static struct gamepad_reading *reading_from_v3_iface( IGameInputReading_v3 *iface )
{
    return CONTAINING_RECORD( iface, struct gamepad_reading, IGameInputReading_v3_iface );
}

static HRESULT WINAPI reading_v3_QueryInterface( IGameInputReading_v3 *iface, REFIID iid, void **out )
{
    return reading_QueryInterface( &reading_from_v3_iface( iface )->IGameInputReading_v0_iface, iid, out );
}

static ULONG WINAPI reading_v3_AddRef( IGameInputReading_v3 *iface )
{
    return reading_AddRef( &reading_from_v3_iface( iface )->IGameInputReading_v0_iface );
}

static ULONG WINAPI reading_v3_Release( IGameInputReading_v3 *iface )
{
    return reading_Release( &reading_from_v3_iface( iface )->IGameInputReading_v0_iface );
}

static GameInputKind WINAPI reading_v3_GetInputKind( IGameInputReading_v3 *iface )
{
    return GameInputKindGamepad;
}

static uint64_t WINAPI reading_v3_GetTimestamp( IGameInputReading_v3 *iface )
{
    return reading_from_v3_iface( iface )->timestamp;
}

static void WINAPI reading_v3_GetDevice( IGameInputReading_v3 *iface, IGameInputDevice_v3 **out )
{
    struct device *device = device_from_IGameInputDevice_v0( reading_from_v3_iface( iface )->device );

    if (!out) return;
    *out = &device->IGameInputDevice_v3_iface;
    IGameInputDevice_v3_AddRef( *out );
}

/* A mapped XInput report does not contain any of these input kinds. */
#define READING_COUNT(method) static uint32_t WINAPI reading_v3_##method( IGameInputReading_v3 *iface ) { return 0; }
#define READING_ARRAY(method, type) static uint32_t WINAPI reading_v3_##method( IGameInputReading_v3 *iface, uint32_t count, type *out ) { return 0; }
#define READING_OTHER(method, type) static bool WINAPI reading_v3_##method( IGameInputReading_v3 *iface, type *out ) { return false; }
READING_COUNT(GetControllerAxisCount)
READING_ARRAY(GetControllerAxisState, float)
READING_COUNT(GetControllerButtonCount)
READING_ARRAY(GetControllerButtonState, bool)
READING_COUNT(GetControllerSwitchCount)
READING_ARRAY(GetControllerSwitchState, GameInputSwitchPosition)
READING_COUNT(GetKeyCount)
READING_ARRAY(GetKeyState, GameInputKeyState)
READING_OTHER(GetMouseState, GameInputMouseState_v3)
READING_OTHER(GetSensorsState, GameInputSensorsState)
READING_OTHER(GetArcadeStickState, GameInputArcadeStickState)
READING_OTHER(GetFlightStickState, GameInputFlightStickState)
READING_OTHER(GetRacingWheelState, GameInputRacingWheelState)
#undef READING_OTHER
#undef READING_ARRAY
#undef READING_COUNT

static bool WINAPI reading_v3_GetGamepadState( IGameInputReading_v3 *iface, GameInputGamepadState *out )
{
    return reading_GetGamepadState( &reading_from_v3_iface( iface )->IGameInputReading_v0_iface, out );
}

static bool WINAPI reading_v3_GetRawReport( IGameInputReading_v3 *iface, IGameInputRawDeviceReport_v3 **out )
{
    if (out) *out = NULL;
    return false;
}

static const IGameInputReading_v3Vtbl reading_v3_vtbl =
{
    reading_v3_QueryInterface,
    reading_v3_AddRef,
    reading_v3_Release,
    reading_v3_GetInputKind,
    reading_v3_GetTimestamp,
    reading_v3_GetDevice,
    reading_v3_GetControllerAxisCount,
    reading_v3_GetControllerAxisState,
    reading_v3_GetControllerButtonCount,
    reading_v3_GetControllerButtonState,
    reading_v3_GetControllerSwitchCount,
    reading_v3_GetControllerSwitchState,
    reading_v3_GetKeyCount,
    reading_v3_GetKeyState,
    reading_v3_GetMouseState,
    reading_v3_GetSensorsState,
    reading_v3_GetArcadeStickState,
    reading_v3_GetFlightStickState,
    reading_v3_GetGamepadState,
    reading_v3_GetRacingWheelState,
    reading_v3_GetRawReport,
};

static uint64_t WINAPI game_input_v0_GetCurrentTimestamp( IGameInput_v0 *iface )
{
    return current_timestamp();
}

static bool matches_reading_device( const struct device *device, const void *filter, bool filter_v3 )
{
    /* Compare interface addresses from our list, never dereference the caller's filter. */
    return !filter || (filter_v3 ? &device->IGameInputDevice_v3_iface == filter : &device->IGameInputDevice_v0_iface == filter);
}

static HRESULT get_gamepad_reading( IGameInput_v0 *iface, GameInputKind input_kind, const void *device_iface, bool filter_v3,
                                     ULONGLONG cursor, bool previous, bool *overrun, IGameInputReading_v0 **reading )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    struct device *device, *found = NULL, *storage[XUSER_MAX_COUNT], **devices = storage;
    LARGE_INTEGER sample_time, selected_time = {0};
    ULONGLONG serial, selected = 0, discarded = 0;
    XINPUT_STATE sample, selected_state;
    struct gamepad_reading *result;
    size_t i = 0, count = 0;
    DWORD status;
    HRESULT hr = GAMEINPUT_E_READING_NOT_FOUND;

    if (!reading) return E_POINTER;
    *reading = NULL;
    if (!(input_kind & GameInputKindGamepad)) return E_NOTIMPL;

    EnterCriticalSection( &game_input_cs );
    LIST_FOR_EACH_ENTRY( device, &impl->devices, struct device, entry )
        if (device->status & GameInputDeviceConnected && matches_reading_device( device, device_iface, filter_v3 )) ++count;
    if (count > ARRAY_SIZE(storage) && !(devices = calloc( count, sizeof(*devices) )))
    {
        LeaveCriticalSection( &game_input_cs );
        return E_OUTOFMEMORY;
    }
    LIST_FOR_EACH_ENTRY( device, &impl->devices, struct device, entry )
    {
        if (!(device->status & GameInputDeviceConnected) || !matches_reading_device( device, device_iface, filter_v3 )) continue;
        IGameInputDevice_v0_AddRef( &device->IGameInputDevice_v0_iface );
        devices[i++] = device;
    }
    LeaveCriticalSection( &game_input_cs );

    if (!count && device_iface) hr = GAMEINPUT_E_DEVICE_DISCONNECTED;
    for (i = 0; i < count; ++i)
    {
        device = devices[i];
        serial = cursor;
        status = xinput_get_reading( device->path, &sample, &sample_time, &serial, previous );
        if (status == ERROR_DEVICE_NOT_CONNECTED ||
            !(game_input_device_v0_GetDeviceStatus( &device->IGameInputDevice_v0_iface ) & GameInputDeviceConnected))
        {
            if (device_iface) hr = GAMEINPUT_E_DEVICE_DISCONNECTED;
            continue;
        }
        if (status == ERROR_INVALID_DATA || (status == ERROR_MORE_DATA && !overrun))
        {
            if (previous && serial < cursor)
            {
                if (serial > discarded) discarded = serial;
                continue;
            }
            hr = GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
            goto done;
        }
        if ((!status || status == ERROR_MORE_DATA) && (!found || (cursor && !previous ? serial < selected : serial > selected)))
        {
            if (overrun) *overrun = status == ERROR_MORE_DATA;
            found = device;
            selected = serial;
            selected_time = sample_time;
            selected_state = sample;
        }
    }

    if (discarded > selected)
    {
        hr = GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
        goto done;
    }
    if (!found) goto done;
    if (!(result = malloc( sizeof(*result) ))) hr = E_OUTOFMEMORY;
    else
    {
        result->IGameInputReading_v0_iface.lpVtbl = &reading_vtbl;
        result->IGameInputReading_v3_iface.lpVtbl = &reading_v3_vtbl;
        result->refcount = 1;
        result->device = &found->IGameInputDevice_v0_iface;
        IGameInputDevice_v0_AddRef( result->device );
        result->serial = selected;
        result->timestamp = counter_to_timestamp( selected_time );
        result->state = selected_state;
        *reading = &result->IGameInputReading_v0_iface;
        hr = S_OK;
    }
done:
    for (i = 0; i < count; ++i) IGameInputDevice_v0_Release( &devices[i]->IGameInputDevice_v0_iface );
    if (devices != storage) free( devices );
    return hr;
}

static HRESULT WINAPI game_input_v0_GetCurrentReading( IGameInput_v0 *iface, GameInputKind input_kind,
                                                       IGameInputDevice_v0 *device_iface, IGameInputReading_v0 **reading )
{
    HRESULT hr = get_gamepad_reading( iface, input_kind, device_iface, false, 0, false, NULL, reading );
    TRACE( "kind %#x, hr %#lx.\n", input_kind, hr );
    return hr;
}

static HRESULT get_adjacent_reading( IGameInput_v0 *iface, IGameInputReading_v0 *reference, GameInputKind kind,
                                     IGameInputDevice_v0 *device, bool previous, IGameInputReading_v0 **reading )
{
    if (!reading) return E_POINTER;
    if (!reference || reference->lpVtbl != &reading_vtbl)
    {
        *reading = NULL;
        return E_INVALIDARG;
    }
    return get_gamepad_reading( iface, kind, device, false, reading_from_iface( reference )->serial, previous, NULL, reading );
}

static HRESULT WINAPI game_input_v0_GetNextReading( IGameInput_v0 *iface, IGameInputReading_v0 *reference_reading, GameInputKind input_kind,
                                                    IGameInputDevice_v0 *device_iface, IGameInputReading_v0 **reading )
{
    HRESULT hr = get_adjacent_reading( iface, reference_reading, input_kind, device_iface, false, reading );
    TRACE( "kind %#x, hr %#lx.\n", input_kind, hr );
    return hr;
}

static HRESULT WINAPI game_input_v0_GetPreviousReading( IGameInput_v0 *iface, IGameInputReading_v0 *reference_reading,
                                                        GameInputKind input_kind, IGameInputDevice_v0 *device,
                                                        IGameInputReading_v0 **reading )
{
    HRESULT hr = get_adjacent_reading( iface, reference_reading, input_kind, device, true, reading );
    TRACE( "kind %#x, hr %#lx.\n", input_kind, hr );
    return hr;
}

static HRESULT WINAPI game_input_v0_GetTemporalReading( IGameInput_v0 *iface, uint64_t timestamp, IGameInputDevice_v0 *device, IGameInputReading_v0 **reading )
{
    FIXME( "impl %p, timestamp %I64u, device %p, reading %p stub!\n", impl_from_v0_IGameInput( iface ), timestamp, device, reading );
    return E_NOTIMPL;
}

static bool axis_changed( float a, float b, float threshold )
{
    return a != b && (a > b ? a - b : b - a) >= threshold;
}

static bool gamepad_changed( const XINPUT_GAMEPAD *a, const XINPUT_GAMEPAD *b, float threshold )
{
    return ((a->wButtons ^ b->wButtons) & 0xf3ff) ||
           axis_changed( a->bLeftTrigger / 255.0f, b->bLeftTrigger / 255.0f, threshold ) ||
           axis_changed( a->bRightTrigger / 255.0f, b->bRightTrigger / 255.0f, threshold ) ||
           axis_changed( normalize_axis( a->sThumbLX ), normalize_axis( b->sThumbLX ), threshold ) ||
           axis_changed( normalize_axis( a->sThumbLY ), normalize_axis( b->sThumbLY ), threshold ) ||
           axis_changed( normalize_axis( a->sThumbRX ), normalize_axis( b->sThumbRX ), threshold ) ||
           axis_changed( normalize_axis( a->sThumbRY ), normalize_axis( b->sThumbRY ), threshold );
}

/* dispatch_cs serializes delivery with device notifications. Drop the state
 * lock across application code so Stop and timed Unregister can make progress. */
static void dispatch_reading( struct game_input *impl, struct gamepad_reading *reading, bool overrun )
{
    struct device *device = device_from_IGameInputDevice_v0( reading->device );
    unsigned int i;

    for (i = 0; i < MAX_CALLBACKS; ++i)
    {
        struct reading_callback *entry = &impl->readers[i];
        struct reading_baseline *last = &device->baseline[i];

        if (!entry->token || entry->stopped || reading->serial <= entry->start) continue;
        if (entry->device && entry->device != reading->device) continue;
        if (last->token != entry->token)
        {
            memset( last, 0, sizeof(*last) );
            last->token = entry->token;
        }
        if (reading->serial <= last->serial) continue;
        if (!overrun && !gamepad_changed( &last->state, &reading->state.Gamepad, entry->threshold )) continue;
        last->state = reading->state.Gamepad;
        last->serial = reading->serial;
        entry->running = true;
        impl->reader_thread = GetCurrentThreadId();
        LeaveCriticalSection( &game_input_cs );
        entry->callback( entry->token, entry->context, &reading->IGameInputReading_v0_iface, overrun );
        EnterCriticalSection( &game_input_cs );
        impl->reader_thread = 0;
        entry->running = false;
        WakeAllConditionVariable( &impl->completed );
    }
}

static struct device_callback *find_callback( struct game_input *impl, GameInputCallbackToken token );

static bool notifications_pending( struct game_input *impl )
{
    return impl->dispatch_event && !list_empty( &impl->notifications );
}

static HRESULT next_report( struct game_input *impl, ULONGLONG fence, bool *overrun, IGameInputReading_v0 **reading )
{
    HRESULT hr;

    hr = get_gamepad_reading( &impl->IGameInput_v0_iface, GameInputKindGamepad, NULL, false,
                              impl->cursor, false, overrun, reading );
    if (FAILED(hr)) return hr;
    if (reading_from_iface( *reading )->serial > fence)
    {
        IGameInputReading_v0_Release( *reading );
        return GAMEINPUT_E_READING_NOT_FOUND;
    }
    impl->cursor = reading_from_iface( *reading )->serial;
    return S_OK;
}

/* Only materialize the bounded history preceding a device transition. A
 * disconnect can remove the path before the application next calls Dispatch. */
static HRESULT queue_prior_reports( struct game_input *impl )
{
    struct input_notification *item;
    ULONGLONG fence;
    HRESULT hr;

    if (!impl->reader_count || (!impl->dispatcher_refs && !notifications_pending( impl ))) return S_OK;
    fence = xinput_watch_reports( work_event( impl ) );
    while (impl->cursor < fence)
    {
        if (!(item = calloc( 1, sizeof(*item) ))) return E_OUTOFMEMORY;
        if (FAILED(hr = next_report( impl, fence, &item->overrun, &item->reading )))
        {
            free( item );
            return hr == GAMEINPUT_E_READING_NOT_FOUND ? S_OK : hr;
        }
        list_add_tail( &impl->notifications, &item->entry );
        SetEvent( work_event( impl ) );
    }
    return S_OK;
}

/* Both dispatch modes consume the same notification FIFO and XInput history.
 * dispatch_cs serializes callback delivery; game_input_cs protects the queue. */
static bool dispatch_work( struct game_input *impl, bool manual, uint64_t quota_us )
{
    uint64_t start = manual ? current_timestamp() : 0;
    ULONGLONG fence, observed;
    unsigned int budget = 64;
    bool more;

    if (impl->dispatching || manual != !!impl->dispatcher_refs) return false;
    impl->dispatching = true;
    /* A report arriving while we scan multiple devices must not overtake a
     * report for a device already scanned. New arrivals get another pass. */
    observed = fence = impl->reader_count ? xinput_watch_reports( work_event( impl ) ) : 0;
    while (impl->refcount > 1 && manual == !!impl->dispatcher_refs)
    {
        if (notifications_pending( impl ))
        {
            struct input_notification *item = LIST_ENTRY( list_head( &impl->notifications ), struct input_notification, entry );
            struct device_callback *entry;

            list_remove( &item->entry );
            if (item->reading) dispatch_reading( impl, reading_from_iface( item->reading ), item->overrun );
            else if ((entry = find_callback( impl, item->token )) && !entry->stopped)
                device_callback_notify( entry, item->device, &impl->completed, item->current, item->previous, item->stamp );
            release_notification( item );
        }
        else if (impl->reader_count && impl->cursor < fence)
        {
            IGameInputReading_v0 *reading;
            bool overrun = false;

            if (FAILED(next_report( impl, fence, &overrun, &reading )))
            {
                fence = 0;
                break;
            }
            dispatch_reading( impl, reading_from_iface( reading ), overrun );
            IGameInputReading_v0_Release( reading );
        }
        else break;
        if (manual ? current_timestamp() - start >= quota_us : !--budget) break;
    }
    impl->dispatching = false;
    more = notifications_pending( impl ) || (impl->reader_count && impl->cursor < fence);
    if (manual && impl->dispatcher_refs && !more)
    {
        /* Discard wakeups for work consumed reentrantly. Reset before sampling
         * again so a racing XInput report cannot lose its wakeup. */
        ResetEvent( impl->dispatch_event );
        if (impl->reader_count && xinput_watch_reports( impl->dispatch_event ) > max( observed, impl->cursor )) more = true;
    }
    if (more) SetEvent( work_event( impl ) );
    if (!impl->dispatcher_refs && (impl->reader_count || more) && impl->refcount > 1)
        SetThreadpoolWait( impl->report_wait, impl->report_event, NULL );
    return more;
}

static void CALLBACK reports_ready( TP_CALLBACK_INSTANCE *instance, void *context, TP_WAIT *wait, TP_WAIT_RESULT result )
{
    struct game_input *impl = context;

    EnterCriticalSection( &game_input_cs );
    if (game_input != impl || impl->dispatcher_refs || impl->dispatching)
    {
        LeaveCriticalSection( &game_input_cs );
        return;
    }
    ++impl->refcount;
    LeaveCriticalSection( &game_input_cs );
    DisassociateCurrentThreadFromCallback( instance ); /* May release the final reference below. */
    EnterCriticalSection( &impl->dispatch_cs );
    EnterCriticalSection( &game_input_cs );
    dispatch_work( impl, false, 0 );
    LeaveCriticalSection( &game_input_cs );
    LeaveCriticalSection( &impl->dispatch_cs );
    IGameInput_v0_Release( &impl->IGameInput_v0_iface );
}

static HRESULT ensure_worker( struct game_input *impl )
{
    if (!impl->report_event && !(impl->report_event = CreateEventW( NULL, FALSE, FALSE, NULL ))) return HRESULT_FROM_WIN32( GetLastError() );
    if (!impl->report_wait && !(impl->report_wait = CreateThreadpoolWait( reports_ready, impl, NULL ))) return HRESULT_FROM_WIN32( GetLastError() );
    return S_OK;
}

static HRESULT WINAPI game_input_v0_RegisterReadingCallback( IGameInput_v0 *iface, IGameInputDevice_v0 *device, GameInputKind input_kind, float analog_threshold,
                                                             void *context, GameInputReadingCallback_v0 callback, GameInputCallbackToken *token )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    struct reading_callback *entry;
    struct device *pad;
    unsigned int i;
    HRESULT hr = S_OK;

    if (token) *token = 0;
    if (!callback || !input_kind || !(analog_threshold >= 0 && analog_threshold <= 1)) return E_INVALIDARG;
    if (!(input_kind & GameInputKindGamepad)) return E_NOTIMPL;
    EnterCriticalSection( &game_input_cs );
    if (impl->callback_count >= MAX_CALLBACKS) hr = HRESULT_FROM_WIN32( ERROR_NO_SYSTEM_RESOURCES );
    else hr = ensure_worker( impl );
    if (FAILED(hr)) goto done;

    for (i = 0; i < MAX_CALLBACKS && impl->readers[i].token; ++i) {}
    entry = &impl->readers[i];
    if ((entry->device = device)) IGameInputDevice_v0_AddRef( device );
    entry->context = context;
    entry->callback = callback;
    entry->threshold = analog_threshold;
    entry->token = ++next_callback_token;
    if (!entry->token) entry->token = ++next_callback_token;
    if (token) *token = entry->token;
    entry->start = xinput_watch_reports( work_event( impl ) );
    /* A registration observes changes only, not a held button or a replay of
     * the backlog accumulated for another registration. */
    LIST_FOR_EACH_ENTRY( pad, &impl->devices, struct device, entry )
    {
        struct reading_baseline *last = &pad->baseline[i];
        LARGE_INTEGER time;
        XINPUT_STATE state;
        ULONGLONG serial = entry->start + 1;

        if (device && device != &pad->IGameInputDevice_v0_iface) continue;
        if (xinput_get_reading( pad->path, &state, &time, &serial, TRUE )) continue;
        last->token = entry->token;
        last->state = state.Gamepad;
        last->serial = serial;
    }
    ++impl->callback_count;
    if (!impl->reader_count++)
    {
        impl->cursor = entry->start;
        if (!impl->dispatching && !impl->dispatcher_refs) SetThreadpoolWait( impl->report_wait, impl->report_event, NULL );
    }
done:
    LeaveCriticalSection( &game_input_cs );
    return hr;
}

static struct device_callback *find_callback( struct game_input *impl, GameInputCallbackToken token )
{
    struct device_callback *entry;

    LIST_FOR_EACH_ENTRY( entry, &impl->callbacks, struct device_callback, entry )
        if (entry->token == token) return entry;
    return NULL;
}

/* Snapshot the transition, not the registration pointer: a client can
 * unregister before it next calls Dispatch. Blocking enumeration stays inline. */
static HRESULT notify_device( struct game_input *impl, struct device_callback *entry, struct device *device,
                              GameInputDeviceStatus current, GameInputDeviceStatus previous, bool blocking )
{
    struct input_notification *item;

    if (entry->stopped || entry->pending || (entry->device && entry->device != &device->IGameInputDevice_v0_iface) ||
        !(entry->input_kind & GameInputKindGamepad) || !(entry->status_filter & (current ^ previous))) return S_OK;
    if (blocking || (!impl->dispatcher_refs && !notifications_pending( impl )))
    {
        device_callback_notify( entry, device, &impl->completed, current, previous, current_timestamp() );
        return S_OK;
    }
    if (!(item = calloc( 1, sizeof(*item) ))) return E_OUTOFMEMORY;
    item->device = device;
    IGameInputDevice_v0_AddRef( &device->IGameInputDevice_v0_iface );
    item->token = entry->token;
    item->current = current;
    item->previous = previous;
    item->stamp = current_timestamp();
    list_add_tail( &impl->notifications, &item->entry );
    SetEvent( work_event( impl ) );
    return S_OK;
}

static HRESULT enumerate_callback_devices( struct game_input *impl, struct device_callback *entry, bool blocking )
{
    struct device *device;
    HRESULT hr;

    if (!blocking && FAILED(hr = queue_prior_reports( impl ))) return hr;
    LIST_FOR_EACH_ENTRY( device, &impl->devices, struct device, entry )
        if (FAILED(hr = notify_device( impl, entry, device, device->status, GameInputDeviceNoStatus, blocking ))) return hr;
    return S_OK;
}

struct callback_enumeration
{
    struct game_input *impl;
    GameInputCallbackToken token;
};

static void CALLBACK enumerate_devices_async( TP_CALLBACK_INSTANCE *instance, void *context )
{
    struct callback_enumeration *enumeration = context;
    struct game_input *impl = enumeration->impl;
    struct device_callback *entry;

    EnterCriticalSection( &impl->dispatch_cs );
    EnterCriticalSection( &game_input_cs );
    if ((entry = find_callback( impl, enumeration->token )))
    {
        entry->pending = false;
        if (FAILED(enumerate_callback_devices( impl, entry, false ))) ERR( "Failed to queue device enumeration.\n" );
    }
    LeaveCriticalSection( &game_input_cs );
    LeaveCriticalSection( &impl->dispatch_cs );
    free( enumeration );
    IGameInput_v0_Release( &impl->IGameInput_v0_iface );
}

static HRESULT register_device_callback( IGameInput_v0 *iface, IGameInputDevice_v0 *device_iface, GameInputKind input_kind,
        GameInputDeviceStatus status_filter, GameInputEnumerationKind enumeration_kind, void *context,
        GameInputDeviceCallback_v0 callback, GameInputDeviceCallback_v3 callback_v3, GameInputCallbackToken *token )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    struct callback_enumeration *enumeration = NULL;
    struct device_callback *entry;
    HRESULT hr;

    TRACE( "impl %p device_iface %p input_kind %#x status_filter %#x enumeration_kind %#x, context %p callback %p v3 %p token %p.\n",
           impl, device_iface, input_kind, status_filter, enumeration_kind, context, callback, callback_v3, token );

    if (token) *token = 0;
    if ((!callback && !callback_v3) || (enumeration_kind != GameInputNoEnumeration && enumeration_kind != GameInputBlockingEnumeration &&
                      enumeration_kind != GameInputAsyncEnumeration)) return E_INVALIDARG;
    if (enumeration_kind == GameInputAsyncEnumeration && !(enumeration = malloc( sizeof(*enumeration) ))) return E_OUTOFMEMORY;
    if (FAILED(hr = device_callback_create( device_iface, input_kind, status_filter, context, callback, &entry )))
    {
        free( enumeration );
        return hr;
    }

    entry->callback_v3 = callback_v3;
    if (enumeration_kind == GameInputBlockingEnumeration) EnterCriticalSection( &impl->dispatch_cs );
    EnterCriticalSection( &game_input_cs );
    if (impl->callback_count >= MAX_CALLBACKS)
    {
        LeaveCriticalSection( &game_input_cs );
        if (enumeration_kind == GameInputBlockingEnumeration) LeaveCriticalSection( &impl->dispatch_cs );
        if (entry->device) IGameInputDevice_v0_Release( entry->device );
        free( entry );
        free( enumeration );
        return HRESULT_FROM_WIN32( ERROR_NO_SYSTEM_RESOURCES );
    }
    ++impl->callback_count;
    entry->token = ++next_callback_token;
    if (!entry->token) entry->token = ++next_callback_token;
    list_add_tail( &impl->callbacks, &entry->entry );
    if (token) *token = entry->token;
    if (enumeration && impl->dispatcher_refs)
    {
        free( enumeration );
        if (FAILED(hr = enumerate_callback_devices( impl, entry, false )))
        {
            discard_notifications( impl, entry->token );
            --impl->callback_count;
            device_callback_destroy( entry );
            if (token) *token = 0;
        }
    }
    else if (enumeration)
    {
        enumeration->impl = impl;
        enumeration->token = entry->token;
        entry->pending = true;
        ++impl->refcount; /* Transferred to the worker if queued. */
        if (!TrySubmitThreadpoolCallback( enumerate_devices_async, enumeration, NULL ))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            --impl->refcount;
            --impl->callback_count;
            device_callback_destroy( entry );
            free( enumeration );
            if (token) *token = 0;
        }
    }
    else if (enumeration_kind == GameInputBlockingEnumeration)
    {
        ++impl->refcount;
        enumerate_callback_devices( impl, entry, true );
        LeaveCriticalSection( &game_input_cs );
        LeaveCriticalSection( &impl->dispatch_cs );
        IGameInput_v0_Release( iface );
        return S_OK;
    }
    LeaveCriticalSection( &game_input_cs );
    return hr;
}

static HRESULT WINAPI game_input_v0_RegisterDeviceCallback( IGameInput_v0 *iface, IGameInputDevice_v0 *device,
        GameInputKind kind, GameInputDeviceStatus filter, GameInputEnumerationKind enumeration, void *context,
        GameInputDeviceCallback_v0 callback, GameInputCallbackToken *token )
{
    return register_device_callback( iface, device, kind, filter, enumeration, context, callback, NULL, token );
}

static HRESULT WINAPI game_input_v0_RegisterSystemButtonCallback( IGameInput_v0 *iface, IGameInputDevice_v0 *device,
                                                                  GameInputSystemButtons button_filter, void *context,
                                                                  GameInputSystemButtonCallback_v0 callback, GameInputCallbackToken *token )
{
    FIXME( "impl %p, device %p, button_filter %#x, context %p, callback %p, token %p stub!\n",
           impl_from_v0_IGameInput( iface ), device, button_filter, context, callback, token );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_RegisterKeyboardLayoutCallback( IGameInput_v0 *iface, IGameInputDevice_v0 *device, void *context,
                                                                    GameInputKeyboardLayoutCallback_v0 callback, GameInputCallbackToken *token )
{
    FIXME( "impl %p, device %p, context %p, callback %p, token %p stub!\n",
           impl_from_v0_IGameInput( iface ), device, context, callback, token );
    return E_NOTIMPL;
}

static struct reading_callback *stop_reader( struct game_input *impl, GameInputCallbackToken token )
{
    unsigned int i;

    if (!token) return NULL;
    for (i = 0; i < MAX_CALLBACKS; ++i)
    {
        struct reading_callback *entry = &impl->readers[i];
        if (entry->token != token) continue;
        if (!entry->stopped && !--impl->reader_count)
        {
            xinput_watch_reports( NULL );
            discard_notifications( impl, 0 );
            if (!notifications_pending( impl )) SetThreadpoolWait( impl->report_wait, NULL, NULL );
        }
        entry->stopped = true;
        return entry;
    }
    return NULL;
}

static void WINAPI game_input_v0_StopCallback( IGameInput_v0 *iface, GameInputCallbackToken token )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    struct device_callback *entry;

    EnterCriticalSection( &game_input_cs );
    if ((entry = find_callback( impl, token )))
    {
        entry->stopped = true;
        discard_notifications( impl, token );
    }
    else stop_reader( impl, token );
    LeaveCriticalSection( &game_input_cs );
}

static bool wait_for_callback( struct game_input *impl, uint64_t start, uint64_t timeout_us )
{
    uint64_t elapsed = current_timestamp() - start;
    DWORD timeout = INFINITE;

    if (elapsed >= timeout_us) return false;
    if (timeout_us != UINT64_MAX && (timeout_us - elapsed) / 1000 < INFINITE - 1)
        timeout = (timeout_us - elapsed + 999) / 1000;
    return SleepConditionVariableCS( &impl->completed, &game_input_cs, timeout );
}

static bool WINAPI game_input_v0_UnregisterCallback( IGameInput_v0 *iface, GameInputCallbackToken token, uint64_t timeout_us )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    uint64_t start = current_timestamp();
    struct device_callback *entry;
    struct reading_callback *reader;
    bool removed = false;

    if (timeout_us == UINT64_MAX) EnterCriticalSection( &game_input_cs );
    else while (!TryEnterCriticalSection( &game_input_cs ))
    {
        if (current_timestamp() - start >= timeout_us) return false;
        Sleep( 1 );
    }
    /* v0 callers stop a callback from inside the dispatcher, and unregister it externally. */
    if ((reader = stop_reader( impl, token )))
    {
        while (reader->token == token && reader->running)
            if (impl->reader_thread == GetCurrentThreadId() || !wait_for_callback( impl, start, timeout_us )) break;
        if (reader->token == token && !reader->running)
        {
            if (reader->device) IGameInputDevice_v0_Release( reader->device );
            memset( reader, 0, sizeof(*reader) );
            removed = true;
        }
    }
    else while ((entry = find_callback( impl, token )))
    {
        if (entry->thread == GetCurrentThreadId()) break; /* Use StopCallback from the callback itself. */
        if (!entry->thread)
        {
            discard_notifications( impl, token );
            device_callback_destroy( entry );
            removed = true;
            break;
        }
        /* A timed-out v0 device unregister must leave future delivery intact.
         * Only an unbounded drain can stop dispatch before removal. */
        if (timeout_us == UINT64_MAX) entry->stopped = true;
        /* Another waiter may remove this node. Look it up again after waking. */
        if (!wait_for_callback( impl, start, timeout_us )) break;
    }
    if (removed) --impl->callback_count;
    LeaveCriticalSection( &game_input_cs );
    return removed;
}

static struct game_input *impl_from_dispatcher( IGameInputDispatcher *iface )
{
    return CONTAINING_RECORD( iface, struct game_input, IGameInputDispatcher_iface );
}

static HRESULT WINAPI dispatcher_QueryInterface( IGameInputDispatcher *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IGameInputDispatcher )) return E_NOINTERFACE;
    IGameInputDispatcher_AddRef( iface );
    *out = iface;
    return S_OK;
}

static ULONG WINAPI dispatcher_AddRef( IGameInputDispatcher *iface )
{
    struct game_input *impl = impl_from_dispatcher( iface );
    ULONG refs;

    EnterCriticalSection( &game_input_cs );
    refs = ++impl->dispatcher_refs;
    LeaveCriticalSection( &game_input_cs );
    return refs;
}

static ULONG WINAPI dispatcher_Release( IGameInputDispatcher *iface )
{
    struct game_input *impl = impl_from_dispatcher( iface );
    ULONG refs;

    EnterCriticalSection( &game_input_cs );
    if (!(refs = --impl->dispatcher_refs))
    {
        if (impl->reader_count) xinput_watch_reports( impl->report_event );
        if (impl->reader_count || notifications_pending( impl ))
        {
            SetEvent( impl->report_event );
            if (!impl->dispatching) SetThreadpoolWait( impl->report_wait, impl->report_event, NULL );
        }
        ResetEvent( impl->dispatch_event );
    }
    LeaveCriticalSection( &game_input_cs );
    if (!refs) IGameInput_v0_Release( &impl->IGameInput_v0_iface );
    return refs;
}

static bool WINAPI dispatcher_Dispatch( IGameInputDispatcher *iface, uint64_t quota_us )
{
    struct game_input *impl = impl_from_dispatcher( iface );
    bool more;

    IGameInput_v0_AddRef( &impl->IGameInput_v0_iface );
    EnterCriticalSection( &impl->dispatch_cs );
    EnterCriticalSection( &game_input_cs );
    more = dispatch_work( impl, true, quota_us );
    LeaveCriticalSection( &game_input_cs );
    LeaveCriticalSection( &impl->dispatch_cs );
    IGameInput_v0_Release( &impl->IGameInput_v0_iface );
    return more;
}

static HRESULT WINAPI dispatcher_OpenWaitHandle( IGameInputDispatcher *iface, HANDLE *out )
{
    HANDLE process = GetCurrentProcess();
    HANDLE handle;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!DuplicateHandle( process, impl_from_dispatcher( iface )->dispatch_event, process, &handle, SYNCHRONIZE, FALSE, 0 ))
        return HRESULT_FROM_WIN32( GetLastError() );
    *out = handle;
    return S_OK;
}

static const IGameInputDispatcherVtbl dispatcher_vtbl =
{
    dispatcher_QueryInterface,
    dispatcher_AddRef,
    dispatcher_Release,
    dispatcher_Dispatch,
    dispatcher_OpenWaitHandle,
};

static HRESULT WINAPI game_input_v0_CreateDispatcher( IGameInput_v0 *iface, IGameInputDispatcher **dispatcher )
{
    struct game_input *impl = impl_from_v0_IGameInput( iface );
    HRESULT hr;

    if (!dispatcher) return E_POINTER;
    *dispatcher = NULL;
    EnterCriticalSection( &game_input_cs );
    if (FAILED(hr = ensure_worker( impl ))) goto done;
    if (!impl->dispatch_event)
    {
        if (!(impl->dispatch_event = CreateEventW( NULL, TRUE, FALSE, NULL )))
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            goto done;
        }
        list_init( &impl->notifications );
        impl->IGameInputDispatcher_iface.lpVtbl = &dispatcher_vtbl;
    }
    if (!impl->dispatcher_refs++)
    {
        ++impl->refcount;
        SetThreadpoolWait( impl->report_wait, NULL, NULL );
        if ((impl->reader_count && xinput_watch_reports( impl->dispatch_event ) > impl->cursor) || notifications_pending( impl ))
            SetEvent( impl->dispatch_event );
    }
    *dispatcher = &impl->IGameInputDispatcher_iface;
done:
    LeaveCriticalSection( &game_input_cs );
    return hr;
}

static HRESULT WINAPI game_input_v0_CreateAggregateDevice( IGameInput_v0 *iface, GameInputKind input_kind, IGameInputDevice_v0 **device )
{
    FIXME( "impl %p, input_kind %#x, device %p stub!\n", impl_from_v0_IGameInput( iface ), input_kind, device );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_FindDeviceFromId( IGameInput_v0 *iface, const APP_LOCAL_DEVICE_ID *value, IGameInputDevice_v0 **device )
{
    FIXME( "impl %p, value %p, device %p stub!\n", impl_from_v0_IGameInput( iface ), value, device );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_FindDeviceFromObject( IGameInput_v0 *iface, IUnknown *value, IGameInputDevice_v0 **device )
{
    FIXME( "impl %p, value %p, device %p stub!\n", impl_from_v0_IGameInput( iface ), value, device );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_FindDeviceFromPlatformHandle( IGameInput_v0 *iface, HANDLE value, IGameInputDevice_v0 **device )
{
    FIXME( "impl %p, value %p, device %p stub!\n", impl_from_v0_IGameInput( iface ), value, device );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_FindDeviceFromPlatformString( IGameInput_v0 *iface, const WCHAR *value, IGameInputDevice_v0 **device )
{
    FIXME( "impl %p, value %s, device %p stub!\n", impl_from_v0_IGameInput( iface ), debugstr_w(value), device );
    return E_NOTIMPL;
}

static HRESULT WINAPI game_input_v0_EnableOemDeviceSupport( IGameInput_v0 *iface, uint16_t vendor_id, uint16_t product_id,
                                                            uint8_t interface_number, uint8_t collection_number )
{
    FIXME( "impl %p, vendor_id %u, product_id %u, interface_number %u, collection_number %u stub!\n",
           impl_from_v0_IGameInput( iface ), vendor_id, product_id, interface_number, collection_number );
    return E_NOTIMPL;
}

static void WINAPI game_input_v0_SetFocusPolicy( IGameInput_v0 *iface, GameInputFocusPolicy policy )
{
    FIXME( "impl %p, policy %#x stub!\n", impl_from_v0_IGameInput( iface ), policy );
}

static const IGameInput_v0Vtbl game_input_v0_vtbl =
{
    game_input_v0_QueryInterface,
    game_input_v0_AddRef,
    game_input_v0_Release,
    game_input_v0_GetCurrentTimestamp,
    game_input_v0_GetCurrentReading,
    game_input_v0_GetNextReading,
    game_input_v0_GetPreviousReading,
    game_input_v0_GetTemporalReading,
    game_input_v0_RegisterReadingCallback,
    game_input_v0_RegisterDeviceCallback,
    game_input_v0_RegisterSystemButtonCallback,
    game_input_v0_RegisterKeyboardLayoutCallback,
    game_input_v0_StopCallback,
    game_input_v0_UnregisterCallback,
    game_input_v0_CreateDispatcher,
    game_input_v0_CreateAggregateDevice,
    game_input_v0_FindDeviceFromId,
    game_input_v0_FindDeviceFromObject,
    game_input_v0_FindDeviceFromPlatformHandle,
    game_input_v0_FindDeviceFromPlatformString,
    game_input_v0_EnableOemDeviceSupport,
    game_input_v0_SetFocusPolicy,
};

static IGameInput_v0 *game_input_v0_from_v3( IGameInput_v3 *iface )
{
    return &CONTAINING_RECORD( iface, struct game_input, IGameInput_v3_iface )->IGameInput_v0_iface;
}

static HRESULT WINAPI game_input_v3_QueryInterface( IGameInput_v3 *iface, REFIID iid, void **out )
{
    return game_input_v0_QueryInterface( game_input_v0_from_v3( iface ), iid, out );
}

static ULONG WINAPI game_input_v3_AddRef( IGameInput_v3 *iface )
{
    return game_input_v0_AddRef( game_input_v0_from_v3( iface ) );
}

static ULONG WINAPI game_input_v3_Release( IGameInput_v3 *iface )
{
    return game_input_v0_Release( game_input_v0_from_v3( iface ) );
}

static uint64_t WINAPI game_input_v3_GetCurrentTimestamp( IGameInput_v3 *iface )
{
    return current_timestamp();
}

static HRESULT WINAPI game_input_v3_GetCurrentReading( IGameInput_v3 *iface, GameInputKind kind,
        IGameInputDevice_v3 *device, IGameInputReading_v3 **reading )
{
    IGameInputReading_v0 *result;
    HRESULT hr;

    if (!reading) return E_POINTER;
    *reading = NULL;
    hr = get_gamepad_reading( game_input_v0_from_v3( iface ), kind, device, true, 0, false, NULL, &result );
    if (SUCCEEDED(hr)) *reading = &reading_from_iface( result )->IGameInputReading_v3_iface;
    TRACE( "kind %#x, hr %#lx.\n", kind, hr );
    return hr;
}

#define ADJACENT_READING(method) \
static HRESULT WINAPI game_input_v3_##method( IGameInput_v3 *iface, IGameInputReading_v3 *reference, \
        GameInputKind kind, IGameInputDevice_v3 *device, IGameInputReading_v3 **reading ) \
{ \
    if (!reading) return E_POINTER; \
    *reading = NULL; \
    return unimplemented_v3( __func__, iface ); \
}
ADJACENT_READING(GetNextReading)
ADJACENT_READING(GetPreviousReading)
#undef ADJACENT_READING

static HRESULT WINAPI game_input_v3_RegisterReadingCallback( IGameInput_v3 *iface, IGameInputDevice_v3 *device,
        GameInputKind kind, void *context, GameInputReadingCallback_v3 callback, GameInputCallbackToken *token )
{
    if (!token) return E_POINTER;
    *token = 0;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_RegisterDeviceCallback( IGameInput_v3 *iface, IGameInputDevice_v3 *device,
        GameInputKind kind, GameInputDeviceStatus filter, GameInputEnumerationKind enumeration, void *context,
        GameInputDeviceCallback_v3 callback, GameInputCallbackToken *token )
{
    IGameInput_v0 *input = game_input_v0_from_v3( iface );
    struct game_input *impl = impl_from_v0_IGameInput( input );
    IGameInputDevice_v0 *device_v0 = NULL;
    struct device *pad;
    HRESULT hr;

    if (token) *token = 0;
    if (!callback || !kind || !filter) return E_INVALIDARG;
    if (!(kind & GameInputKindGamepad) || !(filter & GameInputDeviceConnected)) return E_NOTIMPL;
    if (device)
    {
        EnterCriticalSection( &game_input_cs );
        LIST_FOR_EACH_ENTRY( pad, &impl->devices, struct device, entry )
        {
            if (&pad->IGameInputDevice_v3_iface != device) continue;
            device_v0 = &pad->IGameInputDevice_v0_iface;
            IGameInputDevice_v0_AddRef( device_v0 );
            break;
        }
        LeaveCriticalSection( &game_input_cs );
        if (!device_v0) return GAMEINPUT_E_DEVICE_DISCONNECTED;
    }
    hr = register_device_callback( input, device_v0, kind, filter, enumeration, context, NULL, callback, token );
    if (device_v0) IGameInputDevice_v0_Release( device_v0 );
    return hr;
}

static HRESULT WINAPI game_input_v3_RegisterSystemButtonCallback( IGameInput_v3 *iface, IGameInputDevice_v3 *device,
        GameInputSystemButtons filter, void *context, GameInputSystemButtonCallback_v3 callback, GameInputCallbackToken *token )
{
    if (!token) return E_POINTER;
    *token = 0;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_RegisterKeyboardLayoutCallback( IGameInput_v3 *iface, IGameInputDevice_v3 *device,
        void *context, GameInputKeyboardLayoutCallback_v3 callback, GameInputCallbackToken *token )
{
    if (!token) return E_POINTER;
    *token = 0;
    return unimplemented_v3( __func__, iface );
}

static void WINAPI game_input_v3_StopCallback( IGameInput_v3 *iface, GameInputCallbackToken token )
{
    game_input_v0_StopCallback( game_input_v0_from_v3( iface ), token );
}

static bool WINAPI game_input_v3_UnregisterCallback( IGameInput_v3 *iface, GameInputCallbackToken token )
{
    return game_input_v0_UnregisterCallback( game_input_v0_from_v3( iface ), token, UINT64_MAX );
}

static HRESULT WINAPI game_input_v3_CreateDispatcher( IGameInput_v3 *iface, IGameInputDispatcher **dispatcher )
{
    if (!dispatcher) return E_POINTER;
    *dispatcher = NULL;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_FindDeviceFromId( IGameInput_v3 *iface, const APP_LOCAL_DEVICE_ID *value,
        IGameInputDevice_v3 **device )
{
    if (!device) return E_POINTER;
    *device = NULL;
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_FindDeviceFromPlatformString( IGameInput_v3 *iface, const WCHAR *value,
        IGameInputDevice_v3 **device )
{
    if (!device) return E_POINTER;
    *device = NULL;
    return unimplemented_v3( __func__, iface );
}

static void WINAPI game_input_v3_SetFocusPolicy( IGameInput_v3 *iface, GameInputFocusPolicy policy )
{
    unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_CreateAggregateDevice( IGameInput_v3 *iface, GameInputKind kind, APP_LOCAL_DEVICE_ID *id )
{
    if (!id) return E_POINTER;
    memset( id, 0, sizeof(*id) );
    return unimplemented_v3( __func__, iface );
}

static HRESULT WINAPI game_input_v3_DisableAggregateDevice( IGameInput_v3 *iface, const APP_LOCAL_DEVICE_ID *id )
{
    return unimplemented_v3( __func__, iface );
}

static const IGameInput_v3Vtbl game_input_v3_vtbl =
{
    game_input_v3_QueryInterface,
    game_input_v3_AddRef,
    game_input_v3_Release,
    game_input_v3_GetCurrentTimestamp,
    game_input_v3_GetCurrentReading,
    game_input_v3_GetNextReading,
    game_input_v3_GetPreviousReading,
    game_input_v3_RegisterReadingCallback,
    game_input_v3_RegisterDeviceCallback,
    game_input_v3_RegisterSystemButtonCallback,
    game_input_v3_RegisterKeyboardLayoutCallback,
    game_input_v3_StopCallback,
    game_input_v3_UnregisterCallback,
    game_input_v3_CreateDispatcher,
    game_input_v3_FindDeviceFromId,
    game_input_v3_FindDeviceFromPlatformString,
    game_input_v3_SetFocusPolicy,
    game_input_v3_CreateAggregateDevice,
    game_input_v3_DisableAggregateDevice,
};

static struct device *find_device( struct list *devices, const DEV_OBJECT *object )
{
    struct device *device;

    LIST_FOR_EACH_ENTRY( device, devices, struct device, entry )
        if (!wcsicmp( device->path, object->pszObjectId )) return device;
    return NULL;
}

static int device_interface_enabled( const DEV_OBJECT *object )
{
    ULONG i;

    for (i = 0; i < object->cPropertyCount; ++i)
    {
        const DEVPROPERTY *prop = object->pProperties + i;
        if (!memcmp( &DEVPKEY_DeviceInterface_Enabled, &prop->CompKey.Key, sizeof(prop->CompKey.Key) ) &&
            prop->Type == DEVPROP_TYPE_BOOLEAN && prop->BufferSize == sizeof(DEVPROP_BOOLEAN) && prop->Buffer)
            return *(const DEVPROP_BOOLEAN *)prop->Buffer == DEVPROP_TRUE;
    }
    return -1;
}

static void WINAPI device_query_cb( HDEVQUERY devquery, void *context, const DEV_QUERY_RESULT_ACTION_DATA *action )
{
    struct game_input *impl;
    struct device *device;

    EnterCriticalSection( &game_input_cs );
    if (!(impl = game_input) || impl->query != devquery)
    {
        LeaveCriticalSection( &game_input_cs );
        return;
    }
    /* A user callback may release its own reference before returning. */
    ++impl->refcount;
    LeaveCriticalSection( &game_input_cs );
    EnterCriticalSection( &impl->dispatch_cs );
    EnterCriticalSection( &game_input_cs );
    switch (action->Action)
    {
    case DevQueryResultStateChange:
        TRACE( "impl %p, DevQueryResultStateChange %u\n", impl, action->Data.State );
        if (action->Data.State == DevQueryStateEnumCompleted)
        {
            impl->initialization_status = S_OK;
            SetEvent( impl->initialized );
        }
        else if (action->Data.State == DevQueryStateAborted) SetEvent( impl->initialized );
        break;

    case DevQueryResultAdd:
    case DevQueryResultRemove:
    case DevQueryResultUpdate:
    {
        DEV_OBJECT object = action->Data.DeviceObject;
        int enabled = device_interface_enabled( &object );
        GameInputDeviceStatus old_status, new_status;
        GameInputCallbackToken last_token = next_callback_token;
        struct device_callback *entry;
        bool add;

        TRACE( "impl %p, action %u type %u id %s props %lu\n", impl, action->Action, action->Data.DeviceObject.ObjectType,
               debugstr_w(action->Data.DeviceObject.pszObjectId), action->Data.DeviceObject.cPropertyCount );

        /* Wine reports a known interface becoming disabled/enabled as an update. */
        if (action->Action == DevQueryResultUpdate && enabled < 0) break;
        add = action->Action != DevQueryResultRemove && enabled != 0;
        new_status = add ? GameInputDeviceConnected : GameInputDeviceNoStatus;
        if (!(device = find_device( &impl->devices, &object )) && add)
        {
            if (action->Action == DevQueryResultUpdate)
            {
                /* An update carries only the changed property, not the class GUID. */
                if (FAILED(DevGetObjectProperties( object.ObjectType, object.pszObjectId, DevQueryFlagAllProperties,
                                                   0, NULL, &object.cPropertyCount, &object.pProperties ))) break;
                device = device_create( &impl->devices, &object );
                DevFreeObjectProperties( object.cPropertyCount, object.pProperties );
            }
            else device = device_create( &impl->devices, &object );
        }
        if (!device) break;
        old_status = device->status;
        if (old_status != new_status && FAILED(queue_prior_reports( impl ))) ERR( "Failed to queue prior reports.\n" );
        device->status = new_status;
        if (!add) list_remove( &device->entry );
        LIST_FOR_EACH_ENTRY( entry, &impl->callbacks, struct device_callback, entry )
        {
            if (entry->token > last_token) break; /* Registered reentrantly by a callback above. */
            if (FAILED(notify_device( impl, entry, device, new_status, old_status, false ))) ERR( "Failed to queue device notification.\n" );
        }
        if (add && impl->reader_count) SetEvent( work_event( impl ) );
        if (!add) IGameInputDevice_v0_Release( &device->IGameInputDevice_v0_iface );
        break;
    }

    }
    LeaveCriticalSection( &game_input_cs );
    LeaveCriticalSection( &impl->dispatch_cs );
    IGameInput_v0_Release( &impl->IGameInput_v0_iface );
}

static struct game_input *game_input_create(void)
{
    struct game_input *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IGameInput_v0_iface.lpVtbl = &game_input_v0_vtbl;
    impl->IGameInput_v3_iface.lpVtbl = &game_input_v3_vtbl;
    impl->refcount = 1;
    impl->initialization_status = E_FAIL;
    list_init( &impl->devices );
    list_init( &impl->callbacks );
    InitializeCriticalSection( &impl->dispatch_cs );
    InitializeConditionVariable( &impl->completed );

    if (!(impl->initialized = CreateEventW( NULL, TRUE, FALSE, NULL )) ||
        FAILED(DevCreateObjectQuery( DevObjectTypeDeviceInterface, DevQueryFlagUpdateResults | DevQueryFlagAllProperties,
                                     0, NULL, 0, NULL, device_query_cb, NULL, &impl->query )))
    {
        if (impl->initialized) CloseHandle( impl->initialized );
        DeleteCriticalSection( &impl->dispatch_cs );
        ERR( "Failed to enumerate devices\n" );
        free( impl );
        return NULL;
    }

    TRACE( "created GameInput %p\n", impl );
    return impl;
}

HRESULT WINAPI GameInputCreate( IGameInput_v0 **out )
{
    static INIT_ONCE init_once = INIT_ONCE_STATIC_INIT;
    struct game_input *impl;
    HRESULT hr;

    TRACE( "out %p\n", out );

    if (!out) return E_POINTER;
    *out = NULL;
    if (!InitOnceExecuteOnce( &init_once, init_xinput, NULL, NULL )) return E_NOTIMPL;
    EnterCriticalSection( &game_input_cs );
    if ((impl = game_input)) impl->refcount++;
    else impl = game_input = game_input_create();
    LeaveCriticalSection( &game_input_cs );
    if (!impl) return E_OUTOFMEMORY;

    if (WaitForSingleObject( impl->initialized, INFINITE ) != WAIT_OBJECT_0) hr = HRESULT_FROM_WIN32( GetLastError() );
    else hr = impl->initialization_status;
    if (FAILED(hr))
    {
        IGameInput_v0_Release( &impl->IGameInput_v0_iface );
        return hr;
    }
    *out = &impl->IGameInput_v0_iface;
    return S_OK;
}

HRESULT WINAPI GameInputInitialize( REFIID iid, void **out )
{
    IGameInput_v0 *input;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;
    TRACE( "iid %s, out %p.\n", debugstr_guid( iid ), out );
    if (!IsEqualGUID( iid, &IID_IGameInput_v0 ) && !IsEqualGUID( iid, &IID_IGameInput_v3 )) return E_NOINTERFACE;
    if (FAILED(hr = GameInputCreate( &input ))) return hr;
    hr = IGameInput_v0_QueryInterface( input, iid, out );
    IGameInput_v0_Release( input );
    return hr;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}
