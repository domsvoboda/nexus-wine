/* Theme transition properties. Playback belongs to the layout animator. */
#include "private.h"
#include <math.h>
#include <stdlib.h>

static const GUID transition_iid = {0x3c677c7c,0x01d0,0x4dce,{0xb3,0x33,0x97,0x6f,0x93,0x31,0x2b,0x08}};
struct theme_transition { IContentThemeTransition iface; LONG ref; unsigned int kind; DOUBLE horizontal, vertical; };
static struct theme_transition *from_transition(IContentThemeTransition *iface) { return CONTAINING_RECORD(iface, struct theme_transition, iface); }
static const GUID *transition_type(unsigned int kind) { return kind == 0 ? &IID_IAddDeleteThemeTransition : kind == 1 ? &IID_IContentThemeTransition : &IID_IReorderThemeTransition; }
static const WCHAR *transition_name(unsigned int kind) { return kind == 0 ? L"Windows.UI.Xaml.Media.Animation.AddDeleteThemeTransition" : kind == 1 ? L"Windows.UI.Xaml.Media.Animation.ContentThemeTransition" : L"Windows.UI.Xaml.Media.Animation.ReorderThemeTransition"; }
static HRESULT WINAPI query(IContentThemeTransition *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &transition_iid) && !IsEqualGUID(iid, transition_type(from_transition(iface)->kind))) return E_NOINTERFACE; *out = iface; IContentThemeTransition_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IContentThemeTransition *iface) { return InterlockedIncrement(&from_transition(iface)->ref); }
static ULONG WINAPI release(IContentThemeTransition *iface) { struct theme_transition *t = from_transition(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) free(t); return ref; }
static HRESULT WINAPI iids(IContentThemeTransition *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IContentThemeTransition *iface, HSTRING *out) { const WCHAR *text = transition_name(from_transition(iface)->kind); if (!out) return E_POINTER; return WindowsCreateString(text, lstrlenW(text), out); }
static HRESULT WINAPI trust(IContentThemeTransition *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define OFFSET(n) static HRESULT WINAPI get_##n(IContentThemeTransition *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_transition(iface)->n; return S_OK; } static HRESULT WINAPI set_##n(IContentThemeTransition *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_transition(iface)->n = value; return S_OK; }
OFFSET(horizontal) OFFSET(vertical)
#undef OFFSET
static const IContentThemeTransitionVtbl transition_vtbl = {query, addref, release, iids, name, trust, get_horizontal, set_horizontal, get_vertical, set_vertical};
struct factory { IActivationFactory iface; unsigned int kind; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, iface); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { const WCHAR *text = transition_name(from_factory(iface)->kind); if (!out) return E_POINTER; return WindowsCreateString(text, lstrlenW(text), out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct theme_transition *t; if (!out) return E_POINTER; *out = NULL; if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl = &transition_vtbl; t->ref = 1; t->kind = from_factory(iface)->kind; *out = (IInspectable *)&t->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static struct factory add_delete_factory = {{&factory_vtbl}, 0}, content_factory = {{&factory_vtbl}, 1}, reorder_factory = {{&factory_vtbl}, 2};
IActivationFactory *xaml_add_delete_transition_factory = &add_delete_factory.iface, *xaml_content_transition_factory = &content_factory.iface, *xaml_reorder_transition_factory = &reorder_factory.iface;
