/* Deferred Windows.UI.Xaml.Controls.ControlTemplate. */
#include "private.h"
#include <stdlib.h>

struct control_template
{
    IControlTemplate iface;
    IFrameworkTemplate framework;
    LONG ref;
    TypeName target;
    BYTE *xbf;
    UINT32 size, section;
    BOOL needs_resources;
};
static struct control_template *from_template(IControlTemplate *iface)
{ return CONTAINING_RECORD(iface, struct control_template, iface); }
static HRESULT WINAPI template_query(IControlTemplate *iface, REFIID iid, void **out)
{
    struct control_template *t = from_template(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IControlTemplate)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IFrameworkTemplate)) *out = &t->framework;
    else return E_NOINTERFACE;
    IControlTemplate_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI template_addref(IControlTemplate *iface) { return InterlockedIncrement(&from_template(iface)->ref); }
static ULONG WINAPI template_release(IControlTemplate *iface)
{
    struct control_template *t = from_template(iface);
    ULONG ref = InterlockedDecrement(&t->ref);
    if (!ref) { WindowsDeleteString(t->target.Name); free(t->xbf); free(t); }
    return ref;
}
static HRESULT WINAPI template_iids(IControlTemplate *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI template_name(IControlTemplate *iface, HSTRING *name)
{ static const WCHAR value[] = L"Windows.UI.Xaml.Controls.ControlTemplate"; if (!name) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value) - 1, name); }
static HRESULT WINAPI template_trust(IControlTemplate *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI template_get_target(IControlTemplate *iface, TypeName *out)
{ if (!out) return E_POINTER; out->Kind = from_template(iface)->target.Kind; return WindowsDuplicateString(from_template(iface)->target.Name, &out->Name); }
static HRESULT WINAPI template_set_target(IControlTemplate *iface, TypeName value)
{
    struct control_template *t = from_template(iface); HSTRING name; HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(value.Name, &name))) return hr;
    WindowsDeleteString(t->target.Name); t->target.Name = name; t->target.Kind = value.Kind; return S_OK;
}
static const IControlTemplateVtbl template_vtbl = {template_query, template_addref, template_release, template_iids,
    template_name, template_trust, template_get_target, template_set_target};
DEFINE_IINSPECTABLE_(framework, IFrameworkTemplate, struct control_template, from_framework, framework, &impl->iface)
static const IFrameworkTemplateVtbl framework_vtbl = {framework_QueryInterface, framework_AddRef, framework_Release,
    framework_GetIids, framework_GetRuntimeClassName, framework_GetTrustLevel};
HRESULT xaml_control_template_set_xbf(IControlTemplate *iface, const BYTE *data, UINT32 size, UINT32 section, BOOL needs_resources)
{
    struct control_template *t = from_template(iface); BYTE *copy;
    if (iface->lpVtbl != &template_vtbl || !data || !size) return E_INVALIDARG;
    if (!(copy = malloc(size))) return E_OUTOFMEMORY;
    memcpy(copy, data, size); free(t->xbf); t->xbf = copy; t->size = size; t->section = section; t->needs_resources = needs_resources;
    return S_OK;
}
HRESULT xaml_control_template_instantiate(IControlTemplate *iface, IInspectable *owner, IInspectable **out)
{
    struct control_template *t;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!iface || iface->lpVtbl != &template_vtbl || !owner) return E_INVALIDARG;
    t = from_template(iface);
    if (!t->xbf) return E_NOTIMPL;
    return xaml_load_xbf_section(owner, t->xbf, t->size, t->section, out);
}
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return template_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name) { return template_name(NULL, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level) { return template_trust(NULL, level); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct control_template *t;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY;
    t->iface.lpVtbl = &template_vtbl; t->framework.lpVtbl = &framework_vtbl; t->ref = 1;
    *out = (IInspectable *)&t->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_control_template_factory = &factory;
