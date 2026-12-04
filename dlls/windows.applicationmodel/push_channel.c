/* Push-channel requests on hosts without Windows Push Notification Services.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "private.h"
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(model);

/* Windows SDK IPushNotificationChannelManagerStatics, and
 * IAsyncOperation<Windows.Networking.PushNotifications.PushNotificationChannel>.
 * Channel objects are never fabricated by this unavailable-service adapter. */
static const GUID push_statics_iid = {0x8baf9b65,0x77a1,0x4588,{0xbd,0x19,0x86,0x15,0x29,0xa9,0xdc,0xf0}};
static const GUID channel_operation_iid = {0x70945a09,0x331a,0x5e40,{0xb8,0x54,0x66,0xb7,0xa3,0x23,0x3b,0xab}};
static const WCHAR class_name[] = L"Windows.Networking.PushNotifications.PushNotificationChannelManager";
struct push_statics
{
    IActivationFactory factory;
    IInspectable statics;
    LONG ref;
};
struct push_statics_vtbl
{
    IInspectableVtbl inspectable;
    HRESULT (WINAPI *create_for_application)(IInspectable *, IInspectable **);
    HRESULT (WINAPI *create_for_application_id)(IInspectable *, HSTRING, IInspectable **);
    HRESULT (WINAPI *create_for_tile)(IInspectable *, HSTRING, IInspectable **);
};
static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct push_statics *impl = CONTAINING_RECORD(iface, struct push_statics, factory);
    TRACE("push manager iid %s.\n", debugstr_guid(iid));
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface;
    else if (IsEqualGUID(iid, &push_statics_iid)) *out = &impl->statics;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out);
    return S_OK;
}
static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&CONTAINING_RECORD(iface, struct push_statics, factory)->ref);
}
static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&CONTAINING_RECORD(iface, struct push_statics, factory)->ref);
}
static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = push_statics_iid;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    if (!name) return E_POINTER;
    return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name);
}
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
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
DEFINE_IINSPECTABLE_(push, IInspectable, struct push_statics, impl_from_push, statics, &impl->factory)
static HRESULT WINAPI push_create(IInspectable *iface, IInspectable **out)
{
    TRACE("push service unavailable.\n");
    return completed_async_create(&channel_operation_iid, WPN_E_PLATFORM_UNAVAILABLE, 0, out);
}
static HRESULT WINAPI push_create_id(IInspectable *iface, HSTRING id, IInspectable **out)
{
    return push_create(iface, out);
}
static const struct push_statics_vtbl push_vtbl =
{
    {push_QueryInterface, push_AddRef, push_Release, push_GetIids, push_GetRuntimeClassName, push_GetTrustLevel},
    push_create, push_create_id, push_create_id
};
static struct push_statics push_statics = {{&factory_vtbl}, {&push_vtbl.inspectable}, 1};
IActivationFactory *push_channel_factory = &push_statics.factory;
