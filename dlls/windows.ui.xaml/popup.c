/* Closed Popup object; opening requires a separate overlay visual root. */
#include "private.h"
#include "weakref.h"
#include <math.h>
#include <stdlib.h>
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
struct popup_event { struct popup_event *next; IUnknown *handler; INT64 token; BOOL opened; };
static const IPopupVtbl popup_vtbl;
struct popup { IPopup iface; struct xaml_element element; struct weak_reference_source weak_source; IInspectable *framework_inner, *framework, *dependency, *child, *transitions; DOUBLE horizontal, vertical; INT32 overlay_mode; boolean light_dismiss; struct popup_event *events; INT64 next_token; };
static struct popup *impl_from_popup(IPopup *iface) { return CONTAINING_RECORD(iface, struct popup, iface); }
static HRESULT WINAPI popup_query(IPopup *iface, REFIID iid, void **out)
{
    struct popup *p = impl_from_popup(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IPopup)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &p->weak_source.IWeakReferenceSource_iface;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2) || (IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(p->framework_inner, iid, out);
    else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = p->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = p->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &p->element.ui;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &p->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &p->element.ui5;
    else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &p->element.ui7;
    else return E_NOINTERFACE;
    IPopup_AddRef(iface); return S_OK;
}
static ULONG WINAPI popup_addref(IPopup *iface) { return weak_reference_strong_add_ref(&impl_from_popup(iface)->weak_source); }
static ULONG WINAPI popup_release(IPopup *iface)
{
    struct popup *p = impl_from_popup(iface); ULONG ref = weak_reference_strong_release(&p->weak_source);
    if (!ref) { struct popup_event *event, *next; for (event = p->events; event; event = next) { next = event->next; IUnknown_Release(event->handler); free(event); } if (p->child) { struct xaml_element *child = xaml_element_from_interface(p->child); if (child && child->parent == &p->element) child->parent = NULL; IInspectable_Release(p->child); } if (p->transitions) IInspectable_Release(p->transitions); if (p->framework_inner) IInspectable_Release(p->framework_inner); xaml_element_cleanup(&p->element); free(p); }
    return ref;
}
static HRESULT WINAPI popup_iids(IPopup *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI popup_name(IPopup *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Primitives.Popup"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI popup_trust(IPopup *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI popup_get_child(IPopup *iface, IInspectable **out) { if (!out) return E_POINTER; *out = impl_from_popup(iface)->child; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI popup_set_child(IPopup *iface, IInspectable *value)
{
    struct popup *p = impl_from_popup(iface); struct xaml_element *child, *old, *ancestor; IInspectable *ui = NULL; HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&ui))) return hr;
    child = xaml_element_from_interface(ui); old = xaml_element_from_interface(p->child);
    if (child && child != old) { for (ancestor = &p->element; ancestor && ancestor != child; ancestor = ancestor->parent) ; if (ancestor || child->parent || child->hwnd) { IInspectable_Release(ui); return E_INVALIDARG; } }
    if (old && old->parent == &p->element) old->parent = NULL;
    if (p->child) IInspectable_Release(p->child); p->child = ui; if (child) child->parent = &p->element;
    return S_OK;
}
static HRESULT WINAPI popup_get_open(IPopup *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI popup_set_open(IPopup *iface, boolean value) { return value ? E_NOTIMPL : S_OK; }
#define OFFSET_METHODS(name, field) \
static HRESULT WINAPI popup_get_##name(IPopup *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = impl_from_popup(iface)->field; return S_OK; } \
static HRESULT WINAPI popup_set_##name(IPopup *iface, DOUBLE value) { if (!isfinite(value)) return E_INVALIDARG; impl_from_popup(iface)->field = value; return S_OK; }
OFFSET_METHODS(horizontal, horizontal)
OFFSET_METHODS(vertical, vertical)
#undef OFFSET_METHODS
static HRESULT WINAPI popup_get_transitions(IPopup *iface, IInspectable **out) { if (!out) return E_POINTER; *out = impl_from_popup(iface)->transitions; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI popup_set_transitions(IPopup *iface, IInspectable *value) { struct popup *p = impl_from_popup(iface); ITransitionVector *vector; HRESULT hr; if (value) { if (FAILED(hr = IInspectable_QueryInterface(value, &IID_ITransitionVector, (void **)&vector))) return hr; ITransitionVector_Release(vector); IInspectable_AddRef(value); } if (p->transitions) IInspectable_Release(p->transitions); p->transitions = value; return S_OK; }
static HRESULT WINAPI popup_get_dismiss(IPopup *iface, boolean *out) { if (!out) return E_POINTER; *out = impl_from_popup(iface)->light_dismiss; return S_OK; }
static HRESULT WINAPI popup_set_dismiss(IPopup *iface, boolean value) { impl_from_popup(iface)->light_dismiss = !!value; return S_OK; }
HRESULT xaml_popup_set_overlay_mode(IPopup *iface, INT32 value)
{ if (iface->lpVtbl != &popup_vtbl) return E_NOINTERFACE; if (value < 0 || value > 2) return E_INVALIDARG; impl_from_popup(iface)->overlay_mode = value; return S_OK; }
static HRESULT add_event(IPopup *iface, IUnknown *handler, EventRegistrationToken *token, BOOL opened)
{
    struct popup *p = impl_from_popup(iface); struct popup_event *event;
    if (!handler || !token) return E_POINTER;
    if (!(event = malloc(sizeof(*event)))) return E_OUTOFMEMORY;
    IUnknown_AddRef(handler); event->handler = handler; event->opened = opened; event->token = ++p->next_token;
    event->next = p->events; p->events = event; token->value = event->token; return S_OK;
}
static HRESULT remove_event(IPopup *iface, EventRegistrationToken token, BOOL opened)
{
    struct popup_event **cursor = &impl_from_popup(iface)->events, *event;
    while (*cursor && ((*cursor)->token != token.value || (*cursor)->opened != opened)) cursor = &(*cursor)->next;
    if (!(event = *cursor)) return S_OK;
    *cursor = event->next; IUnknown_Release(event->handler); free(event); return S_OK;
}
static HRESULT WINAPI popup_add_opened(IPopup *iface, IUnknown *handler, EventRegistrationToken *token) { return add_event(iface, handler, token, TRUE); }
static HRESULT WINAPI popup_remove_opened(IPopup *iface, EventRegistrationToken token) { return remove_event(iface, token, TRUE); }
static HRESULT WINAPI popup_add_closed(IPopup *iface, IUnknown *handler, EventRegistrationToken *token) { return add_event(iface, handler, token, FALSE); }
static HRESULT WINAPI popup_remove_closed(IPopup *iface, EventRegistrationToken token) { return remove_event(iface, token, FALSE); }
static const IPopupVtbl popup_vtbl = {popup_query, popup_addref, popup_release, popup_iids, popup_name, popup_trust, popup_get_child, popup_set_child, popup_get_open, popup_set_open, popup_get_horizontal, popup_set_horizontal, popup_get_vertical, popup_set_vertical, popup_get_transitions, popup_set_transitions, popup_get_dismiss, popup_set_dismiss, popup_add_opened, popup_remove_opened, popup_add_closed, popup_remove_closed};
static LONG popup_measure(struct xaml_element *element, HDC dc, LONG width) { return 0; }
static void popup_draw(struct xaml_element *element, HDC dc, const RECT *bounds) { }
static struct xaml_element *popup_hit(struct xaml_element *element, POINT point) { return NULL; }
static const struct xaml_element_ops popup_ops = {popup_measure, popup_draw, popup_hit};
struct popup_factory { IActivationFactory activation; IPopupStatics statics; };
static struct popup_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IPopupStatics)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return popup_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return popup_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return popup_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct popup *p; HRESULT hr; if (!out) return E_POINTER; *out = NULL;
    if (!(p = calloc(1, sizeof(*p)))) return E_OUTOFMEMORY;
    p->iface.lpVtbl = &popup_vtbl;
    if (FAILED(hr = weak_reference_source_init(&p->weak_source, (IUnknown *)&p->iface))) { free(p); return hr; }
    xaml_element_init(&p->element, (IInspectable *)&p->iface, &popup_ops);
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&p->iface, &p->element, &p->framework_inner, &p->framework, &p->dependency))) { weak_reference_strong_release(&p->weak_source); free(p); return hr; }
    *out = (IInspectable *)&p->iface; return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static INIT_ONCE open_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *open_property;
static BOOL CALLBACK create_open_property(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics = NULL; TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    hr = WindowsCreateString(L"IsOpen", 6, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.Primitives.Popup", 41, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &open_property);
    if (statics) IDependencyPropertyStatics_Release(statics);
    WindowsDeleteString(name); WindowsDeleteString(type.Name); WindowsDeleteString(owner.Name); return SUCCEEDED(hr);
}
DEFINE_IINSPECTABLE_(statics, IPopupStatics, struct popup_factory, from_statics, statics, &impl->activation)
static HRESULT WINAPI statics_stub(IPopupStatics *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_open(IPopupStatics *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; if (!InitOnceExecuteOnce(&open_once, create_open_property, NULL, NULL)) return E_FAIL; *out = (IInspectable *)open_property; IInspectable_AddRef(*out); return S_OK; }
static const IPopupStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, statics_stub, statics_open, statics_stub, statics_stub, statics_stub, statics_stub};
static struct popup_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_popup_factory = &factory.activation;
