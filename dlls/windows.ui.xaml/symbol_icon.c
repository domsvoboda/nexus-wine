/* Symbol icon properties. */
#include "private.h"
#include <stdlib.h>
struct symbol_icon { ISymbolIcon iface; IIconElement icon; LONG ref; INT32 symbol; IInspectable *foreground; };
static struct symbol_icon *from_symbol(ISymbolIcon *iface) { return CONTAINING_RECORD(iface, struct symbol_icon, iface); }
static HRESULT WINAPI symbol_query(ISymbolIcon *iface, REFIID iid, void **out)
{ struct symbol_icon *s = from_symbol(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_ISymbolIcon)) *out = iface; else if (IsEqualGUID(iid, &IID_IIconElement)) *out = &s->icon; else return E_NOINTERFACE; ISymbolIcon_AddRef(iface); return S_OK; }
static ULONG WINAPI symbol_addref(ISymbolIcon *iface) { return InterlockedIncrement(&from_symbol(iface)->ref); }
static ULONG WINAPI symbol_release(ISymbolIcon *iface) { struct symbol_icon *s = from_symbol(iface); ULONG ref = InterlockedDecrement(&s->ref); if (!ref) { if (s->foreground) IInspectable_Release(s->foreground); free(s); } return ref; }
static HRESULT WINAPI symbol_iids(ISymbolIcon *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI symbol_name(ISymbolIcon *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.SymbolIcon"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI symbol_trust(ISymbolIcon *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI symbol_get(ISymbolIcon *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_symbol(iface)->symbol; return S_OK; }
static HRESULT WINAPI symbol_set(ISymbolIcon *iface, INT32 value) { from_symbol(iface)->symbol = value; return S_OK; }
static const ISymbolIconVtbl symbol_vtbl = {symbol_query, symbol_addref, symbol_release, symbol_iids, symbol_name, symbol_trust, symbol_get, symbol_set};
DEFINE_IINSPECTABLE_(icon, IIconElement, struct symbol_icon, from_icon, icon, &impl->iface)
static HRESULT WINAPI icon_get_foreground(IIconElement *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_icon(iface)->foreground; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI icon_set_foreground(IIconElement *iface, IInspectable *value) { struct symbol_icon *s = from_icon(iface); IInspectable *old = s->foreground; if (value) IInspectable_AddRef(value); s->foreground = value; if (old) IInspectable_Release(old); return S_OK; }
static const IIconElementVtbl icon_vtbl = {icon_QueryInterface, icon_AddRef, icon_Release, icon_GetIids, icon_GetRuntimeClassName, icon_GetTrustLevel, icon_get_foreground, icon_set_foreground};
HRESULT xaml_create_symbol_icon(INT32 symbol, IInspectable **out)
{ struct symbol_icon *s; if (!out) return E_POINTER; *out = NULL; if (!(s = calloc(1, sizeof(*s)))) return E_OUTOFMEMORY; s->iface.lpVtbl = &symbol_vtbl; s->icon.lpVtbl = &icon_vtbl; s->ref = 1; s->symbol = symbol; *out = (IInspectable *)&s->iface; return S_OK; }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return symbol_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return symbol_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return symbol_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return xaml_create_symbol_icon(0, out); }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_symbol_icon_factory = &factory;
