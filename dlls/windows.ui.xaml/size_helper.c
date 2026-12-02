/* Windows.UI.Xaml.SizeHelper statics. */
#include "private.h"
#include <math.h>

struct size_factory
{
    IActivationFactory activation;
    ISizeHelperStatics statics;
    LONG ref;
};
static struct size_factory *from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct size_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct size_factory *factory = from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_ISizeHelperStatics)) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.Xaml.SizeHelper"; if (!name) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value) - 1, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, ISizeHelperStatics, struct size_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI statics_empty(ISizeHelperStatics *iface, Size *out)
{ if (!out) return E_POINTER; out->Width = out->Height = -INFINITY; return S_OK; }
static HRESULT WINAPI statics_dimensions(ISizeHelperStatics *iface, FLOAT width, FLOAT height, Size *out)
{ if (!out) return E_POINTER; if (width < 0 || height < 0) return E_INVALIDARG; out->Width = width; out->Height = height; return S_OK; }
static HRESULT WINAPI statics_is_empty(ISizeHelperStatics *iface, Size size, boolean *out)
{ if (!out) return E_POINTER; *out = size.Width < 0; return S_OK; }
static HRESULT WINAPI statics_equals(ISizeHelperStatics *iface, Size left, Size right, boolean *out)
{ if (!out) return E_POINTER; *out = (left.Width == right.Width && left.Height == right.Height); return S_OK; }
static const ISizeHelperStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_empty, statics_dimensions,
    statics_is_empty, statics_equals};
static struct size_factory factory = {{&activation_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *xaml_size_helper_factory = &factory.activation;
