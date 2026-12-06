/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Windows.Gaming.UI.GameChatOverlay object and placement settings.
 */
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(gamebar);

struct overlay
{
    IGameChatOverlay IGameChatOverlay_iface;
    LONG ref;
    LONG position;
};

static HRESULT WINAPI overlay_QueryInterface(IGameChatOverlay *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IGameChatOverlay)) return E_NOINTERFACE;
    *out = iface;
    IGameChatOverlay_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI overlay_AddRef(IGameChatOverlay *iface)
{
    struct overlay *impl = CONTAINING_RECORD(iface, struct overlay, IGameChatOverlay_iface);
    return InterlockedIncrement(&impl->ref);
}
static ULONG WINAPI overlay_Release(IGameChatOverlay *iface)
{
    struct overlay *impl = CONTAINING_RECORD(iface, struct overlay, IGameChatOverlay_iface);
    return InterlockedDecrement(&impl->ref);
}
static HRESULT WINAPI overlay_GetIids(IGameChatOverlay *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IGameChatOverlay;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI overlay_GetRuntimeClassName(IGameChatOverlay *iface, HSTRING *name)
{
    return WindowsCreateString(RuntimeClass_Windows_Gaming_UI_GameChatOverlay,
        wcslen(RuntimeClass_Windows_Gaming_UI_GameChatOverlay), name);
}
static HRESULT WINAPI overlay_GetTrustLevel(IGameChatOverlay *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI overlay_get_DesiredPosition(IGameChatOverlay *iface, GameChatOverlayPosition *value)
{
    struct overlay *impl = CONTAINING_RECORD(iface, struct overlay, IGameChatOverlay_iface);
    if (!value) return E_POINTER;
    *value = InterlockedCompareExchange(&impl->position, 0, 0);
    return S_OK;
}
static HRESULT WINAPI overlay_put_DesiredPosition(IGameChatOverlay *iface, GameChatOverlayPosition value)
{
    struct overlay *impl = CONTAINING_RECORD(iface, struct overlay, IGameChatOverlay_iface);
    if (value < GameChatOverlayPosition_BottomCenter || value > GameChatOverlayPosition_TopRight) return E_INVALIDARG;
    InterlockedExchange(&impl->position, value);
    return S_OK;
}
static HRESULT WINAPI overlay_AddMessage(IGameChatOverlay *iface, HSTRING sender, HSTRING message, GameChatMessageOrigin origin)
{
    /* Do not claim delivery until an overlay renderer is available. */
    FIXME("iface %p, origin %d: message rendering is not implemented.\n", iface, origin);
    return E_NOTIMPL;
}
static const IGameChatOverlayVtbl overlay_vtbl =
{
    overlay_QueryInterface, overlay_AddRef, overlay_Release, overlay_GetIids,
    overlay_GetRuntimeClassName, overlay_GetTrustLevel, overlay_get_DesiredPosition,
    overlay_put_DesiredPosition, overlay_AddMessage
};
static struct overlay default_overlay = {{&overlay_vtbl}, 1, GameChatOverlayPosition_BottomCenter};

struct overlay_factory
{
    IActivationFactory IActivationFactory_iface;
    IGameChatOverlayStatics IGameChatOverlayStatics_iface;
    LONG ref;
};
static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct overlay_factory *impl = CONTAINING_RECORD(iface, struct overlay_factory, IActivationFactory_iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IGameChatOverlayStatics)) *out = &impl->IGameChatOverlayStatics_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    struct overlay_factory *impl = CONTAINING_RECORD(iface, struct overlay_factory, IActivationFactory_iface);
    return InterlockedIncrement(&impl->ref);
}
static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    struct overlay_factory *impl = CONTAINING_RECORD(iface, struct overlay_factory, IActivationFactory_iface);
    return InterlockedDecrement(&impl->ref);
}
static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IGameChatOverlayStatics;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return overlay_GetRuntimeClassName(&default_overlay.IGameChatOverlay_iface, name);
}
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    return overlay_GetTrustLevel(&default_overlay.IGameChatOverlay_iface, level);
}
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    *instance = NULL;
    return E_ILLEGAL_METHOD_CALL;
}
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};
DEFINE_IINSPECTABLE(statics, IGameChatOverlayStatics, struct overlay_factory, IActivationFactory_iface)
static HRESULT WINAPI statics_GetDefault(IGameChatOverlayStatics *iface, IGameChatOverlay **value)
{
    if (!value) return E_POINTER;
    *value = &default_overlay.IGameChatOverlay_iface;
    IGameChatOverlay_AddRef(*value);
    return S_OK;
}
static const IGameChatOverlayStaticsVtbl statics_vtbl =
{
    statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids,
    statics_GetRuntimeClassName, statics_GetTrustLevel, statics_GetDefault
};
static struct overlay_factory factory = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *gamechat_overlay_factory = &factory.IActivationFactory_iface;
