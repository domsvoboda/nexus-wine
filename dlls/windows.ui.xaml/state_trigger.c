/* Composable base for application-defined visual state triggers. */
#include "private.h"
#include <stdlib.h>

struct state_trigger
{
    IInspectable inner;
    IStateTriggerBase iface;
    IStateTriggerBaseProtected protected;
    LONG ref;
    IInspectable *outer, *dependency_inner, *dependency;
    IWeakReference *grid;
    boolean active;
};
static const GUID trigger_internal_iid = {0xe9036f90,0xdf20,0x4e51,{0xb3,0x0c,0x9e,0x36,0xc1,0x63,0x2f,0x72}};
static struct state_trigger *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct state_trigger, inner); }
static struct state_trigger *from_trigger(IStateTriggerBase *iface) { return CONTAINING_RECORD(iface, struct state_trigger, iface); }
static HRESULT local_query(struct state_trigger *t, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &trigger_internal_iid))
    { *out = &t->inner; IInspectable_AddRef(&t->inner); return S_OK; }
    if (IsEqualGUID(iid, &IID_IStateTriggerBase)) *out = &t->iface;
    else if (IsEqualGUID(iid, &IID_IStateTriggerBaseProtected)) *out = &t->protected;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = t->dependency;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2)) return IInspectable_QueryInterface(t->dependency_inner, iid, out);
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable *)*out); return S_OK;
}
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out) { return local_query(from_inner(iface), iid, out); }
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface)
{ struct state_trigger *t = from_inner(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) { if (t->grid) IWeakReference_Release(t->grid); if (t->dependency_inner) IInspectable_Release(t->dependency_inner); free(t); } return ref; }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.StateTriggerBase"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
static HRESULT WINAPI trigger_query(IStateTriggerBase *iface, REFIID iid, void **out) { struct state_trigger *t = from_trigger(iface); return t->outer ? IInspectable_QueryInterface(t->outer, iid, out) : local_query(t, iid, out); }
static ULONG WINAPI trigger_addref(IStateTriggerBase *iface) { struct state_trigger *t = from_trigger(iface); return t->outer ? IInspectable_AddRef(t->outer) : inner_addref(&t->inner); }
static ULONG WINAPI trigger_release(IStateTriggerBase *iface) { struct state_trigger *t = from_trigger(iface); return t->outer ? IInspectable_Release(t->outer) : inner_release(&t->inner); }
static HRESULT WINAPI trigger_iids(IStateTriggerBase *iface, ULONG *count, IID **out) { return inner_iids(NULL, count, out); }
static HRESULT WINAPI trigger_name(IStateTriggerBase *iface, HSTRING *out) { return inner_name(NULL, out); }
static HRESULT WINAPI trigger_trust(IStateTriggerBase *iface, TrustLevel *out) { return inner_trust(NULL, out); }
static const IStateTriggerBaseVtbl trigger_vtbl = {trigger_query, trigger_addref, trigger_release, trigger_iids, trigger_name, trigger_trust};
DEFINE_IINSPECTABLE_(protected, IStateTriggerBaseProtected, struct state_trigger, from_protected, protected, &impl->iface)
static HRESULT WINAPI set_active(IStateTriggerBaseProtected *iface, boolean active)
{
    struct state_trigger *t = from_protected(iface);
    IInspectable *object = NULL;
    struct xaml_element *element;
    t->active = !!active;
    if (t->grid && SUCCEEDED(IWeakReference_Resolve(t->grid, &xaml_iid_ui_element, &object)) && object)
    { element = xaml_element_from_interface(object); if (element) xaml_element_invalidate(element); IInspectable_Release(object); }
    return S_OK;
}
static const IStateTriggerBaseProtectedVtbl protected_vtbl = {protected_QueryInterface, protected_AddRef, protected_Release, protected_GetIids, protected_GetRuntimeClassName, protected_GetTrustLevel, set_active};
HRESULT xaml_state_trigger_attach(IInspectable *object, IInspectable *grid)
{
    IInspectable *inner = NULL;
    IWeakReferenceSource *source = NULL;
    IWeakReference *weak = NULL;
    struct state_trigger *t;
    HRESULT hr = IInspectable_QueryInterface(object, &trigger_internal_iid, (void **)&inner);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(grid, &IID_IWeakReferenceSource, (void **)&source);
    if (SUCCEEDED(hr)) hr = IWeakReferenceSource_GetWeakReference(source, &weak);
    if (SUCCEEDED(hr)) { t = from_inner(inner); if (t->grid) IWeakReference_Release(t->grid); t->grid = weak; weak = NULL; }
    if (weak) IWeakReference_Release(weak); if (source) IWeakReferenceSource_Release(source); if (inner) IInspectable_Release(inner); return hr;
}
HRESULT xaml_state_trigger_is_active(IInspectable *object, boolean *active)
{
    IInspectable *inner = NULL; HRESULT hr;
    if (!active) return E_POINTER; *active = FALSE;
    hr = IInspectable_QueryInterface(object, &trigger_internal_iid, (void **)&inner);
    if (SUCCEEDED(hr)) { *active = from_inner(inner)->active; IInspectable_Release(inner); }
    return hr;
}
struct trigger_factory { IActivationFactory activation; IStateTriggerBaseFactory factory; };
static struct trigger_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IActivationFactory) || IsEqualGUID(iid,&IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid,&IID_IStateTriggerBaseFactory)) *out = &factory.factory; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return inner_iids(NULL,count,out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return inner_name(NULL,out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return inner_trust(NULL,out); }
static HRESULT create_trigger(IInspectable *outer, IInspectable **inner, IStateTriggerBase **out)
{
    struct state_trigger *t; HRESULT hr;
    if (!inner || !out) return E_POINTER; *inner = NULL; *out = NULL;
    if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY;
    t->inner.lpVtbl = &inner_vtbl; t->iface.lpVtbl = &trigger_vtbl; t->protected.lpVtbl = &protected_vtbl; t->outer = outer; t->ref = 1;
    hr = xaml_create_dependency_base(outer ? outer : (IInspectable *)&t->iface, &t->dependency_inner, &t->dependency);
    if (FAILED(hr)) { free(t); return hr; }
    IInspectable_Release(t->dependency);
    *inner = &t->inner; *out = &t->iface; IStateTriggerBase_AddRef(*out); return S_OK;
}
static HRESULT WINAPI activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query,factory_ref,factory_ref,factory_iids,factory_name,factory_trust,activate};
DEFINE_IINSPECTABLE_(composable, IStateTriggerBaseFactory, struct trigger_factory, from_factory, factory, &impl->activation)
static HRESULT WINAPI factory_create(IStateTriggerBaseFactory *iface, IInspectable *outer, IInspectable **inner, IStateTriggerBase **out) { return create_trigger(outer,inner,out); }
static const IStateTriggerBaseFactoryVtbl composable_vtbl = {composable_QueryInterface,composable_AddRef,composable_Release,composable_GetIids,composable_GetRuntimeClassName,composable_GetTrustLevel,factory_create};
static struct trigger_factory factory = {{&activation_vtbl},{&composable_vtbl}};
IActivationFactory *xaml_state_trigger_base_factory = &factory.activation;
