/* WinRT Windows.ApplicationModel.DataTransfer.StandardDataFormats implementation
 *
 * Copyright (C) 2025 Zhiyi Zhang for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

struct standard_formats
{
    IActivationFactory IActivationFactory_iface;
    IStandardDataFormatsStatics IStandardDataFormatsStatics_iface;
    IStandardDataFormatsStatics2 IStandardDataFormatsStatics2_iface;
    LONG ref;
};

static inline struct standard_formats *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct standard_formats, IActivationFactory_iface);
}

static HRESULT WINAPI activation_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct standard_formats *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IStandardDataFormatsStatics))
    {
        *out = &impl->IStandardDataFormatsStatics_iface;
        IStandardDataFormatsStatics_AddRef(*out);
        return S_OK;
    }
    else if (IsEqualGUID(iid, &IID_IStandardDataFormatsStatics2))
    {
        *out = &impl->IStandardDataFormatsStatics2_iface;
        IStandardDataFormatsStatics2_AddRef(*out);
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI activation_factory_AddRef(IActivationFactory *iface)
{
    struct standard_formats *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p increasing refcount to %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI activation_factory_Release(IActivationFactory *iface)
{
    struct standard_formats *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p decreasing refcount to %lu.\n", iface, ref);
    return ref;
}

static HRESULT WINAPI activation_factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT WINAPI activation_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("iface %p, instance %p stub!\n", iface, instance);
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl activation_factory_vtbl =
{
    activation_factory_QueryInterface,
    activation_factory_AddRef,
    activation_factory_Release,
    /* IInspectable methods */
    activation_factory_GetIids,
    activation_factory_GetRuntimeClassName,
    activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    activation_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(standard_formats, IStandardDataFormatsStatics, struct standard_formats, IActivationFactory_iface)

static HRESULT WINAPI standard_formats_Text(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    static const WCHAR str[] = L"Text";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static HRESULT WINAPI standard_formats_Uri(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    FIXME("Uri format identifier not implemented.\n");
    return E_NOTIMPL;
}

static HRESULT WINAPI standard_formats_Html(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    static const WCHAR str[] = L"HTML Format";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static HRESULT WINAPI standard_formats_Rtf(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    static const WCHAR str[] = L"Rich Text Format";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static HRESULT WINAPI standard_formats_Bitmap(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    static const WCHAR str[] = L"Bitmap";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static HRESULT WINAPI standard_formats_StorageItems(IStandardDataFormatsStatics *iface, HSTRING *value)
{
    static const WCHAR str[] = L"Shell IDList Array";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static const struct IStandardDataFormatsStaticsVtbl standard_formats_vtbl =
{
    standard_formats_QueryInterface,
    standard_formats_AddRef,
    standard_formats_Release,
    standard_formats_GetIids,
    standard_formats_GetRuntimeClassName,
    standard_formats_GetTrustLevel,
    standard_formats_Text,
    standard_formats_Uri,
    standard_formats_Html,
    standard_formats_Rtf,
    standard_formats_Bitmap,
    standard_formats_StorageItems
};

DEFINE_IINSPECTABLE(standard_formats2, IStandardDataFormatsStatics2, struct standard_formats, IActivationFactory_iface)

static HRESULT WINAPI standard_formats2_WebLink(IStandardDataFormatsStatics2 *iface, HSTRING *value)
{
    static const WCHAR str[] = L"UniformResourceLocatorW";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static HRESULT WINAPI standard_formats2_ApplicationLink(IStandardDataFormatsStatics2 *iface, HSTRING *value)
{
    static const WCHAR str[] = L"ApplicationLink";
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, value );
}

static const struct IStandardDataFormatsStatics2Vtbl standard_formats2_vtbl =
{
    standard_formats2_QueryInterface,
    standard_formats2_AddRef,
    standard_formats2_Release,
    standard_formats2_GetIids,
    standard_formats2_GetRuntimeClassName,
    standard_formats2_GetTrustLevel,
    standard_formats2_WebLink,
    standard_formats2_ApplicationLink
};

static struct standard_formats standard_formats =
{
    {&activation_factory_vtbl},
    {&standard_formats_vtbl},
    {&standard_formats2_vtbl},
    1,
};

IActivationFactory *standard_formats_factory = &standard_formats.IActivationFactory_iface;
