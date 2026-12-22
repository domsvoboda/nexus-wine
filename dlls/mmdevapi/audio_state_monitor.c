/*
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#define COBJMACROS

#include <stdint.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>

#include "mmdevapi_private.h"
#include <initguid.h>
#include "audio_state_monitor.h"

#include <wine/debug.h>

WINE_DEFAULT_DEBUG_CHANNEL(mmdevapi);

struct audio_state_registration
{
    struct list entry;
    audio_state_monitor_registration id;
    audio_state_monitor_callback callback;
    void *context;
};

struct audio_state_monitor
{
    IAudioStateMonitor IAudioStateMonitor_iface;
    LONG ref;
    AUDIO_STREAM_CATEGORY category;
    ERole role;
    IMMDeviceEnumerator *enumerator;
    CRITICAL_SECTION lock;
    CONDITION_VARIABLE wake;
    struct list registrations;
    audio_state_monitor_registration next_id, active_id;
    enum audio_state_monitor_level notified_level;
    DWORD worker_id;
    HMODULE worker_module;
};

static struct audio_state_monitor *impl_from_IAudioStateMonitor(IAudioStateMonitor *iface)
{
    return CONTAINING_RECORD(iface, struct audio_state_monitor, IAudioStateMonitor_iface);
}

static ULONG WINAPI monitor_AddRef(IAudioStateMonitor *iface)
{
    struct audio_state_monitor *monitor = impl_from_IAudioStateMonitor(iface);
    return InterlockedIncrement(&monitor->ref);
}

static HRESULT WINAPI monitor_QueryInterface(IAudioStateMonitor *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IAudioStateMonitor)) return E_NOINTERFACE;
    *out = iface;
    monitor_AddRef(iface);
    return S_OK;
}

static void monitor_destroy(struct audio_state_monitor *monitor)
{
    struct audio_state_registration *reg, *next;

    LIST_FOR_EACH_ENTRY_SAFE(reg, next, &monitor->registrations, struct audio_state_registration, entry)
        free(reg);
    IMMDeviceEnumerator_Release(monitor->enumerator);
    DeleteCriticalSection(&monitor->lock);
    free(monitor);
}

static ULONG WINAPI monitor_Release(IAudioStateMonitor *iface)
{
    struct audio_state_monitor *monitor = impl_from_IAudioStateMonitor(iface);
    BOOL destroy;
    ULONG ref;

    EnterCriticalSection(&monitor->lock);
    ref = InterlockedDecrement(&monitor->ref);
    destroy = !ref && !monitor->worker_id;
    if (!ref && monitor->worker_id) WakeAllConditionVariable(&monitor->wake);
    LeaveCriticalSection(&monitor->lock);
    if (destroy) monitor_destroy(monitor);
    return ref;
}

static enum audio_state_monitor_level WINAPI monitor_GetSoundLevel(IAudioStateMonitor *iface)
{
    struct audio_state_monitor *monitor = impl_from_IAudioStateMonitor(iface);
    IMMDevice *device;
    BOOL muted;

    if (FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(monitor->enumerator, eRender, monitor->role, &device)))
        return AudioStateMonitor_Muted;
    muted = is_render_category_muted(device, monitor->category);
    IMMDevice_Release(device);

    /* Wine does not implement Windows' communications ducking policy. Do
     * not mistake a user-selected volume below 100% for system ducking. */
    return muted ? AudioStateMonitor_Muted : AudioStateMonitor_Full;
}

static void monitor_notify(struct audio_state_monitor *monitor)
{
    audio_state_monitor_registration cursor = 0, last = monitor->next_id;
    struct audio_state_registration *reg;
    audio_state_monitor_callback callback;
    void *context;

    /* Registrations are appended in ID order. Take a callback and its context
     * by value: it may unregister itself or other entries while we run it. */
    while (monitor->ref)
    {
        callback = NULL;
        LIST_FOR_EACH_ENTRY(reg, &monitor->registrations, struct audio_state_registration, entry)
        {
            if (reg->id <= cursor) continue;
            if (reg->id > last) break;
            cursor = reg->id;
            callback = reg->callback;
            context = reg->context;
            break;
        }
        if (!callback) break;

        monitor->active_id = cursor;
        monitor_AddRef(&monitor->IAudioStateMonitor_iface);
        LeaveCriticalSection(&monitor->lock);
        callback(&monitor->IAudioStateMonitor_iface, context);
        EnterCriticalSection(&monitor->lock);
        monitor->active_id = 0;
        WakeAllConditionVariable(&monitor->wake);
        InterlockedDecrement(&monitor->ref);
    }
}

static DWORD WINAPI monitor_worker(void *arg)
{
    struct audio_state_monitor *monitor = arg;
    enum audio_state_monitor_level level;
    audio_state_monitor_registration generation;
    HMODULE module;
    HRESULT hr;

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    EnterCriticalSection(&monitor->lock);
    while (monitor->ref)
    {
        if (list_empty(&monitor->registrations))
        {
            SleepConditionVariableCS(&monitor->wake, &monitor->lock, INFINITE);
            continue;
        }

        /* Wine's audio backend does not expose a common notification for
         * both endpoint selection and session mute. Sample only while an
         * observer is registered, and dispatch on a level transition. */
        generation = monitor->next_id;
        LeaveCriticalSection(&monitor->lock);
        level = monitor_GetSoundLevel(&monitor->IAudioStateMonitor_iface);
        EnterCriticalSection(&monitor->lock);
        if (monitor->ref && generation == monitor->next_id && level != monitor->notified_level)
        {
            monitor->notified_level = level;
            monitor_notify(monitor);
        }
        if (monitor->ref) SleepConditionVariableCS(&monitor->wake, &monitor->lock, 100);
    }
    module = monitor->worker_module;
    LeaveCriticalSection(&monitor->lock);
    monitor_destroy(monitor);
    if (SUCCEEDED(hr)) CoUninitialize();
    FreeLibraryAndExitThread(module, 0);
}

static HRESULT WINAPI monitor_RegisterCallback(IAudioStateMonitor *iface, audio_state_monitor_callback callback,
        void *context, audio_state_monitor_registration *registration)
{
    struct audio_state_monitor *monitor = impl_from_IAudioStateMonitor(iface);
    struct audio_state_registration *reg;
    enum audio_state_monitor_level level;
    HANDLE worker;
    HRESULT hr = S_OK;

    if (!registration) return E_POINTER;
    *registration = 0;
    if (!callback) return E_INVALIDARG;
    if (!(reg = calloc(1, sizeof(*reg)))) return E_OUTOFMEMORY;

    level = monitor_GetSoundLevel(iface);
    EnterCriticalSection(&monitor->lock);
    if (monitor->next_id == INT64_MAX) hr = HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
    else if (!monitor->worker_id)
    {
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (const WCHAR *)monitor_worker,
                &monitor->worker_module)) hr = HRESULT_FROM_WIN32(GetLastError());
        else if (!(worker = CreateThread(NULL, 0, monitor_worker, monitor, 0, &monitor->worker_id)))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            FreeLibrary(monitor->worker_module);
        }
        else CloseHandle(worker);
    }
    if (SUCCEEDED(hr))
    {
        if (list_empty(&monitor->registrations)) monitor->notified_level = level;
        reg->id = ++monitor->next_id;
        reg->callback = callback;
        reg->context = context;
        list_add_tail(&monitor->registrations, &reg->entry);
        *registration = reg->id;
        WakeAllConditionVariable(&monitor->wake);
    }
    LeaveCriticalSection(&monitor->lock);
    if (FAILED(hr)) free(reg);
    return hr;
}

static void WINAPI monitor_UnregisterCallback(IAudioStateMonitor *iface, audio_state_monitor_registration registration)
{
    struct audio_state_monitor *monitor = impl_from_IAudioStateMonitor(iface);
    audio_state_monitor_registration active;
    struct audio_state_registration *reg;

    if (!registration) return;
    EnterCriticalSection(&monitor->lock);
    LIST_FOR_EACH_ENTRY(reg, &monitor->registrations, struct audio_state_registration, entry)
    {
        if (reg->id != registration) continue;
        list_remove(&reg->entry);
        free(reg);
        break;
    }
    active = monitor->active_id;
    if (active && GetCurrentThreadId() != monitor->worker_id)
        while (monitor->active_id == active)
            SleepConditionVariableCS(&monitor->wake, &monitor->lock, INFINITE);
    LeaveCriticalSection(&monitor->lock);
}

static const struct IAudioStateMonitorVtbl monitor_vtbl =
{
    monitor_QueryInterface,
    monitor_AddRef,
    monitor_Release,
    monitor_RegisterCallback,
    monitor_UnregisterCallback,
    monitor_GetSoundLevel,
};

HRESULT WINAPI __wine_create_render_audio_state_monitor(AUDIO_STREAM_CATEGORY category, ERole role,
        IAudioStateMonitor **out)
{
    struct audio_state_monitor *monitor;
    HRESULT hr;

    TRACE("category %u, role %u, out %p.\n", category, role, out);
    if (!out) return E_POINTER;
    *out = NULL;
    if ((unsigned int)category > AudioCategory_VoiceTyping || (unsigned int)role >= ERole_enum_count)
        return E_INVALIDARG;
    if (!(monitor = calloc(1, sizeof(*monitor)))) return E_OUTOFMEMORY;

    init_audio_driver();
    if (FAILED(hr = MMDevEnum_Create(&IID_IMMDeviceEnumerator, (void **)&monitor->enumerator)))
    {
        free(monitor);
        return hr;
    }

    monitor->IAudioStateMonitor_iface.lpVtbl = &monitor_vtbl;
    monitor->ref = 1;
    monitor->category = category;
    monitor->role = role;
    InitializeCriticalSection(&monitor->lock);
    InitializeConditionVariable(&monitor->wake);
    list_init(&monitor->registrations);
    *out = &monitor->IAudioStateMonitor_iface;
    return S_OK;
}
