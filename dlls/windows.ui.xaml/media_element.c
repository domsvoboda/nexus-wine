/* MediaElement dependency-property statics. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
HRESULT xaml_create_property_metadata(IInspectable *, ICreateDefaultValueCallback *, IPropertyChangedCallback *, IPropertyMetadata **);
struct media_factory { IActivationFactory activation; IMediaElementStatics statics; IMediaElementStatics2 statics2; };
static struct media_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface; else if (IsEqualGUID(iid, &IID_IMediaElementStatics)) *out = &factory.statics; else if (IsEqualGUID(iid, &IID_IMediaElementStatics2)) *out = &factory.statics2; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.MediaElement"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IMediaElementStatics, struct media_factory, from_statics, statics, &impl->activation)
static INIT_ONCE poster_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *poster_property;
static BOOL CALLBACK create_poster(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"PosterSource", 12, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.ImageSource", 33, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &poster_property); IDependencyPropertyStatics_Release(statics); }
    WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name); return SUCCEEDED(hr);
}
static HRESULT WINAPI get_PosterSource(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&poster_once, create_poster, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)poster_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE source_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *source_property;
static BOOL CALLBACK create_source(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"Source", 6, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.Uri", 22, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &source_property); IDependencyPropertyStatics_Release(statics); }
    WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name); return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Source(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&source_once, create_source, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)source_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE is_muted_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *is_muted_property;
static BOOL CALLBACK create_is_muted(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"IsMuted", 7, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &is_muted_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_IsMuted(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&is_muted_once, create_is_muted, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)is_muted_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE audio_only_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *audio_only_property;
static BOOL CALLBACK create_audio_only(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"IsAudioOnly", 11, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &audio_only_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_IsAudioOnly(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&audio_only_once, create_audio_only, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)audio_only_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE autoplay_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *autoplay_property;
static BOOL CALLBACK create_autoplay(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"AutoPlay", 8, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, TRUE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &autoplay_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AutoPlay(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&autoplay_once, create_autoplay, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)autoplay_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE volume_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *volume_property;
static BOOL CALLBACK create_volume(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"Volume", 6, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 0.5, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &volume_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Volume(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&volume_once, create_volume, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)volume_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE balance_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *balance_property;
static BOOL CALLBACK create_balance(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"Balance", 7, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 0.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &balance_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Balance(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&balance_once, create_balance, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)balance_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE natural_video_height_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *natural_video_height_property;
static BOOL CALLBACK create_natural_video_height(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"NaturalVideoHeight", 18, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Int32", 5, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(values, 0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &natural_video_height_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_NaturalVideoHeight(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&natural_video_height_once, create_natural_video_height, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)natural_video_height_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE natural_video_width_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *natural_video_width_property;
static BOOL CALLBACK create_natural_video_width(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"NaturalVideoWidth", 17, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Int32", 5, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(values, 0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &natural_video_width_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_NaturalVideoWidth(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&natural_video_width_once, create_natural_video_width, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)natural_video_width_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE duration_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *duration_property;
static BOOL CALLBACK create_duration(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"NaturalDuration", 15, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Duration", 24, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_duration((__x_ABI_CWine_CXaml_CXamlDuration){0, 0}, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &duration_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_NaturalDuration(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&duration_once, create_duration, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)duration_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE position_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *position_property;
static BOOL CALLBACK create_position(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"Position", 8, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.TimeSpan", 27, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateTimeSpan(values, (TimeSpan){0}, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &position_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Position(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&position_once, create_position, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)position_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE download_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *download_property;
static BOOL CALLBACK create_download(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"DownloadProgress", 16, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 0.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &download_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_DownloadProgress(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&download_once, create_download, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)download_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE buffer_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *buffer_property;
static BOOL CALLBACK create_buffer(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"BufferingProgress", 17, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 0.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &buffer_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_BufferingProgress(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&buffer_once, create_buffer, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)buffer_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE download_progress_offset_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *download_progress_offset_property;
static BOOL CALLBACK create_download_progress_offset(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"DownloadProgressOffset", 22, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 0.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &download_progress_offset_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_DownloadProgressOffset(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&download_progress_offset_once, create_download_progress_offset, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)download_progress_offset_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE state_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *state_property;
static BOOL CALLBACK create_state(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"CurrentState", 12, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.MediaElementState", 39, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_media_state(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &state_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_CurrentState(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&state_once, create_state, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)state_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE can_seek_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *can_seek_property;
static BOOL CALLBACK create_can_seek(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"CanSeek", 7, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &can_seek_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_CanSeek(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&can_seek_once, create_can_seek, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)can_seek_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE can_pause_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *can_pause_property;
static BOOL CALLBACK create_can_pause(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"CanPause", 8, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &can_pause_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_CanPause(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&can_pause_once, create_can_pause, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)can_pause_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE stream_count_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *stream_count_property;
static BOOL CALLBACK create_stream_count(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"AudioStreamCount", 16, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Int32", 5, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(values, 0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &stream_count_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AudioStreamCount(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&stream_count_once, create_stream_count, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)stream_count_property; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI get_AudioStreamIndex(IMediaElementStatics *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static INIT_ONCE playback_rate_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *playback_rate_property;
static BOOL CALLBACK create_playback_rate(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"PlaybackRate", 12, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 1.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &playback_rate_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_PlaybackRate(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&playback_rate_once, create_playback_rate, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)playback_rate_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE loop_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *loop_property;
static BOOL CALLBACK create_loop(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"IsLooping", 9, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &loop_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_IsLooping(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&loop_once, create_loop, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)loop_property; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI get_PlayToSource(IMediaElementStatics *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static INIT_ONCE rate_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *rate_property;
static BOOL CALLBACK create_rate(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"DefaultPlaybackRate", 19, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Double", 6, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(values, 1.0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &rate_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_DefaultPlaybackRate(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&rate_once, create_rate, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)rate_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE width_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *width_property;
static BOOL CALLBACK create_width(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"AspectRatioWidth", 16, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Int32", 5, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(values, 0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &width_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AspectRatioWidth(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&width_once, create_width, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)width_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE height_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *height_property;
static BOOL CALLBACK create_height(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"AspectRatioHeight", 17, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Int32", 5, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateInt32(values, 0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &height_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AspectRatioHeight(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&height_once, create_height, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)height_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE realtime_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *realtime_property;
static BOOL CALLBACK create_realtime(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"RealTimePlayback", 16, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &realtime_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_RealTimePlayback(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&realtime_once, create_realtime, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)realtime_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE category_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *category_property;
static BOOL CALLBACK create_category(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"AudioCategory", 13, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.AudioCategory", 35, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_audio_category(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &category_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AudioCategory(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&category_once, create_category, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)category_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE device_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *device_property;
static BOOL CALLBACK create_device(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"AudioDeviceType", 15, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.AudioDeviceType", 37, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_audio_device(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &device_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_AudioDeviceType(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&device_once, create_device, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)device_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE protection_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *protection_property;
static BOOL CALLBACK create_protection(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    TypeName type = {0}, owner = {0}; HSTRING name = NULL; HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"ProtectionManager", 17, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Media.Protection.MediaProtectionManager", 47, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, NULL, &protection_property); IDependencyPropertyStatics_Release(statics); }
    WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name); return SUCCEEDED(hr);
}
static HRESULT WINAPI get_ProtectionManager(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&protection_once, create_protection, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)protection_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE requested_packing_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *requested_packing_property;
static BOOL CALLBACK create_requested_packing(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"Stereo3DVideoPackingMode", 24, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.Stereo3DVideoPackingMode", 46, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_stereo_packing(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &requested_packing_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Stereo3DVideoPackingMode(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&requested_packing_once, create_requested_packing, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)requested_packing_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE render_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *render_property;
static BOOL CALLBACK create_render(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"Stereo3DVideoRenderMode", 23, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.Stereo3DVideoRenderMode", 45, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_stereo_render(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &render_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_Stereo3DVideoRenderMode(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&render_once, create_render, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)render_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE stereo_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *stereo_property;
static BOOL CALLBACK create_stereo(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"IsStereo3DVideo", 15, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &stereo_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_IsStereo3DVideo(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&stereo_once, create_stereo, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)stereo_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE packing_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *packing_property;
static BOOL CALLBACK create_packing(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"ActualStereo3DVideoPackingMode", 30, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.Stereo3DVideoPackingMode", 46, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_stereo_packing(0, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &packing_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_ActualStereo3DVideoPackingMode(IMediaElementStatics *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&packing_once, create_packing, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)packing_property; IInspectable_AddRef(*out); return S_OK;
}
static const IMediaElementStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release, statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    get_PosterSource, get_Source, get_IsMuted, get_IsAudioOnly, get_AutoPlay, get_Volume, get_Balance, get_NaturalVideoHeight, get_NaturalVideoWidth, get_NaturalDuration, get_Position, get_DownloadProgress, get_BufferingProgress, get_DownloadProgressOffset, get_CurrentState, get_CanSeek, get_CanPause, get_AudioStreamCount, get_AudioStreamIndex, get_PlaybackRate, get_IsLooping, get_PlayToSource, get_DefaultPlaybackRate, get_AspectRatioWidth, get_AspectRatioHeight, get_RealTimePlayback, get_AudioCategory, get_AudioDeviceType, get_ProtectionManager, get_Stereo3DVideoPackingMode, get_Stereo3DVideoRenderMode, get_IsStereo3DVideo, get_ActualStereo3DVideoPackingMode};
DEFINE_IINSPECTABLE_(statics2, IMediaElementStatics2, struct media_factory, from_statics2, statics2, &impl->activation)
static INIT_ONCE transport_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *transport_property;
static BOOL CALLBACK create_transport(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"AreTransportControlsEnabled", 27, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &transport_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_transport(IMediaElementStatics2 *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&transport_once, create_transport, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)transport_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE stretch_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *stretch_property;
static BOOL CALLBACK create_stretch(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    type.Kind = 1;
    hr = WindowsCreateString(L"Stretch", 7, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Media.Stretch", 29, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = xaml_box_stretch(2, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &stretch_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_stretch(IMediaElementStatics2 *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&stretch_once, create_stretch, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)stretch_property; IInspectable_AddRef(*out); return S_OK;
}
static INIT_ONCE fullwindow_once = INIT_ONCE_STATIC_INIT;
static IDependencyProperty *fullwindow_property;
static BOOL CALLBACK create_fullwindow(INIT_ONCE *once, void *param, void **context)
{
    IDependencyPropertyStatics *statics;
    IPropertyValueStatics *values = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *zero = NULL;
    HSTRING class_name = NULL;
    TypeName type = {0}, owner = {0};
    HSTRING name = NULL;
    HRESULT hr;
    hr = WindowsCreateString(L"IsFullWindow", 12, &name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Boolean", 7, &type.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.UI.Xaml.Controls.MediaElement", 37, &owner.Name);
    if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &class_name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&values);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateBoolean(values, FALSE, &zero);
    if (SUCCEEDED(hr)) hr = xaml_create_property_metadata(zero, NULL, NULL, &metadata);
    if (SUCCEEDED(hr)) hr = IActivationFactory_QueryInterface(xaml_dependency_property_factory, &IID_IDependencyPropertyStatics, (void **)&statics);
    if (SUCCEEDED(hr)) { hr = IDependencyPropertyStatics_Register(statics, name, type, owner, metadata, &fullwindow_property); IDependencyPropertyStatics_Release(statics); }
    if (metadata) IPropertyMetadata_Release(metadata); if (zero) IInspectable_Release(zero); if (values) IPropertyValueStatics_Release(values);
    WindowsDeleteString(class_name); WindowsDeleteString(owner.Name); WindowsDeleteString(type.Name); WindowsDeleteString(name);
    return SUCCEEDED(hr);
}
static HRESULT WINAPI get_fullwindow(IMediaElementStatics2 *iface, IInspectable **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!InitOnceExecuteOnce(&fullwindow_once, create_fullwindow, NULL, NULL)) return E_FAIL;
    *out = (IInspectable *)fullwindow_property; IInspectable_AddRef(*out); return S_OK;
}
static HRESULT WINAPI get_playto(IMediaElementStatics2 *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IMediaElementStatics2Vtbl statics2_vtbl = {statics2_QueryInterface, statics2_AddRef, statics2_Release, statics2_GetIids, statics2_GetRuntimeClassName, statics2_GetTrustLevel, get_transport, get_stretch, get_fullwindow, get_playto};
static struct media_factory factory = {{&activation_vtbl}, {&statics_vtbl}, {&statics2_vtbl}};
IActivationFactory *xaml_media_element_factory = &factory.activation;
