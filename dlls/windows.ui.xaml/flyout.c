/* XAML flyout properties and event subscriptions. */
#include "private.h"
#include <stdlib.h>

struct flyout_event { struct flyout_event *next; IUnknown *handler; INT64 token; unsigned int kind; };
struct flyout
{
    IFlyout iface;
    IMenuFlyout menu;
    IFlyoutBase base;
    IFlyoutBase2 base2;
    LONG ref;
    IInspectable *content, *style, *menu_items;
    BOOL menu_mode;
    HSTRING automation_id, automation_name;
    struct flyout_event *events;
    INT64 next_token;
    INT32 placement, overlay, sound;
    boolean focus, focus_disabled;
};
static struct flyout *from_flyout(IFlyout *iface) { return CONTAINING_RECORD(iface, struct flyout, iface); }
static struct flyout *from_base(IFlyoutBase *iface) { return CONTAINING_RECORD(iface, struct flyout, base); }
static struct flyout *from_base2(IFlyoutBase2 *iface) { return CONTAINING_RECORD(iface, struct flyout, base2); }
static HRESULT WINAPI flyout_query(IFlyout *iface, REFIID iid, void **out)
{
    struct flyout *flyout = from_flyout(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || (!flyout->menu_mode && IsEqualGUID(iid, &IID_IFlyout))) *out = iface;
    else if (flyout->menu_mode && IsEqualGUID(iid, &IID_IMenuFlyout)) *out = &flyout->menu;
    else if (IsEqualGUID(iid, &IID_IFlyoutBase)) *out = &flyout->base;
    else if (IsEqualGUID(iid, &IID_IFlyoutBase2)) *out = &flyout->base2;
    else return E_NOINTERFACE;
    IFlyout_AddRef(iface); return S_OK;
}
static ULONG WINAPI flyout_addref(IFlyout *iface) { return InterlockedIncrement(&from_flyout(iface)->ref); }
static ULONG WINAPI flyout_release(IFlyout *iface)
{
    struct flyout *f = from_flyout(iface); struct flyout_event *event;
    ULONG ref = InterlockedDecrement(&f->ref);
    if (!ref) { while ((event = f->events)) { f->events = event->next; IUnknown_Release(event->handler); free(event); } if (f->content) IInspectable_Release(f->content); if (f->style) IInspectable_Release(f->style); if (f->menu_items) IInspectable_Release(f->menu_items); WindowsDeleteString(f->automation_id); WindowsDeleteString(f->automation_name); free(f); }
    return ref;
}
static HRESULT WINAPI flyout_iids(IFlyout *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI flyout_name(IFlyout *iface, HSTRING *out) { const WCHAR *name = iface && from_flyout(iface)->menu_mode ? L"Windows.UI.Xaml.Controls.MenuFlyout" : L"Windows.UI.Xaml.Controls.Flyout"; if (!out) return E_POINTER; return WindowsCreateString(name, wcslen(name), out); }
static HRESULT WINAPI flyout_trust(IFlyout *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT get_object(IInspectable *value, IInspectable **out) { if (!out) return E_POINTER; *out = value; if (value) IInspectable_AddRef(value); return S_OK; }
static HRESULT set_object(IInspectable **slot, IInspectable *value) { IInspectable *old = *slot; if (value) IInspectable_AddRef(value); *slot = value; if (old) IInspectable_Release(old); return S_OK; }
static HRESULT WINAPI flyout_get_content(IFlyout *iface, IInspectable **out) { return get_object(from_flyout(iface)->content, out); }
static HRESULT WINAPI flyout_set_content(IFlyout *iface, IInspectable *value) { return set_object(&from_flyout(iface)->content, value); }
static HRESULT WINAPI flyout_get_style(IFlyout *iface, IInspectable **out) { return get_object(from_flyout(iface)->style, out); }
static HRESULT WINAPI flyout_set_style(IFlyout *iface, IInspectable *value) { return set_object(&from_flyout(iface)->style, value); }
static const IFlyoutVtbl flyout_vtbl = {flyout_query, flyout_addref, flyout_release, flyout_iids, flyout_name, flyout_trust, flyout_get_content, flyout_set_content, flyout_get_style, flyout_set_style};
#define DELEGATE(prefix, type, from) \
static HRESULT WINAPI prefix##_query(type *iface, REFIID iid, void **out) { return flyout_query(&from(iface)->iface, iid, out); } \
static ULONG WINAPI prefix##_addref(type *iface) { return flyout_addref(&from(iface)->iface); } \
static ULONG WINAPI prefix##_release(type *iface) { return flyout_release(&from(iface)->iface); } \
static HRESULT WINAPI prefix##_iids(type *iface, ULONG *count, IID **out) { return flyout_iids(&from(iface)->iface, count, out); } \
static HRESULT WINAPI prefix##_name(type *iface, HSTRING *out) { return flyout_name(&from(iface)->iface, out); } \
static HRESULT WINAPI prefix##_trust(type *iface, TrustLevel *out) { return flyout_trust(&from(iface)->iface, out); }
DELEGATE(base, IFlyoutBase, from_base)
DELEGATE(base2, IFlyoutBase2, from_base2)
#undef DELEGATE
static HRESULT add_event(struct flyout *f, IUnknown *handler, EventRegistrationToken *token, unsigned int kind)
{ struct flyout_event *e; if (!handler || !token) return E_POINTER; if (!(e = malloc(sizeof(*e)))) return E_OUTOFMEMORY; e->handler = handler; IUnknown_AddRef(handler); e->token = ++f->next_token; e->kind = kind; e->next = f->events; f->events = e; token->value = e->token; return S_OK; }
static HRESULT remove_event(struct flyout *f, EventRegistrationToken token, unsigned int kind)
{ struct flyout_event **cursor, *e; for (cursor = &f->events; (e = *cursor); cursor = &e->next) if (e->token == token.value && e->kind == kind) { *cursor = e->next; IUnknown_Release(e->handler); free(e); break; } return S_OK; }
#define EVENT(name, kind) static HRESULT WINAPI add_##name(IFlyoutBase *iface, IUnknown *handler, EventRegistrationToken *token) { return add_event(from_base(iface), handler, token, kind); } static HRESULT WINAPI remove_##name(IFlyoutBase *iface, EventRegistrationToken token) { return remove_event(from_base(iface), token, kind); }
EVENT(opened, 0) EVENT(closed, 1) EVENT(opening, 2)
#undef EVENT
static HRESULT WINAPI base_get_placement(IFlyoutBase *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_base(iface)->placement; return S_OK; }
static HRESULT WINAPI base_set_placement(IFlyoutBase *iface, INT32 value) { if (value < 0 || value > 13) return E_INVALIDARG; from_base(iface)->placement = value; return S_OK; }
static HRESULT WINAPI base_show(IFlyoutBase *iface, IInspectable *target) { return E_NOTIMPL; }
static HRESULT WINAPI base_hide(IFlyoutBase *iface) { return E_NOTIMPL; }
static const IFlyoutBaseVtbl base_vtbl = {base_query, base_addref, base_release, base_iids, base_name, base_trust, base_get_placement, base_set_placement,
    add_opened, remove_opened, add_closed, remove_closed, add_opening, remove_opening, base_show, base_hide};
static HRESULT WINAPI base2_get_target(IFlyoutBase2 *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return S_OK; }
#define BOOL_PROPERTY(name, field) static HRESULT WINAPI base2_get_##name(IFlyoutBase2 *iface, boolean *out) { if (!out) return E_POINTER; *out = from_base2(iface)->field; return S_OK; } static HRESULT WINAPI base2_set_##name(IFlyoutBase2 *iface, boolean value) { from_base2(iface)->field = !!value; return S_OK; }
BOOL_PROPERTY(focus, focus) BOOL_PROPERTY(disabled, focus_disabled)
#undef BOOL_PROPERTY
#define INT_PROPERTY(name, field, max_value) static HRESULT WINAPI base2_get_##name(IFlyoutBase2 *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_base2(iface)->field; return S_OK; } static HRESULT WINAPI base2_set_##name(IFlyoutBase2 *iface, INT32 value) { if (value < 0 || value > max_value) return E_INVALIDARG; from_base2(iface)->field = value; return S_OK; }
INT_PROPERTY(overlay, overlay, 2) INT_PROPERTY(sound, sound, 2)
#undef INT_PROPERTY
static HRESULT WINAPI base2_add_closing(IFlyoutBase2 *iface, IUnknown *handler, EventRegistrationToken *token) { return add_event(from_base2(iface), handler, token, 3); }
static HRESULT WINAPI base2_remove_closing(IFlyoutBase2 *iface, EventRegistrationToken token) { return remove_event(from_base2(iface), token, 3); }
static const IFlyoutBase2Vtbl base2_vtbl = {base2_query, base2_addref, base2_release, base2_iids, base2_name, base2_trust, base2_get_target, base2_get_focus, base2_set_focus,
    base2_get_overlay, base2_set_overlay, base2_get_disabled, base2_set_disabled, base2_get_sound, base2_set_sound, base2_add_closing, base2_remove_closing};
DEFINE_IINSPECTABLE_(menu, IMenuFlyout, struct flyout, from_menu, menu, &impl->iface)
static HRESULT WINAPI menu_items(IMenuFlyout *iface, IInspectable **out) { return get_object(from_menu(iface)->menu_items, out); }
static HRESULT WINAPI menu_get_style(IMenuFlyout *iface, IInspectable **out) { return get_object(from_menu(iface)->style, out); }
static HRESULT WINAPI menu_set_style(IMenuFlyout *iface, IInspectable *value) { return set_object(&from_menu(iface)->style, value); }
static const IMenuFlyoutVtbl menu_vtbl = {menu_QueryInterface, menu_AddRef, menu_Release, menu_GetIids, menu_GetRuntimeClassName, menu_GetTrustLevel, menu_items, menu_get_style, menu_set_style};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return flyout_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return flyout_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return flyout_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ struct flyout *f; if (!out) return E_POINTER; *out = NULL; if (!(f = calloc(1, sizeof(*f)))) return E_OUTOFMEMORY; f->iface.lpVtbl = &flyout_vtbl; f->menu.lpVtbl = &menu_vtbl; f->base.lpVtbl = &base_vtbl; f->base2.lpVtbl = &base2_vtbl; f->ref = 1; f->focus = TRUE; *out = (IInspectable *)&f->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_flyout_factory = &factory;

HRESULT xaml_flyout_set_automation(IFlyout *iface, BOOL id, HSTRING value)
{
    struct flyout *f = from_flyout(iface);
    HSTRING copy, *slot;
    HRESULT hr;
    if (iface->lpVtbl != &flyout_vtbl) return E_NOINTERFACE;
    if (FAILED(hr = WindowsDuplicateString(value, &copy))) return hr;
    slot = id ? &f->automation_id : &f->automation_name;
    WindowsDeleteString(*slot); *slot = copy;
    return S_OK;
}

static HRESULT WINAPI menu_factory_name(IActivationFactory *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.Controls.MenuFlyout"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI menu_factory_activate(IActivationFactory *iface, IInspectable **out)
{
    IInspectable *object;
    struct flyout *f;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = factory_activate(iface, &object))) return hr;
    f = from_flyout((IFlyout *)object); f->menu_mode = TRUE;
    if (FAILED(hr = xaml_visual_vector_create(7, &f->menu_items))) { IInspectable_Release(object); return hr; }
    *out = (IInspectable *)&f->menu;
    return S_OK;
}
static const IActivationFactoryVtbl menu_factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, menu_factory_name, factory_trust, menu_factory_activate};
static IActivationFactory menu_factory = {&menu_factory_vtbl};
IActivationFactory *xaml_menu_flyout_factory = &menu_factory;
