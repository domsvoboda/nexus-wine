/* Placeholder for a deferred XBF element. */
#include "private.h"
#include <stdlib.h>
struct deferred { IInspectable iface; struct xaml_element element; LONG ref; BYTE *xbf; UINT32 size, section; HSTRING name; IInspectable *child; BOOL loading; };
static struct deferred *from_deferred(IInspectable *iface) { return CONTAINING_RECORD(iface, struct deferred, iface); }
static HRESULT WINAPI query(IInspectable *iface, REFIID iid, void **out) { struct deferred *d = from_deferred(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) *out = iface; else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &d->element.ui; else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &d->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &d->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &d->element.ui7; else return E_NOINTERFACE; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI addref(IInspectable *iface) { return InterlockedIncrement(&from_deferred(iface)->ref); }
static ULONG WINAPI release(IInspectable *iface) { struct deferred *d = from_deferred(iface); ULONG ref = InterlockedDecrement(&d->ref); if (!ref) { if (d->child) { struct xaml_element *child = xaml_element_from_interface(d->child); if (child && child->parent == &d->element) child->parent = NULL; IInspectable_Release(d->child); } WindowsDeleteString(d->name); free(d->xbf); xaml_element_cleanup(&d->element); free(d); } return ref; }
static HRESULT WINAPI iids(IInspectable *iface, ULONG *count, IID **values) { if (!count || !values) return E_POINTER; *count = 0; *values = NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IInspectable *iface, HSTRING *out) { static const WCHAR value[] = L"Windows.UI.Xaml.Internal.DeferredElement"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, out); }
static HRESULT WINAPI trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static const IInspectableVtbl vtbl = {query, addref, release, iids, name, trust};
static LONG measure(struct xaml_element *element, HDC dc, LONG width)
{ struct deferred *d = from_deferred(element->owner); struct xaml_element *child = d->child ? xaml_element_from_interface(d->child) : NULL; return child ? xaml_element_measure(child, dc, width) : 0; }
static void draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{ struct deferred *d = from_deferred(element->owner); struct xaml_element *child = d->child ? xaml_element_from_interface(d->child) : NULL; if (child) xaml_element_draw(child, dc, bounds); }
static struct xaml_element *hit(struct xaml_element *element, POINT point)
{ struct deferred *d = from_deferred(element->owner); struct xaml_element *child = d->child ? xaml_element_from_interface(d->child) : NULL; return child ? xaml_element_hit_test(child, point) : NULL; }
static void loaded(struct xaml_element *element)
{ struct deferred *d = from_deferred(element->owner); if (d->child) xaml_element_loaded(xaml_element_from_interface(d->child)); }
static const struct xaml_element_ops ops = {measure, draw, hit, loaded};
HRESULT xaml_deferred_create(IInspectable **out) { struct deferred *d; if (!out) return E_POINTER; *out = NULL; if (!(d = calloc(1, sizeof(*d)))) return E_OUTOFMEMORY; d->iface.lpVtbl = &vtbl; d->ref = 1; xaml_element_init(&d->element, &d->iface, &ops); *out = &d->iface; return S_OK; }
BOOL xaml_deferred_is_unconfigured(IInspectable *object)
{ return object && object->lpVtbl == &vtbl && !from_deferred(object)->xbf; }
HRESULT xaml_deferred_set(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, HSTRING name)
{ struct deferred *d; BYTE *copy; HSTRING new_name; HRESULT hr; if (!object || object->lpVtbl != &vtbl || !data || !size) return E_INVALIDARG; if (!(copy = malloc(size))) return E_OUTOFMEMORY; if (FAILED(hr = WindowsDuplicateString(name, &new_name))) { free(copy); return hr; } memcpy(copy, data, size); d = from_deferred(object); free(d->xbf); WindowsDeleteString(d->name); d->xbf = copy; d->size = size; d->section = section; d->name = new_name; return S_OK; }
HRESULT xaml_deferred_realize(IInspectable *object, IInspectable **out)
{
    struct deferred *d;
    struct xaml_element *scope, *child, *top;
    IInspectable *instance = NULL, *ui = NULL;
    struct xaml_name_entry *mark = NULL;
    BOOL had_scope = FALSE, marked;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!object || object->lpVtbl != &vtbl) return E_NOINTERFACE;
    d = from_deferred(object);
    if (d->child) { *out = d->child; IInspectable_AddRef(*out); return S_OK; }
    if (d->loading || !d->xbf) return E_NOTIMPL;
    for (scope = d->element.parent; scope && !scope->has_name_scope; scope = scope->parent) ;
    if (!scope) return E_NOTIMPL;
    IInspectable_AddRef(scope->owner);
    marked = xaml_name_scope_mark(scope->owner, &mark, &had_scope) == S_OK;
    d->loading = TRUE;
    hr = xaml_load_xbf_deferred(scope->owner, d->xbf, d->size, d->section, &instance);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(instance, &xaml_iid_ui_element, (void **)&ui);
    if (SUCCEEDED(hr))
    {
        child = xaml_element_from_interface(ui);
        if (!child || child->parent || child->hwnd) hr = E_INVALIDARG;
        else
        {
            child->parent = &d->element;
            d->child = ui;
            ui = NULL;
            xaml_element_invalidate(&d->element);
            for (top = &d->element; top->parent; top = top->parent) ;
            if (top->hwnd) xaml_element_loaded(child);
            *out = d->child;
            IInspectable_AddRef(*out);
        }
    }
    if (ui) IInspectable_Release(ui);
    if (instance) IInspectable_Release(instance);
    if (FAILED(hr) && marked) xaml_name_scope_rollback(scope->owner, mark, had_scope);
    d->loading = FALSE;
    IInspectable_Release(scope->owner);
    return hr;
}
