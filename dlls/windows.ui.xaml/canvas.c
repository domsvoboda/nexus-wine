/* Canvas attached positioning properties. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
#include <math.h>
HRESULT xaml_create_property_metadata(IInspectable *, ICreateDefaultValueCallback *, IPropertyChangedCallback *, IPropertyMetadata **);
struct canvas_factory { IActivationFactory activation; ICanvasStatics statics; };
static struct canvas_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ICanvasStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Canvas"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, ICanvasStatics, struct canvas_factory, from_statics, statics, &impl->activation)
static HRESULT get_element(IInspectable *object, IInspectable **ui, struct xaml_element **element)
{
    HRESULT hr;
    if (!object) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)ui))) return hr;
    if (!(*element = xaml_element_from_interface(*ui))) { IInspectable_Release(*ui); *ui = NULL; return E_NOINTERFACE; }
    return S_OK;
}
static HRESULT WINAPI get_left(ICanvasStatics *iface, IInspectable *object, DOUBLE *out)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (!out) return E_POINTER; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { *out = element->canvas_left; IInspectable_Release(ui); } return hr; }
static HRESULT WINAPI set_left(ICanvasStatics *iface, IInspectable *object, DOUBLE value)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { element->canvas_left = value; xaml_element_invalidate(element); IInspectable_Release(ui); } return hr; }
static HRESULT WINAPI get_top(ICanvasStatics *iface, IInspectable *object, DOUBLE *out)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (!out) return E_POINTER; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { *out = element->canvas_top; IInspectable_Release(ui); } return hr; }
static HRESULT WINAPI set_top(ICanvasStatics *iface, IInspectable *object, DOUBLE value)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { element->canvas_top = value; xaml_element_invalidate(element); IInspectable_Release(ui); } return hr; }
static HRESULT WINAPI get_z(ICanvasStatics *iface, IInspectable *object, INT32 *out)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (!out) return E_POINTER; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { *out = element->z_index; IInspectable_Release(ui); } return hr; }
static HRESULT WINAPI set_z(ICanvasStatics *iface, IInspectable *object, INT32 value)
{ IInspectable *ui = NULL; struct xaml_element *element; HRESULT hr; if (SUCCEEDED(hr = get_element(object, &ui, &element))) { element->z_index = value; xaml_element_invalidate(element); IInspectable_Release(ui); } return hr; }
static INIT_ONCE property_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *properties[3];
static BOOL CALLBACK create_properties(INIT_ONCE *once, void *param, void **context)
{
    static const WCHAR *names[] = {L"Left", L"Top", L"ZIndex"};
    IDependencyPropertyStatics *statics = NULL; IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL; IInspectable *initial = NULL;
    TypeName type = {0}, owner = {0}; HSTRING name = NULL, class_name = NULL; HRESULT hr; unsigned int i;
    hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.Canvas", 31, &owner.Name); owner.Kind = 1;
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    for (i = 0; SUCCEEDED(hr) && i < 3; ++i)
    {
        hr = WindowsCreateString(names[i], wcslen(names[i]), &name);
        if (SUCCEEDED(hr)) hr = WindowsCreateString(i == 2 ? L"Int32" : L"Double", i == 2 ? 5 : 6, &type.Name);
        if (SUCCEEDED(hr)) hr = i == 2 ? IPropertyValueStatics_CreateInt32(values, 0, &initial) : IPropertyValueStatics_CreateDouble(values, NAN, &initial);
        if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(initial, NULL, NULL, &metadata);
        if (SUCCEEDED(hr)) hr = IDependencyPropertyStatics_RegisterAttached(statics, name, type, owner, metadata, &properties[i]);
        if (metadata) { IPropertyMetadata_Release(metadata); metadata = NULL; }
        if (initial) { IInspectable_Release(initial); initial = NULL; }
        WindowsDeleteString(name); name = NULL; WindowsDeleteString(type.Name); type.Name = NULL;
    }
    if (statics) IDependencyPropertyStatics_Release(statics); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); return SUCCEEDED(hr);
}
static HRESULT canvas_property(unsigned int index, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&property_once, create_properties, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)properties[index]; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI left_property(ICanvasStatics *iface, IInspectable **out) { return canvas_property(0, out); }
static HRESULT WINAPI top_property(ICanvasStatics *iface, IInspectable **out) { return canvas_property(1, out); }
static HRESULT WINAPI z_property(ICanvasStatics *iface, IInspectable **out) { return canvas_property(2, out); }
static const ICanvasStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    left_property, get_left, set_left, top_property, get_top, set_top, z_property, get_z, set_z};
static struct canvas_factory factory = {{&activation_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_canvas_factory = &factory.activation;
