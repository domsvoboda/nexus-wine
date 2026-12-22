/*
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 */

#ifndef __WINE_AUDIO_STATE_MONITOR_H
#define __WINE_AUDIO_STATE_MONITOR_H

#include <mmdeviceapi.h>
#include <audiosessiontypes.h>

DEFINE_GUID(IID_IAudioStateMonitor, 0x63bd8738, 0xe30d, 0x4c77, 0xbf, 0x5c, 0x83, 0x4e, 0x87, 0xc6, 0x57, 0xe2);

typedef struct IAudioStateMonitor IAudioStateMonitor;
typedef void (CALLBACK *audio_state_monitor_callback)(IAudioStateMonitor *monitor, void *context);
typedef INT64 audio_state_monitor_registration;

enum audio_state_monitor_level
{
    AudioStateMonitor_Muted,
    AudioStateMonitor_Low,
    AudioStateMonitor_Full,
};

struct IAudioStateMonitorVtbl
{
    HRESULT (WINAPI *QueryInterface)(IAudioStateMonitor *iface, REFIID iid, void **out);
    ULONG (WINAPI *AddRef)(IAudioStateMonitor *iface);
    ULONG (WINAPI *Release)(IAudioStateMonitor *iface);
    HRESULT (WINAPI *RegisterCallback)(IAudioStateMonitor *iface, audio_state_monitor_callback cb,
            void *context, audio_state_monitor_registration *registration);
    void (WINAPI *UnregisterCallback)(IAudioStateMonitor *iface, audio_state_monitor_registration registration);
    enum audio_state_monitor_level (WINAPI *GetSoundLevel)(IAudioStateMonitor *iface);
};

struct IAudioStateMonitor
{
    const struct IAudioStateMonitorVtbl *lpVtbl;
};

#endif
