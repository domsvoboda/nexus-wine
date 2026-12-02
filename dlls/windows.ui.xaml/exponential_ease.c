/* Exponential easing function. */
#include "private.h"
#include <math.h>
#include <stdlib.h>

struct exponential_ease { IExponentialEase iface; IEasingFunctionBase base; LONG ref; DOUBLE exponent; INT32 mode; };
static struct exponential_ease *from_ease(IExponentialEase *iface) { return CONTAINING_RECORD(iface, struct exponential_ease, iface); }
static struct exponential_ease *from_base(IEasingFunctionBase *iface) { return CONTAINING_RECORD(iface, struct exponential_ease, base); }
static HRESULT WINAPI ease_query(IExponentialEase *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IExponentialEase)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IEasingFunctionBase)) *out = &from_ease(iface)->base;
    else return E_NOINTERFACE;
    IExponentialEase_AddRef(iface); return S_OK;
}
static ULONG WINAPI ease_addref(IExponentialEase *iface) { return InterlockedIncrement(&from_ease(iface)->ref); }
static ULONG WINAPI ease_release(IExponentialEase *iface) { struct exponential_ease *ease = from_ease(iface); ULONG ref = InterlockedDecrement(&ease->ref); if (!ref) free(ease); return ref; }
static HRESULT WINAPI ease_iids(IExponentialEase *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI ease_name(IExponentialEase *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.ExponentialEase"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI ease_trust(IExponentialEase *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI ease_get_exponent(IExponentialEase *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = from_ease(iface)->exponent; return S_OK; }
static HRESULT WINAPI ease_set_exponent(IExponentialEase *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; from_ease(iface)->exponent = value; return S_OK; }
static const IExponentialEaseVtbl ease_vtbl = {ease_query, ease_addref, ease_release, ease_iids, ease_name, ease_trust, ease_get_exponent, ease_set_exponent};
static HRESULT WINAPI base_query(IEasingFunctionBase *iface, REFIID iid, void **out) { return ease_query(&from_base(iface)->iface, iid, out); }
static ULONG WINAPI base_addref(IEasingFunctionBase *iface) { return ease_addref(&from_base(iface)->iface); }
static ULONG WINAPI base_release(IEasingFunctionBase *iface) { return ease_release(&from_base(iface)->iface); }
static HRESULT WINAPI base_iids(IEasingFunctionBase *iface, ULONG *count, IID **out) { return ease_iids(&from_base(iface)->iface, count, out); }
static HRESULT WINAPI base_name(IEasingFunctionBase *iface, HSTRING *out) { return ease_name(&from_base(iface)->iface, out); }
static HRESULT WINAPI base_trust(IEasingFunctionBase *iface, TrustLevel *out) { return ease_trust(&from_base(iface)->iface, out); }
static HRESULT WINAPI base_get_mode(IEasingFunctionBase *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_base(iface)->mode; return S_OK; }
static HRESULT WINAPI base_set_mode(IEasingFunctionBase *iface, INT32 value) { if (value < 0 || value > 2) return E_INVALIDARG; from_base(iface)->mode = value; return S_OK; }
static DOUBLE ease_in(DOUBLE value, DOUBLE exponent) { return fabs(exponent) < 0.00001 ? value : (exp(exponent * value) - 1) / (exp(exponent) - 1); }
static HRESULT WINAPI base_ease(IEasingFunctionBase *iface, DOUBLE time, DOUBLE *out)
{
    struct exponential_ease *ease = from_base(iface);
    if (!out) return E_POINTER;
    if (!isfinite(time)) return E_INVALIDARG;
    if (ease->mode == 1) *out = ease_in(time, ease->exponent);
    else if (ease->mode == 0) *out = 1 - ease_in(1 - time, ease->exponent);
    else if (time < 0.5) *out = ease_in(time * 2, ease->exponent) / 2;
    else *out = 1 - ease_in((1 - time) * 2, ease->exponent) / 2;
    return S_OK;
}
static const IEasingFunctionBaseVtbl base_vtbl = {base_query, base_addref, base_release, base_iids, base_name, base_trust, base_get_mode, base_set_mode, base_ease};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return ease_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return ease_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return ease_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct exponential_ease *ease;
    if (!out) return E_POINTER; *out = NULL;
    if (!(ease = calloc(1, sizeof(*ease)))) return E_OUTOFMEMORY;
    ease->iface.lpVtbl = &ease_vtbl; ease->base.lpVtbl = &base_vtbl; ease->ref = 1; ease->exponent = 2; ease->mode = 0;
    *out = (IInspectable *)&ease->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_exponential_ease_factory = &factory;
