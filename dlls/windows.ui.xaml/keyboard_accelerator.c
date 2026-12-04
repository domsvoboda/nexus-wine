/* Windows.UI.Xaml.Input.KeyboardAccelerator */
#include "private.h"
#include <stdlib.h>

struct accelerator { IKeyboardAccelerator iface; LONG ref; INT32 key, modifiers; boolean enabled; };
static struct accelerator *impl_from_accelerator(IKeyboardAccelerator *iface)
{ return CONTAINING_RECORD(iface, struct accelerator, iface); }
static HRESULT WINAPI accelerator_query(IKeyboardAccelerator *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IKeyboardAccelerator)) return E_NOINTERFACE;
    *out = iface; IKeyboardAccelerator_AddRef(iface); return S_OK;
}
static ULONG WINAPI accelerator_addref(IKeyboardAccelerator *iface) { return InterlockedIncrement(&impl_from_accelerator(iface)->ref); }
static ULONG WINAPI accelerator_release(IKeyboardAccelerator *iface)
{ struct accelerator *a = impl_from_accelerator(iface); ULONG ref = InterlockedDecrement(&a->ref); if (!ref) free(a); return ref; }
static HRESULT WINAPI accelerator_iids(IKeyboardAccelerator *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI accelerator_name(IKeyboardAccelerator *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.Xaml.Input.KeyboardAccelerator"; if (!name) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, name); }
static HRESULT WINAPI accelerator_trust(IKeyboardAccelerator *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI accelerator_get_key(IKeyboardAccelerator *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = impl_from_accelerator(iface)->key; return S_OK; }
static HRESULT WINAPI accelerator_set_key(IKeyboardAccelerator *iface, INT32 value)
{ if (value < 0 || value > 255) return E_INVALIDARG; impl_from_accelerator(iface)->key = value; return S_OK; }
static HRESULT WINAPI accelerator_get_modifiers(IKeyboardAccelerator *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = impl_from_accelerator(iface)->modifiers; return S_OK; }
static HRESULT WINAPI accelerator_set_modifiers(IKeyboardAccelerator *iface, INT32 value)
{ if (value < 0 || (value & ~15)) return E_INVALIDARG; impl_from_accelerator(iface)->modifiers = value; return S_OK; }
static HRESULT WINAPI accelerator_get_enabled(IKeyboardAccelerator *iface, boolean *out)
{ if (!out) return E_POINTER; *out = impl_from_accelerator(iface)->enabled; return S_OK; }
static HRESULT WINAPI accelerator_set_enabled(IKeyboardAccelerator *iface, boolean value)
{ impl_from_accelerator(iface)->enabled = !!value; return S_OK; }
static HRESULT WINAPI accelerator_get_scope(IKeyboardAccelerator *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI accelerator_set_scope(IKeyboardAccelerator *iface, IInspectable *value)
{ return value ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI accelerator_add_invoked(IKeyboardAccelerator *iface, IUnknown *handler, EventRegistrationToken *token)
{ return E_NOTIMPL; }
static HRESULT WINAPI accelerator_remove_invoked(IKeyboardAccelerator *iface, EventRegistrationToken token)
{ return E_NOTIMPL; }
static const IKeyboardAcceleratorVtbl accelerator_vtbl = {accelerator_query, accelerator_addref, accelerator_release,
    accelerator_iids, accelerator_name, accelerator_trust, accelerator_get_key, accelerator_set_key,
    accelerator_get_modifiers, accelerator_set_modifiers, accelerator_get_enabled, accelerator_set_enabled,
    accelerator_get_scope, accelerator_set_scope, accelerator_add_invoked, accelerator_remove_invoked};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return accelerator_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name) { return accelerator_name(NULL, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level) { return accelerator_trust(NULL, level); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct accelerator *a;
    if (!out) return E_POINTER; *out = NULL;
    if (!(a = calloc(1, sizeof(*a)))) return E_OUTOFMEMORY;
    a->iface.lpVtbl = &accelerator_vtbl; a->ref = 1; a->enabled = TRUE; *out = (IInspectable *)&a->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_keyboard_accelerator_factory = &factory;
