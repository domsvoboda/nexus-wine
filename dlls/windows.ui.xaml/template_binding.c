/* Internal XBF template-binding value. */
#include "private.h"
#include <stdlib.h>
struct template_binding { IXamlTemplateBinding iface; LONG ref; HSTRING property; };
static struct template_binding *from_iface(IXamlTemplateBinding *iface) { return CONTAINING_RECORD(iface, struct template_binding, iface); }
static HRESULT WINAPI query(IXamlTemplateBinding *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IXamlTemplateBinding)) return E_NOINTERFACE; *out = iface; IXamlTemplateBinding_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IXamlTemplateBinding *iface) { return InterlockedIncrement(&from_iface(iface)->ref); }
static ULONG WINAPI release(IXamlTemplateBinding *iface) { struct template_binding *b = from_iface(iface); ULONG ref = InterlockedDecrement(&b->ref); if (!ref) { WindowsDeleteString(b->property); free(b); } return ref; }
static HRESULT WINAPI iids(IXamlTemplateBinding *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count=0; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IXamlTemplateBinding *iface, HSTRING *out) { static const WCHAR n[] = L"Windows.UI.Xaml.Data.TemplateBinding"; if (!out) return E_POINTER; return WindowsCreateString(n, ARRAY_SIZE(n)-1, out); }
static HRESULT WINAPI trust(IXamlTemplateBinding *iface, TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI get_property(IXamlTemplateBinding *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_iface(iface)->property, out); }
static HRESULT WINAPI put_property(IXamlTemplateBinding *iface, HSTRING value) { HSTRING copy; HRESULT hr=WindowsDuplicateString(value,&copy); if (SUCCEEDED(hr)) { WindowsDeleteString(from_iface(iface)->property); from_iface(iface)->property=copy; } return hr; }
static const IXamlTemplateBindingVtbl vtbl={query,addref,release,iids,name,trust,get_property,put_property};
HRESULT xaml_template_binding_create(IInspectable **out) { struct template_binding *b; if (!out) return E_POINTER; *out=NULL; if (!(b=calloc(1,sizeof(*b)))) return E_OUTOFMEMORY; b->iface.lpVtbl=&vtbl; b->ref=1; *out=(IInspectable *)&b->iface; return S_OK; }
