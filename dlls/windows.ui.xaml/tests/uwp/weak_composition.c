/* Check delegation of weak-reference queries by a composable XAML base. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "weakreference.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"

struct outer
{
    IInspectable iface;
    IWeakReferenceSource source;
    IInspectable *inner;
    LONG refs;
    BOOL forward_weak;
    IWeakReference weak;
    LONG weak_refs;
    BOOL supports_weak;
};
static struct outer *outer_from_source(IWeakReferenceSource *source)
{ return CONTAINING_RECORD(source, struct outer, source); }
static HRESULT WINAPI outer_query(IInspectable *iface, REFIID iid, void **out)
{
    struct outer *outer = CONTAINING_RECORD(iface, struct outer, iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        if (outer->forward_weak && outer->inner) return IInspectable_QueryInterface(outer->inner, iid, out);
        *out = &outer->source;
    }
    else if (outer->inner) return IInspectable_QueryInterface(outer->inner, iid, out);
    else return E_NOINTERFACE;
    IInspectable_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI outer_addref(IInspectable *iface)
{ return InterlockedIncrement(&CONTAINING_RECORD(iface, struct outer, iface)->refs); }
static ULONG WINAPI outer_release(IInspectable *iface)
{
    struct outer *outer = CONTAINING_RECORD(iface, struct outer, iface);
    ULONG refs = InterlockedDecrement(&outer->refs);
    if (!refs && outer->inner) { IInspectable *inner = outer->inner; outer->inner = NULL; IInspectable_Release(inner); }
    return refs;
}
static HRESULT WINAPI outer_iids(IInspectable *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI outer_name(IInspectable *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI outer_trust(IInspectable *iface, TrustLevel *out) { return E_NOTIMPL; }
static IInspectableVtbl outer_vtbl = {outer_query, outer_addref, outer_release, outer_iids, outer_name, outer_trust};
static HRESULT WINAPI source_query(IWeakReferenceSource *source, REFIID iid, void **out)
{ return outer_query(&outer_from_source(source)->iface, iid, out); }
static ULONG WINAPI source_addref(IWeakReferenceSource *source) { return outer_addref(&outer_from_source(source)->iface); }
static ULONG WINAPI source_release(IWeakReferenceSource *source) { return outer_release(&outer_from_source(source)->iface); }
static HRESULT WINAPI weak_query(IWeakReference *weak, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IWeakReference)) return E_NOINTERFACE;
    *out = weak; IWeakReference_AddRef(weak); return S_OK;
}
static ULONG WINAPI weak_addref(IWeakReference *weak)
{ return InterlockedIncrement(&CONTAINING_RECORD(weak, struct outer, weak)->weak_refs); }
static ULONG WINAPI weak_release(IWeakReference *weak)
{ return InterlockedDecrement(&CONTAINING_RECORD(weak, struct outer, weak)->weak_refs); }
static HRESULT WINAPI weak_resolve(IWeakReference *weak, REFIID iid, IInspectable **out)
{
    struct outer *outer = CONTAINING_RECORD(weak, struct outer, weak);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!outer->refs) return S_OK;
    return outer_query(&outer->iface, iid, (void **)out);
}
static IWeakReferenceVtbl weak_vtbl = {weak_query, weak_addref, weak_release, weak_resolve};
static HRESULT WINAPI source_get(IWeakReferenceSource *source, IWeakReference **out)
{
    struct outer *outer = outer_from_source(source);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!outer->supports_weak) return E_NOTIMPL;
    *out = &outer->weak; IWeakReference_AddRef(*out); return S_OK;
}
static IWeakReferenceSourceVtbl source_vtbl = {source_query, source_addref, source_release, source_get};

int main(void)
{
    static const IID dependency_iid = {0x5c526665,0xf60e,0x4912,{0xaf,0x59,0x5f,0xe0,0x68,0x0f,0x08,0x9d}};
    struct outer outer = {.iface = {&outer_vtbl}, .source = {&source_vtbl}, .refs = 1, .weak = {&weak_vtbl}};
    IUserControlFactory *factory;
    IResourceDictionaryFactory *dictionary_factory;
    IResourceDictionary *dictionary;
    IInspectable *inner;
    IInspectable *dependency;
    IUserControl *control;
    IWeakReferenceSource *source;
    IUnknown *identity;
    HSTRING name;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    WindowsCreateString(L"Windows.UI.Xaml.Controls.UserControl", 36, &name);
    hr = RoGetActivationFactory(name, &IID_IUserControlFactory, (void **)&factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 2;
    hr = IUserControlFactory_CreateInstance(factory, &outer.iface, &inner, &control);
    if (FAILED(hr)) return 3;
    outer.inner = inner;
    hr = IInspectable_QueryInterface(inner, &IID_IWeakReferenceSource, (void **)&source);
    if (FAILED(hr) || source != &outer.source) return 4;
    hr = IWeakReferenceSource_QueryInterface(source, &IID_IUnknown, (void **)&identity);
    if (FAILED(hr) || identity != (IUnknown *)&outer.iface) return 5;
    IUnknown_Release(identity);
    IWeakReferenceSource_Release(source);
    outer.forward_weak = TRUE;
    source = (void *)0xdeadbeef;
    hr = IInspectable_QueryInterface(inner, &IID_IWeakReferenceSource, (void **)&source);
    if (hr != E_NOINTERFACE || source) return 6;
    outer.inner = NULL;
    IUserControl_Release(control);
    IInspectable_Release(inner);
    if (outer.refs != 1) return 7;
    outer.supports_weak = TRUE;
    hr = IUserControlFactory_CreateInstance(factory, &outer.iface, &inner, &control);
    if (FAILED(hr)) return 14;
    outer.inner = inner; outer.forward_weak = TRUE;
    hr = IInspectable_QueryInterface(inner, &IID_IWeakReferenceSource, (void **)&source);
    if (FAILED(hr)) return 15;
    hr = IWeakReferenceSource_QueryInterface(source, &IID_IUnknown, (void **)&identity);
    if (FAILED(hr) || identity != (IUnknown *)&outer.iface) return 16;
    IUnknown_Release(identity);
    {
        IWeakReference *weak;
        IInspectable *resolved;
        hr = IWeakReferenceSource_GetWeakReference(source, &weak);
        IWeakReferenceSource_Release(source);
        if (FAILED(hr)) return 17;
        hr = IWeakReference_Resolve(weak, &IID_IInspectable, &resolved);
        if (FAILED(hr) || resolved != &outer.iface) return 18;
        IInspectable_Release(resolved);
        IUserControl_Release(control);
        if (IInspectable_Release(&outer.iface)) return 19;
        resolved = (void *)0xdeadbeef;
        hr = IWeakReference_Resolve(weak, &IID_IInspectable, &resolved);
        if (FAILED(hr) || resolved) return 20;
        IWeakReference_Release(weak);
        if (outer.weak_refs) return 21;
    }
    IUserControlFactory_Release(factory);
    outer.refs = 1; outer.supports_weak = FALSE;
    outer.forward_weak = FALSE;
    WindowsCreateString(L"Windows.UI.Xaml.ResourceDictionary", 34, &name);
    hr = RoGetActivationFactory(name, &IID_IResourceDictionaryFactory, (void **)&dictionary_factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return 8;
    hr = IResourceDictionaryFactory_CreateInstance(dictionary_factory, &outer.iface, &inner, &dictionary);
    if (FAILED(hr)) return 9;
    outer.inner = inner;
    hr = IResourceDictionary_QueryInterface(dictionary, &IID_IUnknown, (void **)&identity);
    if (FAILED(hr) || identity != (IUnknown *)&outer.iface) return 10;
    IUnknown_Release(identity);
    hr = IInspectable_QueryInterface(inner, &dependency_iid, (void **)&dependency);
    if (FAILED(hr)) return 11;
    hr = IInspectable_QueryInterface(dependency, &IID_IUnknown, (void **)&identity);
    if (FAILED(hr) || identity != (IUnknown *)&outer.iface) return 12;
    IUnknown_Release(identity); IInspectable_Release(dependency);
    outer.inner = NULL;
    IResourceDictionary_Release(dictionary); IInspectable_Release(inner);
    IResourceDictionaryFactory_Release(dictionary_factory);
    if (outer.refs != 1) return 13;
    RoUninitialize();
    return 0;
}
