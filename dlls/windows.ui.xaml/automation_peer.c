/* FrameworkElementAutomationPeer statics.  Peer construction is not implemented. */
#include "private.h"
static const GUID statics_iid = {0xb9c0b997,0x2820,0x44a1,{0xa5,0xa8,0x9b,0x80,0x1e,0xdc,0x26,0x9e}};
struct factory { IActivationFactory activation; IInspectable statics; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &statics_iid)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR value[] = L"Windows.UI.Xaml.Automation.Peers.FrameworkElementAutomationPeer"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IInspectable *iface, REFIID iid, void **out) { return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI statics_iids(IInspectable *iface, ULONG *count, IID **iids) { return factory_iids(NULL, count, iids); }
static HRESULT WINAPI statics_name(IInspectable *iface, HSTRING *out) { return factory_name(NULL, out); }
static HRESULT WINAPI statics_trust(IInspectable *iface, TrustLevel *out) { return factory_trust(NULL, out); }
static HRESULT WINAPI from_element(IInspectable *iface, IInspectable *element, IInspectable **out)
{ IInspectable *ui = NULL; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!element) return E_INVALIDARG; hr = IInspectable_QueryInterface(element, &xaml_iid_ui_element, (void **)&ui); if (ui) IInspectable_Release(ui); return hr; }
static HRESULT WINAPI create_peer(IInspectable *iface, IInspectable *element, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const struct { IInspectableVtbl inspectable; HRESULT (WINAPI *from_element)(IInspectable *, IInspectable *, IInspectable **); HRESULT (WINAPI *create_peer)(IInspectable *, IInspectable *, IInspectable **); } statics_vtbl =
{ {statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust}, from_element, create_peer };
static struct factory factory = {{&factory_vtbl}, {&statics_vtbl.inspectable}};
IActivationFactory *xaml_automation_peer_factory = &factory.activation;
