/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct xbox_provider
{
    IWebAccountProvider IWebAccountProvider_iface;
    LONG ref;
    struct web_auth_runtime runtime;
};
static struct xbox_provider *impl_from_provider(IWebAccountProvider *iface)
{ return CONTAINING_RECORD(iface, struct xbox_provider, IWebAccountProvider_iface); }
static HRESULT WINAPI provider_query(IWebAccountProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IWebAccountProvider) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = iface;
    IWebAccountProvider_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI provider_addref(IWebAccountProvider *iface)
{ return InterlockedIncrement(&impl_from_provider(iface)->ref); }
static ULONG WINAPI provider_release(IWebAccountProvider *iface)
{
    struct xbox_provider *provider = impl_from_provider(iface);
    ULONG ref = InterlockedDecrement(&provider->ref);
    if (!ref) { web_auth_close_runtime(&provider->runtime); free(provider); }
    return ref;
}
static HRESULT WINAPI provider_iids(IWebAccountProvider *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(sizeof(*result)))) return E_OUTOFMEMORY;
    *result = IID_IWebAccountProvider;
    *count = 1; *iids = result;
    return S_OK;
}
static HRESULT WINAPI provider_name(IWebAccountProvider *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Credentials.WebAccountProvider";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI provider_trust(IWebAccountProvider *iface, TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI provider_id(IWebAccountProvider *iface, HSTRING *out)
{
    static const WCHAR id[] = L"https://xsts.auth.xboxlive.com";
    if (!out) return E_POINTER;
    return WindowsCreateString(id, ARRAY_SIZE(id) - 1, out);
}
static HRESULT WINAPI provider_display(IWebAccountProvider *iface, HSTRING *out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI provider_icon(IWebAccountProvider *iface, IUriRuntimeClass **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static const IWebAccountProviderVtbl provider_vtbl = {provider_query, provider_addref, provider_release,
    provider_iids, provider_name, provider_trust, provider_id, provider_display, provider_icon};

BOOL web_auth_is_provider(IWebAccountProvider *provider)
{ return provider && provider->lpVtbl == &provider_vtbl; }

HRESULT web_auth_create_provider(IWebAccountProvider **out)
{
    struct xbox_provider *provider;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(provider = calloc(1, sizeof(*provider)))) return E_OUTOFMEMORY;
    provider->IWebAccountProvider_iface.lpVtbl = &provider_vtbl;
    provider->ref = 1;
    if (FAILED(hr = web_auth_open_runtime(&provider->runtime))) { free(provider); return hr; }
    *out = &provider->IWebAccountProvider_iface;
    return S_OK;
}
