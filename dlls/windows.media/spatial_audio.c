/* WinRT spatial audio format queries.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"
#include "objbase.h"
#include "initguid.h"
#include "mmdeviceapi.h"
#include "wine/debug.h"
#include "wine/mmdevice.h"

WINE_DEFAULT_DEBUG_CHANNEL(media);

struct spatial_device
{
    ISpatialAudioDeviceConfiguration ISpatialAudioDeviceConfiguration_iface;
    LONG ref;
    HSTRING device_id;
};

static struct spatial_device *impl_from_device( ISpatialAudioDeviceConfiguration *iface )
{
    return CONTAINING_RECORD( iface, struct spatial_device, ISpatialAudioDeviceConfiguration_iface );
}

static HRESULT WINAPI device_QueryInterface( ISpatialAudioDeviceConfiguration *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_ISpatialAudioDeviceConfiguration ))
        return E_NOINTERFACE;
    *out = iface;
    ISpatialAudioDeviceConfiguration_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI device_AddRef( ISpatialAudioDeviceConfiguration *iface )
{
    return InterlockedIncrement( &impl_from_device(iface)->ref );
}

static ULONG WINAPI device_Release( ISpatialAudioDeviceConfiguration *iface )
{
    struct spatial_device *device = impl_from_device( iface );
    ULONG ref = InterlockedDecrement( &device->ref );

    if (!ref)
    {
        WindowsDeleteString( device->device_id );
        free( device );
    }
    return ref;
}

static HRESULT get_iid( REFIID iid, ULONG *count, IID **out )
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc( sizeof(**out) ))) return E_OUTOFMEMORY;
    **out = *iid;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI device_GetIids( ISpatialAudioDeviceConfiguration *iface, ULONG *count, IID **out )
{
    return get_iid( &IID_ISpatialAudioDeviceConfiguration, count, out );
}

static HRESULT WINAPI device_GetRuntimeClassName( ISpatialAudioDeviceConfiguration *iface, HSTRING *out )
{
    const WCHAR *name = RuntimeClass_Windows_Media_Audio_SpatialAudioDeviceConfiguration;
    return WindowsCreateString( name, wcslen(name), out );
}

static HRESULT WINAPI device_GetTrustLevel( ISpatialAudioDeviceConfiguration *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI device_get_DeviceId( ISpatialAudioDeviceConfiguration *iface, HSTRING *out )
{
    return WindowsDuplicateString( impl_from_device(iface)->device_id, out );
}

static HRESULT WINAPI device_get_IsSpatialAudioSupported( ISpatialAudioDeviceConfiguration *iface, boolean *out )
{
    if (!out) return E_POINTER;
    /* Wine does not expose the Windows spatial format providers. */
    *out = FALSE;
    return S_OK;
}

static HRESULT WINAPI device_IsSpatialAudioFormatSupported( ISpatialAudioDeviceConfiguration *iface,
                                                            HSTRING subtype, boolean *out )
{
    return device_get_IsSpatialAudioSupported( iface, out );
}

static HRESULT WINAPI device_get_format( ISpatialAudioDeviceConfiguration *iface, HSTRING *out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return S_OK;
}

static HRESULT WINAPI device_SetDefaultSpatialAudioFormatAsync( ISpatialAudioDeviceConfiguration *iface,
        HSTRING subtype, IAsyncOperation_SetDefaultSpatialAudioFormatResult **out )
{
    FIXME( "iface %p, subtype %s, out %p stub.\n", iface, debugstr_hstring(subtype), out );
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI device_add_ConfigurationChanged( ISpatialAudioDeviceConfiguration *iface,
        ITypedEventHandler_SpatialAudioDeviceConfiguration_IInspectable *handler, EventRegistrationToken *token )
{
    FIXME( "iface %p, handler %p, token %p stub.\n", iface, handler, token );
    if (!token) return E_POINTER;
    token->value = 0;
    return E_NOTIMPL;
}

static HRESULT WINAPI device_remove_ConfigurationChanged( ISpatialAudioDeviceConfiguration *iface, EventRegistrationToken token )
{
    FIXME( "iface %p, token %s stub.\n", iface, wine_dbgstr_longlong(token.value) );
    return E_NOTIMPL;
}

static const ISpatialAudioDeviceConfigurationVtbl device_vtbl =
{
    device_QueryInterface, device_AddRef, device_Release, device_GetIids, device_GetRuntimeClassName,
    device_GetTrustLevel, device_get_DeviceId, device_get_IsSpatialAudioSupported, device_IsSpatialAudioFormatSupported,
    device_get_format, device_get_format, device_SetDefaultSpatialAudioFormatAsync,
    device_add_ConfigurationChanged, device_remove_ConfigurationChanged,
};

struct spatial_factory
{
    IActivationFactory activation;
    ISpatialAudioDeviceConfigurationStatics ISpatialAudioDeviceConfigurationStatics_iface;
    ISpatialAudioFormatSubtypeStatics ISpatialAudioFormatSubtypeStatics_iface;
    ISpatialAudioFormatSubtypeStatics2 ISpatialAudioFormatSubtypeStatics2_iface;
    const WCHAR *name;
    const IID *iid;
    LONG ref;
};

static struct spatial_factory *impl_from_activation( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct spatial_factory, activation );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct spatial_factory *factory = impl_from_activation( iface );

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ) || IsEqualGUID( iid, &IID_IAgileObject ))
        *out = iface;
    else if (IsEqualGUID( iid, &IID_ISpatialAudioFormatSubtypeStatics2 ) && factory->ISpatialAudioFormatSubtypeStatics2_iface.lpVtbl)
        *out = &factory->ISpatialAudioFormatSubtypeStatics2_iface;
    else if (!IsEqualGUID( iid, factory->iid ))
        return E_NOINTERFACE;
    else if (IsEqualGUID( iid, &IID_ISpatialAudioDeviceConfigurationStatics ))
        *out = &factory->ISpatialAudioDeviceConfigurationStatics_iface;
    else
        *out = &factory->ISpatialAudioFormatSubtypeStatics_iface;

    IActivationFactory_AddRef( iface );
    return S_OK;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &impl_from_activation(iface)->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &impl_from_activation(iface)->ref );
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **out )
{
    const struct spatial_factory *factory = impl_from_activation( iface );

    if (!factory->ISpatialAudioFormatSubtypeStatics2_iface.lpVtbl) return get_iid( factory->iid, count, out );
    if (!count || !out) return E_POINTER;
    *count = 0;
    if (!(*out = CoTaskMemAlloc( 2 * sizeof(**out) ))) return E_OUTOFMEMORY;
    (*out)[0] = IID_ISpatialAudioFormatSubtypeStatics;
    (*out)[1] = IID_ISpatialAudioFormatSubtypeStatics2;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *out )
{
    const WCHAR *name = impl_from_activation(iface)->name;
    return WindowsCreateString( name, wcslen(name), out );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *out )
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( configuration, ISpatialAudioDeviceConfigurationStatics, struct spatial_factory, activation )
DEFINE_IINSPECTABLE( subtype, ISpatialAudioFormatSubtypeStatics, struct spatial_factory, activation )
DEFINE_IINSPECTABLE( subtype2, ISpatialAudioFormatSubtypeStatics2, struct spatial_factory, activation )

static HRESULT WINAPI configuration_GetForDeviceId( ISpatialAudioDeviceConfigurationStatics *iface,
                                                      HSTRING id, ISpatialAudioDeviceConfiguration **out )
{
    WCHAR endpoint_id[MMDEVICE_ENDPOINT_ID_LENGTH + 1];
    const WCHAR *separator;
    IMMDeviceEnumerator *enumerator;
    struct spatial_device *device;
    IMMDevice *endpoint;
    const WCHAR *name;
    UINT32 length;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    name = WindowsGetStringRawBuffer( id, &length );
    if (!length || wcslen(name) != length) return E_INVALIDARG;

    if (!_wcsnicmp( name, MMDEVICE_INTERFACE_PREFIX, ARRAY_SIZE(MMDEVICE_INTERFACE_PREFIX) - 1 ))
    {
        separator = wcschr( name + ARRAY_SIZE(MMDEVICE_INTERFACE_PREFIX) - 1, '#' );
        if (!separator || separator - name != ARRAY_SIZE(MMDEVICE_INTERFACE_PREFIX) - 1 + MMDEVICE_ENDPOINT_ID_LENGTH)
            return E_INVALIDARG;
        mmdevice_copy_endpoint_id( endpoint_id, name );
        name = endpoint_id;
    }

    if (FAILED(hr = CoCreateInstance( &CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER,
                                      &IID_IMMDeviceEnumerator, (void **)&enumerator ))) return hr;
    hr = IMMDeviceEnumerator_GetDevice( enumerator, name, &endpoint );
    IMMDeviceEnumerator_Release( enumerator );
    if (FAILED(hr)) return hr;
    IMMDevice_Release( endpoint );

    if (!(device = calloc( 1, sizeof(*device) ))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString( id, &device->device_id )))
    {
        free( device );
        return hr;
    }
    device->ISpatialAudioDeviceConfiguration_iface.lpVtbl = &device_vtbl;
    device->ref = 1;
    *out = &device->ISpatialAudioDeviceConfiguration_iface;
    return S_OK;
}

static HRESULT WINAPI subtype_get_WindowsSonic( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{B53D940C-B846-4831-9F76-D102B9B725A0}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static HRESULT WINAPI subtype_get_DolbyAtmosForHeadphones( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{1459AC38-3875-49BF-BB59-0FE80F4D395D}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static HRESULT WINAPI subtype_get_DolbyAtmosForHomeTheater( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{A289735D-FA3E-4E35-9D7D-B6F896ACB2E7}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static HRESULT WINAPI subtype_get_DolbyAtmosForSpeakers( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{4C81E564-C8EF-4AD9-9F2C-9EF995533790}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static HRESULT WINAPI subtype_get_DTSHeadphoneX( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{4444ACB0-8DC0-4C2C-A0D8-2C76DB470F86}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static HRESULT WINAPI subtype_get_DTSXUltra( ISpatialAudioFormatSubtypeStatics *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{ADAFD3C6-AC4C-404A-836A-9615E9060564}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static const ISpatialAudioDeviceConfigurationStaticsVtbl configuration_vtbl =
{
    configuration_QueryInterface, configuration_AddRef, configuration_Release, configuration_GetIids,
    configuration_GetRuntimeClassName, configuration_GetTrustLevel, configuration_GetForDeviceId,
};

static HRESULT WINAPI subtype2_get_DTSXForHomeTheater( ISpatialAudioFormatSubtypeStatics2 *iface, HSTRING *out )
{
    static const WCHAR id[] = L"{10201B4A-3322-4967-BF40-2CAA9BAFCA44}";
    return WindowsCreateString( id, ARRAY_SIZE(id) - 1, out );
}

static const ISpatialAudioFormatSubtypeStaticsVtbl subtype_vtbl =
{
    subtype_QueryInterface, subtype_AddRef, subtype_Release, subtype_GetIids,
    subtype_GetRuntimeClassName, subtype_GetTrustLevel,
    subtype_get_WindowsSonic, subtype_get_DolbyAtmosForHeadphones, subtype_get_DolbyAtmosForHomeTheater,
    subtype_get_DolbyAtmosForSpeakers, subtype_get_DTSHeadphoneX, subtype_get_DTSXUltra,
};

static const ISpatialAudioFormatSubtypeStatics2Vtbl subtype2_vtbl =
{
    subtype2_QueryInterface, subtype2_AddRef, subtype2_Release, subtype2_GetIids,
    subtype2_GetRuntimeClassName, subtype2_GetTrustLevel, subtype2_get_DTSXForHomeTheater,
};

static struct spatial_factory configuration_factory =
{
    .activation = {&factory_vtbl},
    .ISpatialAudioDeviceConfigurationStatics_iface = {&configuration_vtbl},
    .name = RuntimeClass_Windows_Media_Audio_SpatialAudioDeviceConfiguration,
    .iid = &IID_ISpatialAudioDeviceConfigurationStatics,
    .ref = 1,
};

static struct spatial_factory subtype_factory =
{
    .activation = {&factory_vtbl},
    .ISpatialAudioFormatSubtypeStatics_iface = {&subtype_vtbl},
    .ISpatialAudioFormatSubtypeStatics2_iface = {&subtype2_vtbl},
    .name = RuntimeClass_Windows_Media_Audio_SpatialAudioFormatSubtype,
    .iid = &IID_ISpatialAudioFormatSubtypeStatics,
    .ref = 1,
};

IActivationFactory *spatial_audio_configuration_factory = &configuration_factory.activation;
IActivationFactory *spatial_audio_subtype_factory = &subtype_factory.activation;
