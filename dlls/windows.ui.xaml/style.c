/* XAML styles. */
#include "private.h"
#include <stdlib.h>
enum style_value_kind { STYLE_LITERAL, STYLE_STATIC_RESOURCE, STYLE_THEME_RESOURCE, STYLE_DEFERRED_OBJECT };
struct style_setter { struct style_setter *next; HSTRING owner, name; IInspectable *value; enum style_value_kind kind; BYTE *xbf; UINT32 xbf_size, section, offset, end; };
struct style { IStyle iface; LONG ref; TypeName target; IStyle *based_on; IInspectable *runtime_setters; struct style_setter *setters, **tail; };
static const IStyleVtbl style_vtbl;
static struct style *from_style(IStyle *iface) { return CONTAINING_RECORD(iface, struct style, iface); }
static HRESULT WINAPI style_query(IStyle *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IStyle) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; IStyle_AddRef(iface); return S_OK; }
static ULONG WINAPI style_addref(IStyle *iface) { return InterlockedIncrement(&from_style(iface)->ref); }
static ULONG WINAPI style_release(IStyle *iface) { struct style *s = from_style(iface); ULONG ref = InterlockedDecrement(&s->ref); if (!ref) { struct style_setter *entry, *next; for (entry = s->setters; entry; entry = next) { next = entry->next; WindowsDeleteString(entry->owner); WindowsDeleteString(entry->name); if (entry->value) IInspectable_Release(entry->value); free(entry->xbf); free(entry); } WindowsDeleteString(s->target.Name); if (s->based_on) IStyle_Release(s->based_on); if (s->runtime_setters) IInspectable_Release(s->runtime_setters); free(s); } return ref; }
HRESULT xaml_style_add_setter(IStyle *iface, HSTRING owner, HSTRING name, IInspectable *value, BOOL resource, BOOL theme)
{
    struct style *s = from_style(iface); struct style_setter *entry; HRESULT hr;
    if (!value) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(owner, &entry->owner)) || FAILED(hr = WindowsDuplicateString(name, &entry->name)))
    { WindowsDeleteString(entry->owner); free(entry); return hr; }
    entry->value = value; entry->kind = resource ? (theme ? STYLE_THEME_RESOURCE : STYLE_STATIC_RESOURCE) : STYLE_LITERAL;
    IInspectable_AddRef(value); *s->tail = entry; s->tail = &entry->next; return S_OK;
}
/* Object-valued setters are stored as deferred XBF streams by WinUI. Keep
 * the stream until the style is applied; applying them is not yet supported. */
HRESULT xaml_style_add_deferred(IStyle *iface, HSTRING owner, HSTRING name, const BYTE *data,
                                UINT32 size, UINT32 section, UINT32 offset, UINT32 end)
{
    struct style *s = from_style(iface);
    struct style_setter *entry;
    HRESULT hr;
    if (!data || !size || offset >= end || end > size) return E_INVALIDARG;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    if (!(entry->xbf = malloc(size))) { free(entry); return E_OUTOFMEMORY; }
    memcpy(entry->xbf, data, size);
    if (FAILED(hr = WindowsDuplicateString(owner, &entry->owner)) || FAILED(hr = WindowsDuplicateString(name, &entry->name)))
    { WindowsDeleteString(entry->owner); free(entry->xbf); free(entry); return hr; }
    entry->xbf_size = size; entry->section = section; entry->offset = offset; entry->end = end;
    entry->kind = STYLE_DEFERRED_OBJECT;
    *s->tail = entry; s->tail = &entry->next;
    return S_OK;
}
static HRESULT resolve_deferred(struct style_setter *entry, IInspectable **out)
{
    IInspectable *application = NULL;
    HRESULT hr = xaml_lifecycle_get_application(&application);
    *out = NULL;
    if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
    if (SUCCEEDED(hr)) hr = xaml_load_xbf_resource(application, NULL, entry->xbf, entry->xbf_size,
            entry->offset, entry->end, out);
    if (application) IInspectable_Release(application);
    return hr;
}
HRESULT xaml_style_inspect_setter(IStyle *iface, UINT32 index, HSTRING *owner, HSTRING *name, IInspectable **value, UINT32 *kind)
{
    struct style_setter *entry;
    HRESULT hr;
    if (!iface || iface->lpVtbl != &style_vtbl || !owner || !name || !value || !kind) return E_INVALIDARG;
    *owner = *name = NULL; *value = NULL; *kind = 0;
    for (entry = from_style(iface)->setters; entry && index; entry = entry->next) --index;
    if (!entry) return E_BOUNDS;
    if (FAILED(hr = WindowsDuplicateString(entry->owner, owner))) return hr;
    if (FAILED(hr = WindowsDuplicateString(entry->name, name))) { WindowsDeleteString(*owner); *owner = NULL; return hr; }
    if (entry->kind == STYLE_DEFERRED_OBJECT)
    {
        if (FAILED(hr = resolve_deferred(entry, value)))
        { WindowsDeleteString(*owner); WindowsDeleteString(*name); *owner = *name = NULL; return hr; }
        *kind = STYLE_LITERAL;
    }
    else { *value = entry->value; IInspectable_AddRef(*value); *kind = entry->kind; }
    return S_OK;
}
static HRESULT visit_style(IStyle *iface, xaml_style_visitor visitor, void *context, UINT32 depth)
{
    struct style *style;
    struct style_setter *entry;
    HRESULT hr;
    if (!iface || iface->lpVtbl != &style_vtbl || depth > 1024) return E_NOTIMPL;
    style = from_style(iface);
    if (style->based_on && FAILED(hr = visit_style(style->based_on, visitor, context, depth + 1))) return hr;
    for (entry = style->setters; entry; entry = entry->next)
    {
        if (entry->kind == STYLE_DEFERRED_OBJECT)
        {
            IInspectable *value = NULL;
            hr = resolve_deferred(entry, &value);
            if (SUCCEEDED(hr)) hr = visitor(context, entry->owner, entry->name, value, STYLE_LITERAL);
            if (value) IInspectable_Release(value);
            if (FAILED(hr)) return hr;
        }
        else if (FAILED(hr = visitor(context, entry->owner, entry->name, entry->value, entry->kind))) return hr;
    }
    if (style->runtime_setters)
    {
        ISetterVector *vector = NULL; ISetter *setter = NULL;
        IInspectable *item = NULL, *property = NULL, *value = NULL;
        HSTRING owner = NULL, name = NULL; UINT32 count, i;
        hr = IInspectable_QueryInterface(style->runtime_setters, &IID_ISetterVector, (void **)&vector);
        if (SUCCEEDED(hr)) hr = ISetterVector_get_Size(vector, &count);
        for (i = 0; SUCCEEDED(hr) && i < count; ++i)
        {
            hr = ISetterVector_GetAt(vector, i, &item);
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(item, &IID_ISetter, (void **)&setter);
            if (SUCCEEDED(hr)) hr = ISetter_get_Property(setter, &property);
            if (SUCCEEDED(hr)) hr = ISetter_get_Value(setter, &value);
            if (SUCCEEDED(hr)) hr = xaml_dependency_property_names(property, &owner, &name);
            if (SUCCEEDED(hr)) hr = visitor(context, owner, name, value, STYLE_LITERAL);
            WindowsDeleteString(owner); owner = NULL; WindowsDeleteString(name); name = NULL;
            if (value) { IInspectable_Release(value); value = NULL; }
            if (property) { IInspectable_Release(property); property = NULL; }
            if (setter) { ISetter_Release(setter); setter = NULL; }
            if (item) { IInspectable_Release(item); item = NULL; }
        }
        if (vector) ISetterVector_Release(vector);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}
HRESULT xaml_style_visit(IStyle *style, xaml_style_visitor visitor, void *context)
{ if (!style || !visitor) return E_INVALIDARG; return visit_style(style, visitor, context, 0); }
static HRESULT WINAPI style_iids(IStyle *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI style_name(IStyle *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Style"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI style_trust(IStyle *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI style_sealed(IStyle *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI style_setters(IStyle *iface, IInspectable **out)
{ struct style *s = from_style(iface); HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!s->runtime_setters && FAILED(hr = xaml_setter_collection_create(&s->runtime_setters))) return hr; *out = s->runtime_setters; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI style_get_target(IStyle *iface, TypeName *out) { struct style *s = from_style(iface); if (!out) return E_POINTER; out->Kind = s->target.Kind; return WindowsDuplicateString(s->target.Name, &out->Name); }
static HRESULT WINAPI style_set_target(IStyle *iface, TypeName value) { struct style *s = from_style(iface); HSTRING name; HRESULT hr = WindowsDuplicateString(value.Name, &name); if (FAILED(hr)) return hr; WindowsDeleteString(s->target.Name); s->target.Name = name; s->target.Kind = value.Kind; return S_OK; }
static HRESULT WINAPI style_get_base(IStyle *iface, IStyle **out) { if (!out) return E_POINTER; *out = from_style(iface)->based_on; if (*out) IStyle_AddRef(*out); return S_OK; }
static HRESULT WINAPI style_set_base(IStyle *iface, IStyle *base)
{
    struct style *s = from_style(iface);
    IStyle *current = base, *next;
    IUnknown *identity = NULL, *candidate = NULL;
    UINT32 depth = 0;
    HRESULT hr;
    if (FAILED(hr = IStyle_QueryInterface(iface, &IID_IUnknown, (void **)&identity))) return hr;
    if (current) IStyle_AddRef(current);
    while (current)
    {
        hr = IStyle_QueryInterface(current, &IID_IUnknown, (void **)&candidate);
        if (FAILED(hr)) { IStyle_Release(current); break; }
        if (candidate == identity || ++depth > 1024) hr = E_INVALIDARG;
        IUnknown_Release(candidate); candidate = NULL;
        if (FAILED(hr)) { IStyle_Release(current); break; }
        hr = IStyle_get_BasedOn(current, &next);
        IStyle_Release(current); current = NULL;
        if (FAILED(hr)) break;
        current = next;
    }
    IUnknown_Release(identity);
    if (FAILED(hr)) return hr;
    if (base) IStyle_AddRef(base);
    if (s->based_on) IStyle_Release(s->based_on);
    s->based_on = base;
    return S_OK;
}
static HRESULT WINAPI style_seal(IStyle *iface) { return E_NOTIMPL; }
static const IStyleVtbl style_vtbl = {style_query, style_addref, style_release, style_iids, style_name, style_trust, style_sealed, style_setters, style_get_target, style_set_target, style_get_base, style_set_base, style_seal};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return style_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return style_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return style_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct style *s; if (!out) return E_POINTER; *out = NULL; if (!(s = calloc(1, sizeof(*s)))) return E_OUTOFMEMORY; s->iface.lpVtbl = &style_vtbl; s->ref = 1; s->tail = &s->setters; *out = (IInspectable *)&s->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_style_factory = &factory;
