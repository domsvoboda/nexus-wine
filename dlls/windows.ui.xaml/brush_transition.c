/* Brush transition settings. Animated interpolation is not yet implemented. */
#include "private.h"
#include <stdlib.h>
struct brush_transition { IBrushTransition iface; LONG ref; INT64 duration; };
static struct brush_transition *from_transition(IBrushTransition *iface) { return CONTAINING_RECORD(iface, struct brush_transition, iface); }
static HRESULT WINAPI query(IBrushTransition *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IBrushTransition)) return E_NOINTERFACE; *out = iface; IBrushTransition_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IBrushTransition *iface) { return InterlockedIncrement(&from_transition(iface)->ref); }
static ULONG WINAPI release(IBrushTransition *iface) { struct brush_transition *t = from_transition(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) free(t); return ref; }
static HRESULT WINAPI iids(IBrushTransition *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IBrushTransition *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.BrushTransition"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI trust(IBrushTransition *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI get_duration(IBrushTransition *iface, INT64 *out) { if (!out) return E_POINTER; *out = from_transition(iface)->duration; return S_OK; }
static HRESULT WINAPI set_duration(IBrushTransition *iface, INT64 value) { if (value < 0) return E_INVALIDARG; from_transition(iface)->duration = value; return S_OK; }
static const IBrushTransitionVtbl vtbl = {query, addref, release, iids, name, trust, get_duration, set_duration};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct brush_transition *t; if (!out) return E_POINTER; *out = NULL; if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl = &vtbl; t->ref = 1; *out = (IInspectable *)&t->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_brush_transition_factory = &factory;
