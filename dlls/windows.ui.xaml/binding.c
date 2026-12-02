/* XAML Binding and PropertyPath objects. Binding evaluation is separate. */
#include "private.h"
#include "weakref.h"
#include <stdlib.h>
#include <math.h>
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

static const GUID binding_base_iid = {0x1589a2ab,0x3d15,0x49bc,{0xa4,0x47,0x8a,0x54,0x48,0xe5,0x88,0x70}};
struct binding { IInspectable inner; IXamlBinding iface; LONG ref; IInspectable *outer, *path, *source, *relative, *converter, *parameter; IWeakReference *weak_source; HSTRING element, language; INT32 mode; };
static const IXamlBindingVtbl binding_vtbl;
static struct binding *from_binding(IXamlBinding *iface) { return CONTAINING_RECORD(iface, struct binding, iface); }
static struct binding *from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct binding, inner); }
static HRESULT binding_local_query(struct binding *b, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) { *out = &b->inner; IInspectable_AddRef(&b->inner); return S_OK; }
    if (!IsEqualGUID(iid, &IID_IXamlBinding) && !IsEqualGUID(iid, &binding_base_iid) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = &b->iface; IXamlBinding_AddRef(&b->iface); return S_OK;
}
static HRESULT WINAPI binding_query(IXamlBinding *iface, REFIID iid, void **out)
{ struct binding *b = from_binding(iface); return b->outer ? IInspectable_QueryInterface(b->outer, iid, out) : binding_local_query(b, iid, out); }
static ULONG WINAPI binding_addref(IXamlBinding *iface) { struct binding *b = from_binding(iface); return b->outer ? IInspectable_AddRef(b->outer) : InterlockedIncrement(&b->ref); }
static ULONG release_inner(struct binding *b)
{
    ULONG ref = InterlockedDecrement(&b->ref);
    if (!ref) { if (b->path) IInspectable_Release(b->path); if (b->source) IInspectable_Release(b->source); if (b->weak_source) IWeakReference_Release(b->weak_source); if (b->relative) IInspectable_Release(b->relative); if (b->converter) IInspectable_Release(b->converter); if (b->parameter) IInspectable_Release(b->parameter); WindowsDeleteString(b->element); WindowsDeleteString(b->language); free(b); }
    return ref;
}
static ULONG WINAPI binding_release(IXamlBinding *iface) { struct binding *b = from_binding(iface); return b->outer ? IInspectable_Release(b->outer) : release_inner(b); }
static HRESULT WINAPI binding_iids(IXamlBinding *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI binding_name(IXamlBinding *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Data.Binding"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI binding_trust(IXamlBinding *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
#define OBJECT(name, field) static HRESULT WINAPI binding_get_##name(IXamlBinding *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_binding(iface)->field; if (*out) IInspectable_AddRef(*out); return S_OK; } static HRESULT WINAPI binding_set_##name(IXamlBinding *iface, IInspectable *value) { struct binding *b = from_binding(iface); IInspectable *old = b->field; if (value) IInspectable_AddRef(value); b->field = value; if (old) IInspectable_Release(old); return S_OK; }
OBJECT(path, path) OBJECT(converter, converter) OBJECT(parameter, parameter)
#undef OBJECT
static HRESULT WINAPI binding_get_relative(IXamlBinding *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_binding(iface)->relative; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI binding_set_relative(IXamlBinding *iface, IInspectable *value)
{
    struct binding *binding = from_binding(iface);
    IRelativeSource *relative = NULL;
    IInspectable *old = binding->relative;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IRelativeSource, (void **)&relative))) return hr;
    binding->relative = (IInspectable *)relative;
    if (old) IInspectable_Release(old);
    return S_OK;
}
static HRESULT WINAPI binding_get_source(IXamlBinding *iface, IInspectable **out)
{ struct binding *b = from_binding(iface); if (!out) return E_POINTER; *out = NULL; if (b->weak_source) return IWeakReference_Resolve(b->weak_source, &IID_IInspectable, out); *out = b->source; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI binding_set_source(IXamlBinding *iface, IInspectable *value)
{ struct binding *b = from_binding(iface); if (value) IInspectable_AddRef(value); if (b->source) IInspectable_Release(b->source); if (b->weak_source) { IWeakReference_Release(b->weak_source); b->weak_source = NULL; } b->source = value; return S_OK; }
HRESULT xaml_binding_set_weak_source(IXamlBinding *iface, IInspectable *source)
{
    struct binding *b = from_binding(iface); IWeakReferenceSource *weak_source = NULL; IWeakReference *weak = NULL; HRESULT hr;
    if (!source || iface->lpVtbl != &binding_vtbl) return E_INVALIDARG;
    hr = IInspectable_QueryInterface(source, &IID_IWeakReferenceSource, (void **)&weak_source);
    if (SUCCEEDED(hr)) hr = IWeakReferenceSource_GetWeakReference(weak_source, &weak);
    if (weak_source) IWeakReferenceSource_Release(weak_source);
    if (SUCCEEDED(hr)) { if (b->source) { IInspectable_Release(b->source); b->source = NULL; } if (b->weak_source) IWeakReference_Release(b->weak_source); b->weak_source = weak; }
    return hr;
}
#define STRING(name, field) static HRESULT WINAPI binding_get_##name(IXamlBinding *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_binding(iface)->field, out); } static HRESULT WINAPI binding_set_##name(IXamlBinding *iface, HSTRING value) { struct binding *b = from_binding(iface); HSTRING copy; HRESULT hr = WindowsDuplicateString(value, &copy); if (FAILED(hr)) return hr; WindowsDeleteString(b->field); b->field = copy; return S_OK; }
STRING(element, element) STRING(language, language)
#undef STRING
static HRESULT WINAPI binding_get_mode(IXamlBinding *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_binding(iface)->mode; return S_OK; }
static HRESULT WINAPI binding_set_mode(IXamlBinding *iface, INT32 value) { if (value < 1 || value > 3) return E_INVALIDARG; from_binding(iface)->mode = value; return S_OK; }
static const IXamlBindingVtbl binding_vtbl = {binding_query, binding_addref, binding_release, binding_iids, binding_name, binding_trust,
    binding_get_path, binding_set_path, binding_get_mode, binding_set_mode, binding_get_source, binding_set_source,
    binding_get_relative, binding_set_relative, binding_get_element, binding_set_element, binding_get_converter, binding_set_converter,
    binding_get_parameter, binding_set_parameter, binding_get_language, binding_set_language};
static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out) { return binding_local_query(from_inner(iface), iid, out); }
static ULONG WINAPI inner_addref(IInspectable *iface) { return InterlockedIncrement(&from_inner(iface)->ref); }
static ULONG WINAPI inner_release(IInspectable *iface) { return release_inner(from_inner(iface)); }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **out) { return binding_iids(NULL, count, out); }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *out) { return binding_name(NULL, out); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *out) { return binding_trust(NULL, out); }
static const IInspectableVtbl inner_vtbl = {inner_query, inner_addref, inner_release, inner_iids, inner_name, inner_trust};
struct binding_factory { IActivationFactory activation; IBindingFactory factory; };
static struct binding_factory binding_factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IBindingFactory)) *out = &binding_factory.factory; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return binding_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return binding_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return binding_trust(NULL, out); }
static HRESULT create_binding(IInspectable *outer, IInspectable **inner, IXamlBinding **out)
{ struct binding *b; if (!inner || !out) return E_POINTER; *inner = NULL; *out = NULL; if (!(b = calloc(1, sizeof(*b)))) return E_OUTOFMEMORY; b->inner.lpVtbl = &inner_vtbl; b->iface.lpVtbl = &binding_vtbl; b->outer = outer; b->ref = 1; b->mode = 1; *inner = &b->inner; *out = &b->iface; IXamlBinding_AddRef(*out); return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = create_binding(NULL, &inner, (IXamlBinding **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(composable, IBindingFactory, struct binding_factory, from_factory, factory, &impl->activation)
static HRESULT WINAPI composable_create(IBindingFactory *iface, IInspectable *outer, IInspectable **inner, IXamlBinding **out)
{
    IInspectable *local_inner;
    HRESULT hr;

    if (!inner && outer) return E_POINTER;
    hr = create_binding(outer, inner ? inner : &local_inner, out);
    if (SUCCEEDED(hr) && !inner) IInspectable_Release(local_inner);
    return hr;
}
static const IBindingFactoryVtbl composable_vtbl = {composable_QueryInterface, composable_AddRef, composable_Release, composable_GetIids, composable_GetRuntimeClassName, composable_GetTrustLevel, composable_create};
static struct binding_factory binding_factory = {{&activation_vtbl}, {&composable_vtbl}};
IActivationFactory *xaml_binding_factory = &binding_factory.activation;

static HRESULT binding_get_property(IInspectable *source, HSTRING name, IInspectable **out)
{
    ICustomPropertyProvider *provider = NULL;
    ICustomProperty *property = NULL;
    HRESULT hr;
    hr = IInspectable_QueryInterface(source, &IID_ICustomPropertyProvider, (void **)&provider);
    if (SUCCEEDED(hr)) hr = ICustomPropertyProvider_GetCustomProperty(provider, name, &property);
    if (SUCCEEDED(hr) && !property) hr = E_BOUNDS;
    if (SUCCEEDED(hr)) hr = ICustomProperty_GetValue(property, source, out);
    else if (hr == E_NOINTERFACE || hr == E_BOUNDS || hr == E_NOTIMPL)
    {
        IInspectable *application = NULL;
        IXamlMetadataProvider *metadata = NULL;
        IXamlType *type = NULL;
        IXamlMember *member = NULL;
        HSTRING class_name = NULL;
        hr = IInspectable_GetRuntimeClassName(source, &class_name);
        if (SUCCEEDED(hr) && provider)
        {
            TypeName runtime_type = {0};
            if (SUCCEEDED(ICustomPropertyProvider_get_Type(provider, &runtime_type)) && !WindowsIsStringEmpty(runtime_type.Name))
            { WindowsDeleteString(class_name); class_name = runtime_type.Name; runtime_type.Name = NULL; }
            WindowsDeleteString(runtime_type.Name);
        }
        if (SUCCEEDED(hr))
        {
            const WCHAR *raw = WindowsGetStringRawBuffer(class_name, NULL), *comma = wcschr(raw, ',');
            if (comma)
            {
                HSTRING unqualified;
                hr = WindowsCreateString(raw, comma - raw, &unqualified);
                if (SUCCEEDED(hr)) { WindowsDeleteString(class_name); class_name = unqualified; }
            }
        }
        if (SUCCEEDED(hr)) hr = xaml_lifecycle_get_application(&application);
        if (SUCCEEDED(hr) && !application) hr = E_NOTIMPL;
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&metadata);
        if (SUCCEEDED(hr)) hr = IXamlMetadataProvider_GetXamlTypeByFullName(metadata, class_name, &type);
        if (SUCCEEDED(hr) && !type) hr = E_BOUNDS;
        if (SUCCEEDED(hr)) hr = IXamlType_GetMember(type, name, &member);
        if (SUCCEEDED(hr) && !member) hr = E_BOUNDS;
        if (SUCCEEDED(hr)) hr = IXamlMember_GetValue(member, source, out);
        if (member) IXamlMember_Release(member);
        if (type) IXamlType_Release(type);
        if (metadata) IXamlMetadataProvider_Release(metadata);
        if (application) IInspectable_Release(application);
        WindowsDeleteString(class_name);
    }
    if (property) ICustomProperty_Release(property);
    if (provider) ICustomPropertyProvider_Release(provider);
    return hr;
}
/* Resolve property paths against an explicit, relative, or inherited source. */
HRESULT xaml_binding_resolve(struct xaml_element *element, IXamlBinding *binding, IInspectable **out)
{
    IPropertyPath *path = NULL;
    IInspectable *source = NULL, *path_object = NULL, *relative_object = NULL;
    IRelativeSource *relative = NULL;
    INT32 relative_mode = 0;
    struct xaml_element *parent;
    HSTRING name = NULL, element_name = NULL;
    const WCHAR *text;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!element || !binding) return E_INVALIDARG;
    hr = IXamlBinding_get_Source(binding, &source);
    if (SUCCEEDED(hr) && !source) hr = IXamlBinding_get_RelativeSource(binding, &relative_object);
    if (SUCCEEDED(hr) && relative_object) hr = IInspectable_QueryInterface(relative_object, &IID_IRelativeSource, (void **)&relative);
    if (SUCCEEDED(hr) && relative) hr = IRelativeSource_get_Mode(relative, &relative_mode);
    if (SUCCEEDED(hr) && !source && relative_mode == 2) { source = element->owner; IInspectable_AddRef(source); }
    if (SUCCEEDED(hr) && !source && relative_mode == 1)
        for (parent = element; parent; parent = parent->parent)
            if (parent->is_template_root && parent->parent) { source = parent->parent->owner; IInspectable_AddRef(source); break; }
    if (SUCCEEDED(hr) && !source && !relative_mode) hr = IXamlBinding_get_ElementName(binding, &element_name);
    if (SUCCEEDED(hr) && !source && !WindowsIsStringEmpty(element_name)) hr = xaml_find_name(element, element_name, &source);
    if (SUCCEEDED(hr) && !source && !relative_mode && WindowsIsStringEmpty(element_name))
        for (parent = element; parent; parent = parent->parent)
            if (parent->has_data_context) { source = parent->data_context; if (source) IInspectable_AddRef(source); break; }
    if (SUCCEEDED(hr) && !source) goto done;
    if (SUCCEEDED(hr)) hr = IXamlBinding_get_Path(binding, &path_object);
    if (SUCCEEDED(hr) && !path_object) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(path_object, &IID_IPropertyPath, (void **)&path);
    if (SUCCEEDED(hr)) hr = IPropertyPath_get_Path(path, &name);
    text = WindowsGetStringRawBuffer(name, NULL);
    if (SUCCEEDED(hr) && (!*text || wcschr(text, '['))) hr = E_NOTIMPL;
    if (SUCCEEDED(hr))
    {
        const WCHAR *cursor = text, *dot;
        IInspectable *current = source, *next = NULL;
        IInspectable_AddRef(current);
        while (SUCCEEDED(hr) && current && *cursor)
        {
            HSTRING segment = NULL;
            dot = wcschr(cursor, '.');
            if (dot == cursor || (!dot && !*cursor)) { hr = E_INVALIDARG; break; }
            hr = WindowsCreateString(cursor, dot ? dot - cursor : wcslen(cursor), &segment);
            if (SUCCEEDED(hr)) hr = binding_get_property(current, segment, &next);
            WindowsDeleteString(segment);
            IInspectable_Release(current); current = next; next = NULL;
            if (!dot) break;
            cursor = dot + 1;
            if (!*cursor) { hr = E_INVALIDARG; break; }
        }
        if (SUCCEEDED(hr)) { *out = current; current = NULL; }
        if (current) IInspectable_Release(current);
    }

done:
    if (relative) IRelativeSource_Release(relative);
    if (relative_object) IInspectable_Release(relative_object);
    WindowsDeleteString(name); WindowsDeleteString(element_name);
    if (path) IPropertyPath_Release(path);
    if (path_object) IInspectable_Release(path_object);
    if (source) IInspectable_Release(source);
    return hr;
}

HRESULT xaml_binding_resolve_command(struct xaml_element *element, IInspectable **out)
{ return xaml_binding_resolve(element, element ? element->command_binding : NULL, out); }
struct text_binding_handler { IXamlPropertyChangedHandler iface; LONG ref; struct xaml_element *element; };
static struct text_binding_handler *from_text_handler(IXamlPropertyChangedHandler *iface)
{ return CONTAINING_RECORD(iface, struct text_binding_handler, iface); }
static HRESULT WINAPI text_handler_query(IXamlPropertyChangedHandler *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IXamlPropertyChangedHandler) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = iface; IXamlPropertyChangedHandler_AddRef(iface); return S_OK;
}
static ULONG WINAPI text_handler_addref(IXamlPropertyChangedHandler *iface) { return InterlockedIncrement(&from_text_handler(iface)->ref); }
static ULONG WINAPI text_handler_release(IXamlPropertyChangedHandler *iface)
{ struct text_binding_handler *handler = from_text_handler(iface); ULONG ref = InterlockedDecrement(&handler->ref); if (!ref) free(handler); return ref; }
static HRESULT WINAPI text_handler_invoke(IXamlPropertyChangedHandler *iface, IInspectable *sender, IInspectable *args)
{ struct xaml_element *element = from_text_handler(iface)->element; if (element) xaml_element_invalidate(element); return S_OK; }
static const IXamlPropertyChangedHandlerVtbl text_handler_vtbl = {text_handler_query, text_handler_addref, text_handler_release, text_handler_invoke};
void xaml_binding_clear_text_subscription(struct xaml_element *element)
{
    if (element->text_binding_handler) from_text_handler(element->text_binding_handler)->element = NULL;
    if (element->text_binding_source)
    {
        IXamlNotifyPropertyChanged_remove_PropertyChanged(element->text_binding_source, element->text_binding_token);
        IXamlNotifyPropertyChanged_Release(element->text_binding_source); element->text_binding_source = NULL;
    }
    if (element->text_binding_handler) { IXamlPropertyChangedHandler_Release(element->text_binding_handler); element->text_binding_handler = NULL; }
}
static void subscribe_text_binding(struct xaml_element *element)
{
    IXamlNotifyPropertyChanged *source = NULL;
    IInspectable *object = NULL; struct xaml_element *parent; HSTRING name = NULL;
    struct text_binding_handler *handler;
    HRESULT hr = IXamlBinding_get_Source(element->text_binding, &object);
    if (SUCCEEDED(hr) && !object) hr = IXamlBinding_get_ElementName(element->text_binding, &name);
    if (SUCCEEDED(hr) && !object && !WindowsIsStringEmpty(name)) hr = xaml_find_name(element, name, &object);
    if (SUCCEEDED(hr) && !object && WindowsIsStringEmpty(name))
        for (parent = element; parent; parent = parent->parent)
            if (parent->has_data_context) { object = parent->data_context; if (object) IInspectable_AddRef(object); break; }
    WindowsDeleteString(name);
    if (SUCCEEDED(hr) && object) hr = IInspectable_QueryInterface(object, &IID_IXamlNotifyPropertyChanged, (void **)&source);
    if (object) IInspectable_Release(object);
    if (source == element->text_binding_source) { if (source) IXamlNotifyPropertyChanged_Release(source); return; }
    xaml_binding_clear_text_subscription(element);
    if (!source) return;
    if (!(handler = calloc(1, sizeof(*handler)))) { IXamlNotifyPropertyChanged_Release(source); return; }
    handler->iface.lpVtbl = &text_handler_vtbl; handler->ref = 1; handler->element = element;
    hr = IXamlNotifyPropertyChanged_add_PropertyChanged(source, &handler->iface, &element->text_binding_token);
    if (FAILED(hr)) { IXamlPropertyChangedHandler_Release(&handler->iface); IXamlNotifyPropertyChanged_Release(source); return; }
    element->text_binding_source = source; element->text_binding_handler = &handler->iface;
}
HRESULT xaml_binding_update_style(struct xaml_element *element)
{
    IInspectable *value = NULL;
    IFrameworkElement *framework = NULL;
    IControl *control = NULL;
    HRESULT hr;
    if (!element || !element->style_binding) return S_OK;
    hr = xaml_binding_resolve(element, element->style_binding, &value);
    if (SUCCEEDED(hr) && value && value != element->binding_style_value)
    {
        hr = IInspectable_QueryInterface(element->owner, &IID_IFrameworkElement, (void **)&framework);
        if (SUCCEEDED(hr)) hr = IFrameworkElement_put_Style(framework, value);
        if (SUCCEEDED(hr))
        {
            if (element->binding_style_value) IInspectable_Release(element->binding_style_value);
            element->binding_style_value = value; value = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control)))
            {
                boolean applied;
                hr = IControl_ApplyTemplate(control, &applied);
                if (SUCCEEDED(hr) && applied)
                {
                    IInspectable *root = NULL, *ui = NULL;
                    if (SUCCEEDED(xaml_control_template_root(element->owner, &root)) && root &&
                        SUCCEEDED(IInspectable_QueryInterface(root, &xaml_iid_ui_element, (void **)&ui)))
                    { xaml_element_loaded(xaml_element_from_interface(ui)); IInspectable_Release(ui); }
                    if (root) IInspectable_Release(root);
                }
            }
        }
    }
    if (framework) IFrameworkElement_Release(framework);
    if (control) IControl_Release(control);
    if (value) IInspectable_Release(value);
    return hr;
}
HRESULT xaml_binding_update_enabled(struct xaml_element *element)
{
    IInspectable *value = NULL;
    IPropertyValue *boxed = NULL;
    IControl *control = NULL;
    boolean enabled, current;
    HRESULT hr;
    if (!element || !element->enabled_binding) return S_OK;
    hr = xaml_binding_resolve(element, element->enabled_binding, &value);
    if (SUCCEEDED(hr) && value) hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
    if (SUCCEEDED(hr) && boxed) hr = IPropertyValue_GetBoolean(boxed, &enabled);
    if (SUCCEEDED(hr) && boxed) hr = IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control);
    if (SUCCEEDED(hr) && control) hr = IControl_get_IsEnabled(control, &current);
    if (SUCCEEDED(hr) && control && enabled != current) hr = IControl_put_IsEnabled(control, enabled);
    if (control) IControl_Release(control);
    if (boxed) IPropertyValue_Release(boxed);
    if (value) IInspectable_Release(value);
    return hr;
}
HRESULT xaml_binding_update_text(struct xaml_element *element)
{
    IInspectable *value = NULL; IPropertyValue *boxed = NULL; ITextBlock *block = NULL;
    HSTRING text = NULL, previous = NULL; INT32 comparison; HRESULT hr;
    if (!element || !element->text_binding) return S_OK;
    subscribe_text_binding(element);
    hr = xaml_binding_resolve(element, element->text_binding, &value);
    if (SUCCEEDED(hr) && value) hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
    if (SUCCEEDED(hr) && boxed) hr = IPropertyValue_GetString(boxed, &text);
    TRACE("text binding element %p result %#lx value %s\n", element, hr, debugstr_hstring(text));
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(element->owner, &IID_ITextBlock, (void **)&block);
    if (SUCCEEDED(hr) && block) hr = ITextBlock_get_Text(block, &previous);
    if (SUCCEEDED(hr) && block) hr = WindowsCompareStringOrdinal(text, previous, &comparison);
    if (SUCCEEDED(hr) && block && comparison) hr = ITextBlock_put_Text(block, text);
    WindowsDeleteString(text); WindowsDeleteString(previous);
    if (block) ITextBlock_Release(block); if (boxed) IPropertyValue_Release(boxed); if (value) IInspectable_Release(value);
    return hr;
}
HRESULT xaml_binding_update_visibility(struct xaml_element *element)
{
    IXamlBinding *binding = element->visibility_binding;
    IInspectable *value = NULL, *converter_object = NULL, *parameter = NULL, *converted = NULL;
    IValueConverter *converter = NULL;
    IPropertyValue *boxed = NULL;
    TypeName target = {0};
    HSTRING language = NULL;
    INT32 visibility;
    HRESULT hr;
    if (FAILED(hr = xaml_binding_resolve(element, binding, &value)) || !value) goto done;
    hr = IXamlBinding_get_Converter(binding, &converter_object);
    if (SUCCEEDED(hr) && converter_object)
    {
        hr = IInspectable_QueryInterface(converter_object, &IID_IValueConverter, (void **)&converter);
        if (SUCCEEDED(hr)) hr = IXamlBinding_get_ConverterParameter(binding, &parameter);
        if (SUCCEEDED(hr)) hr = IXamlBinding_get_ConverterLanguage(binding, &language);
        if (SUCCEEDED(hr)) { target.Kind = TypeKind_Metadata; hr = WindowsCreateString(L"Windows.UI.Xaml.Visibility", 26, &target.Name); }
        if (SUCCEEDED(hr)) hr = IValueConverter_Convert(converter, value, target, parameter, language, &converted);
    }
    else if (SUCCEEDED(hr)) { converted = value; IInspectable_AddRef(converted); }
    if (SUCCEEDED(hr) && converted) hr = IInspectable_QueryInterface(converted, &IID_IPropertyValue, (void **)&boxed);
    if (SUCCEEDED(hr) && boxed) hr = IPropertyValue_GetInt32(boxed, &visibility);
    if (SUCCEEDED(hr) && boxed && (visibility == 0 || visibility == 1) && element->local_visibility != visibility)
        xaml_element_set_local_visibility(element, visibility);
done:
    WindowsDeleteString(target.Name); WindowsDeleteString(language);
    if (boxed) IPropertyValue_Release(boxed);
    if (converted) IInspectable_Release(converted);
    if (converter) IValueConverter_Release(converter);
    if (converter_object) IInspectable_Release(converter_object);
    if (parameter) IInspectable_Release(parameter);
    if (value) IInspectable_Release(value);
    return hr;
}

/* RelativeSource is composable, like Binding; keep the controlling outer for
 * derived WinRT objects and a distinct non-delegating inner interface. */
struct relative_source { IInspectable inner; IRelativeSource iface; LONG ref; IInspectable *outer; INT32 mode; };
static struct relative_source *relative_from_iface(IRelativeSource *iface) { return CONTAINING_RECORD(iface, struct relative_source, iface); }
static struct relative_source *relative_from_inner(IInspectable *iface) { return CONTAINING_RECORD(iface, struct relative_source, inner); }
static ULONG relative_inner_release(struct relative_source *source) { ULONG ref = InterlockedDecrement(&source->ref); if (!ref) free(source); return ref; }
static HRESULT relative_local_query(struct relative_source *source, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)) { *out = &source->inner; InterlockedIncrement(&source->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IRelativeSource) || IsEqualGUID(iid, &IID_IAgileObject)) { *out = &source->iface; IRelativeSource_AddRef(&source->iface); return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT WINAPI relative_query(IRelativeSource *iface, REFIID iid, void **out) { struct relative_source *source = relative_from_iface(iface); return source->outer ? IInspectable_QueryInterface(source->outer, iid, out) : relative_local_query(source, iid, out); }
static ULONG WINAPI relative_addref(IRelativeSource *iface) { struct relative_source *source = relative_from_iface(iface); return source->outer ? IInspectable_AddRef(source->outer) : InterlockedIncrement(&source->ref); }
static ULONG WINAPI relative_release(IRelativeSource *iface) { struct relative_source *source = relative_from_iface(iface); return source->outer ? IInspectable_Release(source->outer) : relative_inner_release(source); }
static HRESULT WINAPI relative_iids(IRelativeSource *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI relative_name(IRelativeSource *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Data.RelativeSource"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI relative_trust(IRelativeSource *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI relative_get_mode(IRelativeSource *iface, INT32 *out) { if (!out) return E_POINTER; *out = relative_from_iface(iface)->mode; return S_OK; }
static HRESULT WINAPI relative_put_mode(IRelativeSource *iface, INT32 mode) { if (mode < 0 || mode > 2) return E_INVALIDARG; relative_from_iface(iface)->mode = mode; return S_OK; }
static const IRelativeSourceVtbl relative_vtbl = {relative_query, relative_addref, relative_release, relative_iids, relative_name, relative_trust, relative_get_mode, relative_put_mode};
static HRESULT WINAPI relative_inner_query(IInspectable *iface, REFIID iid, void **out) { return relative_local_query(relative_from_inner(iface), iid, out); }
static ULONG WINAPI relative_inner_addref(IInspectable *iface) { return InterlockedIncrement(&relative_from_inner(iface)->ref); }
static ULONG WINAPI relative_inner_release_iface(IInspectable *iface) { return relative_inner_release(relative_from_inner(iface)); }
static HRESULT WINAPI relative_inner_iids(IInspectable *iface, ULONG *count, IID **out) { return relative_iids(NULL, count, out); }
static HRESULT WINAPI relative_inner_name(IInspectable *iface, HSTRING *out) { return relative_name(NULL, out); }
static HRESULT WINAPI relative_inner_trust(IInspectable *iface, TrustLevel *out) { return relative_trust(NULL, out); }
static const IInspectableVtbl relative_inner_vtbl = {relative_inner_query, relative_inner_addref, relative_inner_release_iface, relative_inner_iids, relative_inner_name, relative_inner_trust};
struct relative_factory { IActivationFactory activation; IRelativeSourceFactory composable; };
static struct relative_factory relative_factory;
static HRESULT create_relative(IInspectable *outer, IInspectable **inner, IRelativeSource **out)
{
    struct relative_source *source;
    if (!inner || !out) return E_POINTER;
    *inner = NULL; *out = NULL;
    if (!(source = calloc(1, sizeof(*source)))) return E_OUTOFMEMORY;
    source->inner.lpVtbl = &relative_inner_vtbl; source->iface.lpVtbl = &relative_vtbl; source->outer = outer; source->ref = 1;
    *inner = &source->inner; *out = &source->iface; IRelativeSource_AddRef(*out); return S_OK;
}
static HRESULT WINAPI relative_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IRelativeSourceFactory)) *out = &relative_factory.composable; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI relative_factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI relative_factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return relative_iids(NULL, count, out); }
static HRESULT WINAPI relative_factory_name(IActivationFactory *iface, HSTRING *out) { return relative_name(NULL, out); }
static HRESULT WINAPI relative_factory_trust(IActivationFactory *iface, TrustLevel *out) { return relative_trust(NULL, out); }
static HRESULT WINAPI relative_factory_activate(IActivationFactory *iface, IInspectable **out)
{ IInspectable *inner; HRESULT hr = create_relative(NULL, &inner, (IRelativeSource **)out); if (SUCCEEDED(hr)) IInspectable_Release(inner); return hr; }
static const IActivationFactoryVtbl relative_activation_vtbl = {relative_factory_query, relative_factory_ref, relative_factory_ref, relative_factory_iids, relative_factory_name, relative_factory_trust, relative_factory_activate};
DEFINE_IINSPECTABLE_(relative_composable, IRelativeSourceFactory, struct relative_factory, relative_from_factory, composable, &impl->activation)
static HRESULT WINAPI relative_composable_create(IRelativeSourceFactory *iface, IInspectable *outer, IInspectable **inner, IRelativeSource **out) { return create_relative(outer, inner, out); }
static const IRelativeSourceFactoryVtbl relative_composable_vtbl = {relative_composable_QueryInterface, relative_composable_AddRef, relative_composable_Release, relative_composable_GetIids, relative_composable_GetRuntimeClassName, relative_composable_GetTrustLevel, relative_composable_create};
static struct relative_factory relative_factory = {{&relative_activation_vtbl}, {&relative_composable_vtbl}};
IActivationFactory *xaml_relative_source_factory = &relative_factory.activation;

HRESULT xaml_binding_update_dimensions(struct xaml_element *element)
{
    IXamlBinding *bindings[] = {element->width_binding, element->height_binding, element->min_width_binding,
            element->min_height_binding, element->max_width_binding, element->max_height_binding};
    DOUBLE *values[] = {&element->width, &element->height, &element->min_width,
            &element->min_height, &element->max_width, &element->max_height};
    unsigned int i;
    HRESULT hr = S_OK;
    for (i = 0; i < ARRAY_SIZE(bindings); ++i)
    {
        IInspectable *value = NULL;
        IPropertyValue *property = NULL;
        DOUBLE number;
        FLOAT single;
        HRESULT result;
        if (!bindings[i]) continue;
        result = xaml_binding_resolve(element, bindings[i], &value);
        if (SUCCEEDED(result) && value) result = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
        if (SUCCEEDED(result) && property)
        {
            result = IPropertyValue_GetDouble(property, &number);
            if (FAILED(result) && SUCCEEDED(result = IPropertyValue_GetSingle(property, &single))) number = single;
            if (SUCCEEDED(result) && isfinite(number) && number >= 0)
            *values[i] = number;
        }
        if (property) IPropertyValue_Release(property);
        if (value) IInspectable_Release(value);
        if (FAILED(result) && SUCCEEDED(hr)) hr = result;
    }
    return hr;
}
