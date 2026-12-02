/* XAML entrance transition properties. Animation playback is not implemented. */
#include "private.h"
#include <math.h>
#include <stdlib.h>
static const GUID transition_iid = {0x3c677c7c,0x01d0,0x4dce,{0xb3,0x33,0x97,0x6f,0x93,0x31,0x2b,0x08}};
struct entrance { IEntranceThemeTransition iface; LONG ref; DOUBLE horizontal, vertical; boolean stagger; };
static struct entrance *from_entrance(IEntranceThemeTransition *iface) { return CONTAINING_RECORD(iface, struct entrance, iface); }
static HRESULT WINAPI query(IEntranceThemeTransition *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IEntranceThemeTransition) && !IsEqualGUID(iid, &transition_iid)) return E_NOINTERFACE; *out = iface; IEntranceThemeTransition_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IEntranceThemeTransition *iface) { return InterlockedIncrement(&from_entrance(iface)->ref); }
static ULONG WINAPI release(IEntranceThemeTransition *iface) { struct entrance *e = from_entrance(iface); ULONG ref = InterlockedDecrement(&e->ref); if (!ref) free(e); return ref; }
static HRESULT WINAPI iids(IEntranceThemeTransition *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IEntranceThemeTransition *iface, HSTRING *out) { static const WCHAR value[] = L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, out); }
static HRESULT WINAPI trust(IEntranceThemeTransition *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define OFFSET(n) static HRESULT WINAPI get_##n(IEntranceThemeTransition *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_entrance(iface)->n; return S_OK; } static HRESULT WINAPI set_##n(IEntranceThemeTransition *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_entrance(iface)->n = value; return S_OK; }
OFFSET(horizontal)
OFFSET(vertical)
#undef OFFSET
static HRESULT WINAPI get_stagger(IEntranceThemeTransition *iface, boolean *out) { if (!out) return E_POINTER; *out = from_entrance(iface)->stagger; return S_OK; }
static HRESULT WINAPI set_stagger(IEntranceThemeTransition *iface, boolean value) { from_entrance(iface)->stagger = !!value; return S_OK; }
static const IEntranceThemeTransitionVtbl vtbl = {query, addref, release, iids, name, trust, get_horizontal, set_horizontal, get_vertical, set_vertical, get_stagger, set_stagger};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct entrance *e; if (!out) return E_POINTER; *out = NULL; if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY; e->iface.lpVtbl = &vtbl; e->ref = 1; e->stagger = TRUE; *out = (IInspectable *)&e->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_entrance_transition_factory = &factory;
