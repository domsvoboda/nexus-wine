/* User-activity request subscriptions for the current view. */
#include "private.h"
#include <stdlib.h>

static const GUID manager_iid = {0x0c30be4e,0x903d,0x48d6,{0x82,0xd4,0x40,0x43,0xed,0x57,0x79,0x1b}};
static const GUID statics_iid = {0xc0392df1,0x224a,0x432c,{0x81,0xe5,0x0c,0x76,0xb4,0xc4,0xce,0xfa}};
struct activity_event { struct activity_event *next; IUnknown *handler; INT64 token; };
struct manager { IInspectable iface; LONG ref; struct activity_event *events; INT64 next_token; };
struct manager_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *add)(IInspectable *, IUnknown *, EventRegistrationToken *); HRESULT (WINAPI *remove)(IInspectable *, EventRegistrationToken); };
struct statics_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get_for_current_view)(IInspectable *, IInspectable **); };
static struct manager *from_manager(IInspectable *iface) { return CONTAINING_RECORD(iface, struct manager, iface); }
static HRESULT WINAPI manager_query(IInspectable *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &manager_iid)) return E_NOINTERFACE; *out = iface; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI manager_addref(IInspectable *iface) { return InterlockedIncrement(&from_manager(iface)->ref); }
static ULONG WINAPI manager_release(IInspectable *iface)
{ struct manager *m = from_manager(iface); ULONG ref = InterlockedDecrement(&m->ref); if (!ref) { struct activity_event *e, *next; for (e = m->events; e; e = next) { next = e->next; IUnknown_Release(e->handler); free(e); } free(m); } return ref; }
static HRESULT WINAPI common_iids(IInspectable *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI common_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.ApplicationModel.UserActivities.UserActivityRequestManager"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI common_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI manager_add(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ struct manager *m = from_manager(iface); struct activity_event *e; if (!handler || !token) return E_POINTER; if (!(e = malloc(sizeof(*e)))) return E_OUTOFMEMORY; IUnknown_AddRef(handler); e->handler = handler; e->token = ++m->next_token; e->next = m->events; m->events = e; token->value = e->token; return S_OK; }
static HRESULT WINAPI manager_remove(IInspectable *iface, EventRegistrationToken token)
{ struct activity_event **cursor = &from_manager(iface)->events, *e; while (*cursor && (*cursor)->token != token.value) cursor = &(*cursor)->next; if (!(e = *cursor)) return S_OK; *cursor = e->next; IUnknown_Release(e->handler); free(e); return S_OK; }
static const struct manager_vtbl manager_vtbl = {{manager_query, manager_addref, manager_release, common_iids, common_name, common_trust}, manager_add, manager_remove};
struct factory { IActivationFactory activation; IInspectable statics; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &statics_iid)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return common_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return common_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return common_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IInspectable *iface, REFIID iid, void **out) { return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI statics_get_current(IInspectable *iface, IInspectable **out)
{ struct manager *m; if (!out) return E_POINTER; *out = NULL; if (!(m = calloc(1, sizeof(*m)))) return E_OUTOFMEMORY; m->iface.lpVtbl = &manager_vtbl.inspectable; m->ref = 1; *out = &m->iface; return S_OK; }
static const struct statics_vtbl statics_vtbl = {{statics_query, statics_ref, statics_ref, common_iids, common_name, common_trust}, statics_get_current};
static struct factory factory = {{&factory_vtbl}, {&statics_vtbl.inspectable}};
IActivationFactory *user_activity_factory = &factory.activation;
