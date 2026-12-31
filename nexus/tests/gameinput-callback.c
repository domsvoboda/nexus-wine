/* SPDX-License-Identifier: MIT
 * Internal native regression fixture: exercise the real dlls/gameinput/gameinput.c
 * RegisterDeviceCallback contract through a real internal game_input object.
 *
 * The production file is included verbatim (no copy, no function
 * re-implementation), so the tested body is exactly the current source.
 * Only the Win32 primitives that the included file needs are provided here.
 *
 * This is a unit-level seam: no HID device is enumerated and no controller is
 * claimed. The device list is populated directly, and the allocator failure is
 * injected through a private calloc wrapper.
 *
 * Build: x86_64-w64-mingw32-gcc -I<objdir>/include -I<srcdir>/include ...
 */

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "initguid.h"

/* Wine headers normally provide these; keep the fixture self-contained. */
#include "devpropdef.h"
#include "devfiltertypes.h"
#include "devquery.h"
#include "hidusage.h"
#include "ddk/hidsdi.h"
#include "ddk/hidclass.h"

#include "wine/list.h"

/* ------------------------------------------------------------------------- */
/* Minimal stubs for the Win32 primitives used by the included file.          */
/* ------------------------------------------------------------------------- */

static int calloc_fail_after = -1; /* -1: never fail, 0: fail next call */
static int calloc_calls;

static void *fixture_calloc( size_t n, size_t size )
{
    if (calloc_fail_after >= 0 && calloc_calls++ >= calloc_fail_after) return NULL;
    return calloc( n, size );
}

/* Route only the included implementation allocations through the unit seam. */
#define calloc fixture_calloc

BOOLEAN WINAPI HidD_GetAttributes( HANDLE file, PHIDD_ATTRIBUTES attributes )
{ (void)file; (void)attributes; return FALSE; }
BOOLEAN WINAPI HidD_GetPreparsedData( HANDLE file, PHIDP_PREPARSED_DATA *data )
{ (void)file; (void)data; return FALSE; }
NTSTATUS WINAPI HidP_GetCaps( PHIDP_PREPARSED_DATA data, PHIDP_CAPS caps )
{ (void)data; (void)caps; return 0xc0000001; }
BOOLEAN WINAPI HidD_FreePreparsedData( PHIDP_PREPARSED_DATA data )
{ (void)data; return TRUE; }
HRESULT WINAPI DevCreateObjectQuery( DEV_OBJECT_TYPE type, ULONG flags, ULONG props_len, const DEVPROPCOMPKEY *props,
                                     ULONG filters_len, const DEVPROP_FILTER_EXPRESSION *filters,
                                     PDEV_QUERY_RESULT_CALLBACK callback, void *user_data, HDEVQUERY *devquery )
{
    (void)type; (void)flags; (void)props_len; (void)props; (void)filters_len; (void)filters; (void)callback; (void)user_data;
    *devquery = NULL;
    return E_NOTIMPL;
}
void WINAPI DevCloseObjectQuery( HDEVQUERY query ) { (void)query; }
HRESULT WINAPI DevGetObjectProperties( DEV_OBJECT_TYPE type, const WCHAR *id, ULONG flags, ULONG props_len,
                                       const DEVPROPCOMPKEY *props, ULONG *buf_len, const DEVPROPERTY **buf )
{
    (void)type; (void)id; (void)flags; (void)props_len; (void)props;
    *buf_len = 0;
    *buf = NULL;
    return E_NOTIMPL;
}
void WINAPI DevFreeObjectProperties( ULONG len, const DEVPROPERTY *props ) { (void)len; (void)props; }

/* ------------------------------------------------------------------------- */
/* Include the current production implementation verbatim.                    */
/* ------------------------------------------------------------------------- */

#ifndef FIXTURE_GAMEINPUT_C
#define FIXTURE_GAMEINPUT_C "../../dlls/gameinput/gameinput.c"
#endif
#include FIXTURE_GAMEINPUT_C
#undef calloc

/* ------------------------------------------------------------------------- */
/* Fixture                                                                   */
/* ------------------------------------------------------------------------- */

static int failures;
static int callback_calls;
static GameInputCallbackToken callback_token_seen;
static IGameInputDevice_v0 *callback_device_seen;

#define CHECK( cond, ... ) do { if (cond) printf( "PASS " ); else { printf( "FAIL " ); failures++; } \
                                printf( __VA_ARGS__ ); printf( "\n" ); } while (0)

static void __stdcall device_callback( GameInputCallbackToken token, void *context, IGameInputDevice_v0 *device,
                                       uint64_t timestamp, GameInputDeviceStatus current, GameInputDeviceStatus previous )
{
    (void)context; (void)timestamp; (void)current; (void)previous;
    callback_calls++;
    callback_token_seen = token;
    callback_device_seen = device;
}

static struct device *fixture_device;

static struct game_input *fixture_game_input( void )
{
    struct game_input *impl = calloc( 1, sizeof(*impl) );

    if (!impl) return NULL;
    impl->IGameInput_v0_iface.lpVtbl = &game_input_v0_vtbl;
    impl->IGameInput_v3_iface.lpVtbl = &game_input_v3_vtbl;
    impl->refcount = 1;
    impl->initialized = CreateEventW( NULL, TRUE, FALSE, NULL );
    list_init( &impl->devices );
    list_init( &impl->callbacks );

    fixture_device = calloc( 1, sizeof(*fixture_device) );
    if (!impl->initialized || !fixture_device)
    {
        if (impl->initialized) CloseHandle( impl->initialized );
        free( fixture_device );
        free( impl );
        return NULL;
    }
    /* The synthetic object bypasses GameInputCreate and its XInput setup. */
    QueryPerformanceFrequency( &counter_frequency );
    InitializeCriticalSection( &impl->dispatch_cs );
    InitializeConditionVariable( &impl->completed );
    fixture_device->IGameInputDevice_v0_iface.lpVtbl = &game_input_device_v0_vtbl;
    fixture_device->IGameInputDevice_v3_iface.lpVtbl = &game_input_device_v3_vtbl;
    fixture_device->refcount = 1;
    fixture_device->status = GameInputDeviceConnected;
    list_add_tail( &impl->devices, &fixture_device->entry );

    return impl;
}

struct timeout_test
{
    GameInputCallbackToken token;
    HANDLE entered, resume;
    unsigned int calls;
};

static void CALLBACK held_device( GameInputCallbackToken token, void *context, IGameInputDevice_v0 *device,
                                  uint64_t stamp, GameInputDeviceStatus current, GameInputDeviceStatus previous )
{
    struct timeout_test *test = context;
    if (++test->calls == 1)
    {
        SetEvent( test->entered );
        CHECK( !WaitForSingleObject( test->resume, 5000 ), "v0 device callback resumed" );
    }
}

static DWORD WINAPI register_held_device( void *context )
{
    struct timeout_test *test = context;
    return game_input_v0_RegisterDeviceCallback( &game_input->IGameInput_v0_iface, NULL, GameInputKindGamepad,
            GameInputDeviceConnected, GameInputBlockingEnumeration, test, held_device, &test->token );
}

static void check_v0_timeout( struct game_input *impl )
{
    DEV_QUERY_RESULT_ACTION_DATA action = {0};
    struct timeout_test test = {0};
    DWORD result;
    HANDLE worker;

    game_input = impl;
    test.entered = CreateEventW( NULL, TRUE, FALSE, NULL );
    test.resume = CreateEventW( NULL, TRUE, FALSE, NULL );
    worker = CreateThread( NULL, 0, register_held_device, &test, 0, NULL );
    CHECK( worker && !WaitForSingleObject( test.entered, 3000 ), "v0 device callback entered" );
    CHECK( test.token && !game_input_v0_UnregisterCallback( &impl->IGameInput_v0_iface, test.token, 0 ),
           "external v0 unregister timed out without Stop" );
    SetEvent( test.resume );
    CHECK( !WaitForSingleObject( worker, 5000 ) && GetExitCodeThread( worker, &result ) && result == S_OK,
           "v0 enumeration finished after timeout" );
    CloseHandle( worker );
    CloseHandle( test.resume );
    CloseHandle( test.entered );
    IGameInputDevice_v0_AddRef( &fixture_device->IGameInputDevice_v0_iface );
    action.Data.DeviceObject.pszObjectId = L"";
    action.Action = DevQueryResultRemove;
    device_query_cb( impl->query, NULL, &action );
    CHECK( test.calls == 2, "v0 next device notification delivered after timeout" );
    CHECK( game_input_v0_UnregisterCallback( &impl->IGameInput_v0_iface, test.token, UINT64_MAX ),
           "v0 unregister succeeds after dispatch" );
    list_add_tail( &impl->devices, &fixture_device->entry );
    action.Action = DevQueryResultAdd;
    device_query_cb( impl->query, NULL, &action );
    CHECK( test.calls == 2, "v0 silent after successful unregister" );
}

static DWORD WINAPI report_a( const WCHAR *path, XINPUT_STATE *state, LARGE_INTEGER *time, ULONGLONG *serial, BOOL previous )
{
    memset( state, 0, sizeof(*state) );
    state->Gamepad.wButtons = XINPUT_GAMEPAD_A;
    QueryPerformanceCounter( time );
    *serial = 1;
    return ERROR_SUCCESS;
}

struct observation
{
    GameInputCallbackToken token;
    IGameInputDevice_v3 *device;
    unsigned int calls;
    GameInputDeviceStatus current, previous;
    HANDLE entered, resume, unregistering;
};

static void CALLBACK observe( GameInputCallbackToken token, void *context, IGameInputDevice_v3 *device,
                              uint64_t stamp, GameInputDeviceStatus current, GameInputDeviceStatus previous )
{
    struct observation *obs = context;
    IGameInput_v3 *input = &game_input->IGameInput_v3_iface;

    CHECK( stamp && token && token == obs->token, "v3 timestamp and token published before callback" );
    if (!obs->device)
    {
        obs->device = device;
        IGameInputDevice_v3_AddRef( device );
    }
    obs->current = current;
    obs->previous = previous;
    ++obs->calls;
    if (obs->entered)
    {
        CHECK( !IGameInput_v3_UnregisterCallback( input, token ), "self-unregister does not deadlock" );
        SetEvent( obs->entered );
        CHECK( !WaitForSingleObject( obs->resume, 5000 ), "callback resumed" );
    }
}

static DWORD WINAPI drain( void *context )
{
    struct observation *obs = context;
    SetEvent( obs->unregistering );
    return IGameInput_v3_UnregisterCallback( &game_input->IGameInput_v3_iface, obs->token );
}

static void check_v3( struct game_input *impl )
{
    DEV_QUERY_RESULT_ACTION_DATA action = {0};
    IGameInput_v3 *input = &impl->IGameInput_v3_iface;
    IGameInputDevice_v3 *device = &fixture_device->IGameInputDevice_v3_iface, *from_reading = NULL;
    IGameInputReading_v3 *reading = NULL;
    struct observation obs = {0}, stopped = {0}, draining = {0};
    GameInputGamepadState state;
    DWORD result = 0;
    HANDLE thread;
    HRESULT hr;

    game_input = impl;
    xinput_get_reading = report_a;
    hr = IGameInput_v3_RegisterDeviceCallback( input, NULL, 0xf0000, GameInputDeviceConnected,
                                               GameInputBlockingEnumeration, &obs, observe, &obs.token );
    CHECK( hr == S_OK && obs.calls == 1 && obs.device == device && obs.current == 1 && !obs.previous,
           "v3 blocking enumeration delivered one connected gamepad before return" );
    hr = IGameInput_v3_GetCurrentReading( input, GameInputKindGamepad, obs.device, &reading );
    if (reading) IGameInputReading_v3_GetDevice( reading, &from_reading );
    CHECK( hr == S_OK && from_reading == device && IGameInputReading_v3_GetGamepadState( reading, &state ) &&
           state.buttons == GameInputGamepadA, "filtered reading returns A on the same device" );
    if (from_reading) IGameInputDevice_v3_Release( from_reading );
    if (reading) IGameInputReading_v3_Release( reading );

    draining.entered = CreateEventW( NULL, TRUE, FALSE, NULL );
    draining.resume = CreateEventW( NULL, TRUE, FALSE, NULL );
    draining.unregistering = CreateEventW( NULL, TRUE, FALSE, NULL );
    hr = IGameInput_v3_RegisterDeviceCallback( input, device, GameInputKindGamepad, GameInputDeviceConnected,
                                               GameInputAsyncEnumeration, &draining, observe, &draining.token );
    CHECK( hr == S_OK && !WaitForSingleObject( draining.entered, 3000 ), "async callback entered" );
    thread = CreateThread( NULL, 0, drain, &draining, 0, NULL );
    CHECK( thread && !WaitForSingleObject( draining.unregistering, 3000 ) && WaitForSingleObject( thread, 50 ) == WAIT_TIMEOUT,
           "direct v3 unregister without Stop waits for running callback" );
    SetEvent( draining.resume );
    CHECK( !WaitForSingleObject( thread, 3000 ) && GetExitCodeThread( thread, &result ) && result == 1,
           "external unregister completed after callback returned" );
    CloseHandle( thread );
    CloseHandle( draining.entered );
    CloseHandle( draining.resume );
    CloseHandle( draining.unregistering );
    if (draining.device) IGameInputDevice_v3_Release( draining.device );

    hr = IGameInput_v3_RegisterDeviceCallback( input, device, GameInputKindGamepad, GameInputDeviceConnected,
                                               GameInputNoEnumeration, &stopped, observe, &stopped.token );
    CHECK( hr == S_OK && !stopped.calls, "no enumeration waits for changes" );
    IGameInput_v3_StopCallback( input, stopped.token );
    action.Data.DeviceObject.pszObjectId = L"";
    action.Action = DevQueryResultRemove;
    device_query_cb( impl->query, NULL, &action );
    CHECK( obs.calls == 2 && !obs.current && obs.previous == 1 && !IGameInputDevice_v3_GetDeviceStatus( device ),
           "removal delivered, retained device disconnected" );
    CHECK( !stopped.calls && IGameInput_v3_UnregisterCallback( input, stopped.token ), "stopped callback silent and removable" );
    /* Repopulate the internal list in place of HID discovery, then dispatch a real add notification. */
    IGameInputDevice_v3_AddRef( device );
    list_add_tail( &impl->devices, &fixture_device->entry );
    action.Action = DevQueryResultAdd;
    device_query_cb( impl->query, NULL, &action );
    device_query_cb( impl->query, NULL, &action );
    CHECK( obs.calls == 3 && obs.current == 1 && !obs.previous, "one reconnect, duplicate add ignored" );
    CHECK( IGameInput_v3_UnregisterCallback( input, obs.token ) && !IGameInput_v3_UnregisterCallback( input, obs.token ),
           "v3 token removed exactly once" );
    action.Action = DevQueryResultRemove;
    device_query_cb( impl->query, NULL, &action );
    CHECK( obs.calls == 3 && draining.calls == 1 && callback_calls == 6, "unregistered v3 silent, both v0 callbacks still active" );
    if (obs.device) IGameInputDevice_v3_Release( obs.device );
}

int main( void )
{
    struct game_input *impl = fixture_game_input();
    IGameInput_v0 *game_input;
    GameInputCallbackToken token;
    HRESULT hr;

    setvbuf( stdout, NULL, _IONBF, 0 );
    if (!impl)
    {
        fprintf( stderr, "FAIL fixture setup\n" );
        return 1;
    }
    game_input = &impl->IGameInput_v0_iface;
    check_v0_timeout( impl );

    printf( "== 1. NULL optional callbackToken is accepted and does not fault ==\n" );
    callback_calls = 0;
    token = 0;
    hr = game_input_v0_RegisterDeviceCallback( game_input, NULL, GameInputKindGamepad, GameInputDeviceConnected,
                                               GameInputBlockingEnumeration, NULL, device_callback, NULL );
    CHECK( hr == S_OK, "NULL token registration returned %#lx", (unsigned long)hr );
    CHECK( callback_calls == 1, "blocking enumeration delivered exactly one callback, got %d", callback_calls );
    CHECK( callback_token_seen != 0, "callback received a non-zero token, got %#llx",
           (unsigned long long)callback_token_seen );
    CHECK( callback_device_seen == &fixture_device->IGameInputDevice_v0_iface,
           "callback received the enumerated device" );

    printf( "== 2. non-NULL callbackToken round-trip ==\n" );
    callback_calls = 0;
    token = 0;
    hr = game_input_v0_RegisterDeviceCallback( game_input, NULL, GameInputKindGamepad, GameInputDeviceConnected,
                                               GameInputBlockingEnumeration, NULL, device_callback, &token );
    CHECK( hr == S_OK, "non-NULL token registration returned %#lx", (unsigned long)hr );
    CHECK( token != 0, "returned token is non-zero, got %#llx", (unsigned long long)token );
    CHECK( token == callback_token_seen, "returned token equals the token passed to the callback" );
    CHECK( list_count( &impl->callbacks ) == 2, "two callbacks registered, got %d", list_count( &impl->callbacks ) );

    printf( "== 3. allocator failure returns E_OUTOFMEMORY, resets the output, registers nothing ==\n" );
    callback_calls = 0;
    token = 0xdeadbeef;
    calloc_calls = 0;
    calloc_fail_after = 0;
    hr = game_input_v0_RegisterDeviceCallback( game_input, NULL, GameInputKindGamepad, GameInputDeviceConnected,
                                               GameInputBlockingEnumeration, NULL, device_callback, &token );
    calloc_fail_after = -1;
    CHECK( hr == E_OUTOFMEMORY, "allocator failure returned %#lx", (unsigned long)hr );
    CHECK( token == 0, "token output was reset to zero, got %#llx", (unsigned long long)token );
    CHECK( callback_calls == 0, "no callback was delivered on failure, got %d", callback_calls );
    CHECK( list_count( &impl->callbacks ) == 2, "no callback entry was registered, got %d",
           list_count( &impl->callbacks ) );

    check_v3( impl );
    CHECK( game_input_v0_Release( game_input ) == 0, "fixture object released" );
    printf( "RESULT %s failures=%d\n", failures ? "FAIL" : "PASS", failures );
    fflush( stdout );
    return failures ? 1 : 0;
}
