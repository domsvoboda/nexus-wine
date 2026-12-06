/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "private.h"

struct request_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebTokenRequestFactory IWebTokenRequestFactory_iface;
    LONG ref;
};
static struct request_factory factory;
static struct request_factory *impl_from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct request_factory, IActivationFactory_iface); }
static struct request_factory *impl_from_request_factory(IWebTokenRequestFactory *iface)
{ return CONTAINING_RECORD(iface, struct request_factory, IWebTokenRequestFactory_iface); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct request_factory *object = impl_from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWebTokenRequestFactory)) *out = &object->IWebTokenRequestFactory_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface)
{ return InterlockedIncrement(&impl_from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface)
{ return InterlockedDecrement(&impl_from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(sizeof(*result)))) return E_OUTOFMEMORY;
    *result = IID_IWebTokenRequestFactory;
    *count = 1; *iids = result;
    return S_OK;
}
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebTokenRequest";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI request_factory_query(IWebTokenRequestFactory *iface, REFIID iid, void **out)
{ return factory_query(&impl_from_request_factory(iface)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI request_factory_addref(IWebTokenRequestFactory *iface)
{ return factory_addref(&impl_from_request_factory(iface)->IActivationFactory_iface); }
static ULONG WINAPI request_factory_release(IWebTokenRequestFactory *iface)
{ return factory_release(&impl_from_request_factory(iface)->IActivationFactory_iface); }
static HRESULT WINAPI request_factory_iids(IWebTokenRequestFactory *iface, ULONG *count, IID **iids)
{ return factory_iids(&impl_from_request_factory(iface)->IActivationFactory_iface, count, iids); }
static HRESULT WINAPI request_factory_name(IWebTokenRequestFactory *iface, HSTRING *out)
{ return factory_name(&impl_from_request_factory(iface)->IActivationFactory_iface, out); }
static HRESULT WINAPI request_factory_trust(IWebTokenRequestFactory *iface, TrustLevel *level)
{ return factory_trust(&impl_from_request_factory(iface)->IActivationFactory_iface, level); }
static HRESULT WINAPI request_factory_create(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
        HSTRING scope, HSTRING client, IWebTokenRequest **out)
{ return web_auth_create_request(provider, scope, client, WebTokenRequestPromptType_Default, out); }
static HRESULT WINAPI request_factory_create_prompt(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
        HSTRING scope, HSTRING client, WebTokenRequestPromptType prompt, IWebTokenRequest **out)
{ return web_auth_create_request(provider, scope, client, prompt, out); }
static HRESULT WINAPI request_factory_create_provider(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
        IWebTokenRequest **out)
{ return web_auth_create_request(provider, NULL, NULL, WebTokenRequestPromptType_Default, out); }
static HRESULT WINAPI request_factory_create_scope(IWebTokenRequestFactory *iface, IWebAccountProvider *provider,
        HSTRING scope, IWebTokenRequest **out)
{ return web_auth_create_request(provider, scope, NULL, WebTokenRequestPromptType_Default, out); }
static const IWebTokenRequestFactoryVtbl request_factory_vtbl = {request_factory_query, request_factory_addref,
    request_factory_release, request_factory_iids, request_factory_name, request_factory_trust,
    request_factory_create, request_factory_create_prompt, request_factory_create_provider, request_factory_create_scope};
static struct request_factory factory = {{&activation_vtbl}, {&request_factory_vtbl}, 1};

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebTokenRequest";
    static const WCHAR manager_name[] = L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager";
    INT32 order;
    HSTRING_HEADER header;
    HSTRING expected;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = WindowsCreateStringReference(name, ARRAY_SIZE(name) - 1, &header, &expected))) return hr;
    if (FAILED(hr = WindowsCompareStringOrdinal(classid, expected, &order))) return hr;
    if (!order) return IActivationFactory_QueryInterface(&factory.IActivationFactory_iface, &IID_IActivationFactory, (void **)out);
    if (FAILED(hr = WindowsCreateStringReference(manager_name, ARRAY_SIZE(manager_name) - 1, &header, &expected)) ||
        FAILED(hr = WindowsCompareStringOrdinal(classid, expected, &order))) return hr;
    if (!order) return IActivationFactory_QueryInterface(web_auth_manager_factory(), &IID_IActivationFactory, (void **)out);
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
HRESULT WINAPI DllCanUnloadNow(void) { return S_FALSE; }
