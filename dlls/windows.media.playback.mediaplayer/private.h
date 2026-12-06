/* WinRT Windows.Media.Playback.MediaPlayer Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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

#ifndef __WINE_WINDOWS_MEDIA_PLAYBACK_MEDIAPLAYER_PRIVATE_H
#define __WINE_WINDOWS_MEDIA_PLAYBACK_MEDIAPLAYER_PRIVATE_H

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "activation.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Media
#define WIDL_using_Windows_Media_Playback
#include "windows.media.playback.h"
#include "systemmediatransportcontrolsinterop.h"

/* These interfaces are not yet declared by the public Media.Playback IDL.
 * Preserve the Windows vtable order. Unsupported runtime classes use their
 * IInspectable ABI pointer types here. */
enum media_playback_state
{
    MediaPlaybackState_None,
    MediaPlaybackState_Opening,
    MediaPlaybackState_Buffering,
    MediaPlaybackState_Playing,
    MediaPlaybackState_Paused,
};
typedef enum media_playback_state MediaPlaybackState;

DEFINE_GUID(IID_IMediaPlayer3, 0xee0660da, 0x031b, 0x4feb, 0xbd, 0x9b, 0x92, 0xe0, 0xa0, 0xa8, 0xd2, 0x99);
typedef struct IMediaPlaybackSession IMediaPlaybackSession;
typedef struct IMediaPlayer3 { const struct IMediaPlayer3Vtbl *lpVtbl; } IMediaPlayer3;
struct IMediaPlayer3Vtbl
{
    HRESULT (WINAPI *QueryInterface)(IMediaPlayer3 *iface, REFIID iid, void **out);
    ULONG (WINAPI *AddRef)(IMediaPlayer3 *iface);
    ULONG (WINAPI *Release)(IMediaPlayer3 *iface);
    HRESULT (WINAPI *GetIids)(IMediaPlayer3 *iface, ULONG *count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IMediaPlayer3 *iface, HSTRING *name);
    HRESULT (WINAPI *GetTrustLevel)(IMediaPlayer3 *iface, TrustLevel *level);
    HRESULT (WINAPI *IsMutedChanged)(IMediaPlayer3 *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveIsMutedChanged)(IMediaPlayer3 *iface, EventRegistrationToken token);
    HRESULT (WINAPI *SourceChanged)(IMediaPlayer3 *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveSourceChanged)(IMediaPlayer3 *iface, EventRegistrationToken token);
    HRESULT (WINAPI *AudioBalance)(IMediaPlayer3 *iface, DOUBLE *value);
    HRESULT (WINAPI *SetAudioBalance)(IMediaPlayer3 *iface, DOUBLE value);
    HRESULT (WINAPI *RealTimePlayback)(IMediaPlayer3 *iface, boolean *value);
    HRESULT (WINAPI *SetRealTimePlayback)(IMediaPlayer3 *iface, boolean value);
    HRESULT (WINAPI *StereoscopicVideoRenderMode)(IMediaPlayer3 *iface, INT32 *value);
    HRESULT (WINAPI *SetStereoscopicVideoRenderMode)(IMediaPlayer3 *iface, INT32 value);
    HRESULT (WINAPI *BreakManager)(IMediaPlayer3 *iface, IInspectable **value);
    HRESULT (WINAPI *CommandManager)(IMediaPlayer3 *iface, IInspectable **value);
    HRESULT (WINAPI *AudioDevice)(IMediaPlayer3 *iface, IInspectable **value);
    HRESULT (WINAPI *SetAudioDevice)(IMediaPlayer3 *iface, IInspectable *value);
    HRESULT (WINAPI *TimelineController)(IMediaPlayer3 *iface, IInspectable **value);
    HRESULT (WINAPI *SetTimelineController)(IMediaPlayer3 *iface, IInspectable *value);
    HRESULT (WINAPI *TimelineControllerPositionOffset)(IMediaPlayer3 *iface, TimeSpan *value);
    HRESULT (WINAPI *SetTimelineControllerPositionOffset)(IMediaPlayer3 *iface, TimeSpan value);
    HRESULT (WINAPI *PlaybackSession)(IMediaPlayer3 *iface, IMediaPlaybackSession **value);
    HRESULT (WINAPI *StepForwardOneFrame)(IMediaPlayer3 *iface);
    HRESULT (WINAPI *StepBackwardOneFrame)(IMediaPlayer3 *iface);
    HRESULT (WINAPI *GetAsCastingSource)(IMediaPlayer3 *iface, IInspectable **value);
};
DEFINE_GUID(IID_IMediaPlaybackSession, 0xc32b683d, 0x0407, 0x41ba, 0x89, 0x46, 0x8b, 0x34, 0x5a, 0x5a, 0x54, 0x35);
struct IMediaPlaybackSession { const struct IMediaPlaybackSessionVtbl *lpVtbl; };
struct IMediaPlaybackSessionVtbl
{
    HRESULT (WINAPI *QueryInterface)(IMediaPlaybackSession *iface, REFIID iid, void **out);
    ULONG (WINAPI *AddRef)(IMediaPlaybackSession *iface);
    ULONG (WINAPI *Release)(IMediaPlaybackSession *iface);
    HRESULT (WINAPI *GetIids)(IMediaPlaybackSession *iface, ULONG *count, IID **iids);
    HRESULT (WINAPI *GetRuntimeClassName)(IMediaPlaybackSession *iface, HSTRING *name);
    HRESULT (WINAPI *GetTrustLevel)(IMediaPlaybackSession *iface, TrustLevel *level);
    HRESULT (WINAPI *PlaybackStateChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemovePlaybackStateChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *PlaybackRateChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemovePlaybackRateChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *SeekCompleted)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveSeekCompleted)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *BufferingStarted)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveBufferingStarted)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *BufferingEnded)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveBufferingEnded)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *BufferingProgressChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveBufferingProgressChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *DownloadProgressChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveDownloadProgressChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *NaturalDurationChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveNaturalDurationChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *PositionChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemovePositionChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *NaturalVideoSizeChanged)(IMediaPlaybackSession *iface, IUnknown *handler, EventRegistrationToken *token);
    HRESULT (WINAPI *RemoveNaturalVideoSizeChanged)(IMediaPlaybackSession *iface, EventRegistrationToken token);
    HRESULT (WINAPI *MediaPlayer)(IMediaPlaybackSession *iface, IMediaPlayer **value);
    HRESULT (WINAPI *NaturalDuration)(IMediaPlaybackSession *iface, TimeSpan *value);
    HRESULT (WINAPI *Position)(IMediaPlaybackSession *iface, TimeSpan *value);
    HRESULT (WINAPI *SetPosition)(IMediaPlaybackSession *iface, TimeSpan value);
    HRESULT (WINAPI *PlaybackState)(IMediaPlaybackSession *iface, MediaPlaybackState *value);
    HRESULT (WINAPI *CanSeek)(IMediaPlaybackSession *iface, boolean *value);
    HRESULT (WINAPI *CanPause)(IMediaPlaybackSession *iface, boolean *value);
    HRESULT (WINAPI *IsProtected)(IMediaPlaybackSession *iface, boolean *value);
    HRESULT (WINAPI *PlaybackRate)(IMediaPlaybackSession *iface, DOUBLE *value);
    HRESULT (WINAPI *SetPlaybackRate)(IMediaPlaybackSession *iface, DOUBLE value);
    HRESULT (WINAPI *BufferingProgress)(IMediaPlaybackSession *iface, DOUBLE *value);
    HRESULT (WINAPI *DownloadProgress)(IMediaPlaybackSession *iface, DOUBLE *value);
    HRESULT (WINAPI *NaturalVideoHeight)(IMediaPlaybackSession *iface, UINT32 *value);
    HRESULT (WINAPI *NaturalVideoWidth)(IMediaPlaybackSession *iface, UINT32 *value);
    HRESULT (WINAPI *NormalizedSourceRect)(IMediaPlaybackSession *iface, Rect *value);
    HRESULT (WINAPI *SetNormalizedSourceRect)(IMediaPlaybackSession *iface, Rect value);
    HRESULT (WINAPI *StereoscopicVideoPackingMode)(IMediaPlaybackSession *iface, INT32 *value);
    HRESULT (WINAPI *SetStereoscopicVideoPackingMode)(IMediaPlaybackSession *iface, INT32 value);
};

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

#endif
