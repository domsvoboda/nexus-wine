/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

struct manager_factory
{
    IActivationFactory IActivationFactory_iface;
    IWebAuthenticationCoreManagerStatics IWebAuthenticationCoreManagerStatics_iface;
    LONG ref;
};
static struct manager_factory manager;
static struct manager_factory *from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct manager_factory, IActivationFactory_iface); }
static struct manager_factory *from_statics(IWebAuthenticationCoreManagerStatics *iface)
{ return CONTAINING_RECORD(iface, struct manager_factory, IWebAuthenticationCoreManagerStatics_iface); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWebAuthenticationCoreManagerStatics)) *out = &from_activation(iface)->IWebAuthenticationCoreManagerStatics_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(sizeof(*result)))) return E_OUTOFMEMORY;
    *result = IID_IWebAuthenticationCoreManagerStatics;
    *count = 1; *iids = result;
    return S_OK;
}
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IWebAuthenticationCoreManagerStatics *iface, REFIID iid, void **out)
{ return factory_query(&from_statics(iface)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI statics_addref(IWebAuthenticationCoreManagerStatics *iface)
{ return factory_addref(&from_statics(iface)->IActivationFactory_iface); }
static ULONG WINAPI statics_release(IWebAuthenticationCoreManagerStatics *iface)
{ return factory_release(&from_statics(iface)->IActivationFactory_iface); }
static HRESULT WINAPI statics_iids(IWebAuthenticationCoreManagerStatics *iface, ULONG *count, IID **iids)
{ return factory_iids(&from_statics(iface)->IActivationFactory_iface, count, iids); }
static HRESULT WINAPI statics_name(IWebAuthenticationCoreManagerStatics *iface, HSTRING *out)
{ return factory_name(&from_statics(iface)->IActivationFactory_iface, out); }
static HRESULT WINAPI statics_trust(IWebAuthenticationCoreManagerStatics *iface, TrustLevel *out)
{ return factory_trust(&from_statics(iface)->IActivationFactory_iface, out); }
static HRESULT start_token(IWebTokenRequest *request, IWebAccount *account, NexusAuthIntent intent,
        IAsyncOperation_WebTokenRequestResult **out)
{
    IWebTokenRequestResult *result;
    IWebAccountProvider *provider = NULL;
    struct web_auth_snapshot snapshot;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!request) return E_INVALIDARG;
    hr = IWebTokenRequest_get_WebAccountProvider(request, &provider);
    if (SUCCEEDED(hr) && !web_auth_is_provider(provider)) hr = E_INVALIDARG;
    if (provider) IWebAccountProvider_Release(provider);
    if (SUCCEEDED(hr)) hr = web_auth_snapshot_request(request, &snapshot);
    if (SUCCEEDED(hr))
    {
        if ((snapshot.switch_account && (intent == NexusAuthSilent || account)) ||
            snapshot.prompt == WebTokenRequestPromptType_ForceAuthentication)
            hr = E_NOTIMPL;
        if (SUCCEEDED(hr))
        {
            if (account)
            {
                hr = web_auth_account_binding(account, snapshot.account_handle, &snapshot.account_generation);
                snapshot.account_expires = web_auth_account_expiry(account);
            }
        }
        if (SUCCEEDED(hr))
        {
            snapshot.intent = snapshot.switch_account ? NexusAuthSwitch : intent;
            hr = web_auth_token_start_package(&snapshot, out);
            web_auth_snapshot_clear(&snapshot);
            return hr;
        }
        web_auth_snapshot_clear(&snapshot);
    }
    if (FAILED(hr = web_auth_create_error_result(hr, &result))) return hr;
    hr = web_auth_token_error_completed(result, out);
    IWebTokenRequestResult_Release(result);
    return hr;
}
static HRESULT WINAPI statics_token(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
        IAsyncOperation_WebTokenRequestResult **out)
{ return start_token(request, NULL, NexusAuthSilent, out); }
static HRESULT WINAPI statics_interactive(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
        IAsyncOperation_WebTokenRequestResult **out)
{ return start_token(request, NULL, NexusAuthInteractive, out); }
static HRESULT WINAPI statics_token_account(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
        IWebAccount *account, IAsyncOperation_WebTokenRequestResult **out)
{
    if (!out) return E_POINTER;
    if (!account) { *out = NULL; return E_INVALIDARG; }
    return start_token(request, account, NexusAuthSilent, out);
}
static HRESULT WINAPI statics_interactive_account(IWebAuthenticationCoreManagerStatics *iface, IWebTokenRequest *request,
        IWebAccount *account, IAsyncOperation_WebTokenRequestResult **out)
{
    if (!out) return E_POINTER;
    if (!account) { *out = NULL; return E_INVALIDARG; }
    return start_token(request, account, NexusAuthInteractive, out);
}
static HRESULT WINAPI statics_account(IWebAuthenticationCoreManagerStatics *iface, IWebAccountProvider *provider,
        HSTRING id, IAsyncOperation_WebAccount **out)
{ return web_auth_find_account(provider, id, out); }
static HRESULT WINAPI statics_provider(IWebAuthenticationCoreManagerStatics *iface, HSTRING id,
        IAsyncOperation_WebAccountProvider **out)
{
    static const WCHAR xbox_id[] = L"https://xsts.auth.xboxlive.com";
    HSTRING_HEADER header;
    HSTRING expected;
    IWebAccountProvider *provider = NULL;
    INT32 order;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = WindowsCreateStringReference(xbox_id, ARRAY_SIZE(xbox_id) - 1, &header, &expected)) ||
        FAILED(hr = WindowsCompareStringOrdinal(id, expected, &order))) return hr;
    if (!order && FAILED(hr = web_auth_create_provider(&provider))) return hr;
    hr = web_auth_provider_completed(provider, out);
    if (provider) IWebAccountProvider_Release(provider);
    return hr;
}
static HRESULT WINAPI statics_provider_authority(IWebAuthenticationCoreManagerStatics *iface, HSTRING id, HSTRING authority,
        IAsyncOperation_WebAccountProvider **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IWebAuthenticationCoreManagerStaticsVtbl statics_vtbl = {statics_query, statics_addref, statics_release,
    statics_iids, statics_name, statics_trust, statics_token, statics_token_account, statics_interactive,
    statics_interactive_account, statics_account, statics_provider, statics_provider_authority};
static struct manager_factory manager = {{&activation_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *web_auth_manager_factory(void) { return &manager.IActivationFactory_iface; }
