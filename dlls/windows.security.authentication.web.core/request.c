/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct web_request
{
    IWebTokenRequest IWebTokenRequest_iface;
    LONG ref;
    IWebAccountProvider *provider;
    HSTRING scope, client_id;
    WebTokenRequestPromptType prompt;
    IMap_HSTRING_HSTRING *properties;
};

static struct web_request *impl_from_request(IWebTokenRequest *iface)
{ return CONTAINING_RECORD(iface, struct web_request, IWebTokenRequest_iface); }
static HRESULT WINAPI request_query(IWebTokenRequest *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IWebTokenRequest) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE;
    *out = iface;
    IWebTokenRequest_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI request_addref(IWebTokenRequest *iface)
{ return InterlockedIncrement(&impl_from_request(iface)->ref); }
static ULONG WINAPI request_release(IWebTokenRequest *iface)
{
    struct web_request *request = impl_from_request(iface);
    ULONG ref = InterlockedDecrement(&request->ref);
    if (!ref)
    {
        if (request->provider) IWebAccountProvider_Release(request->provider);
        WindowsDeleteString(request->scope);
        WindowsDeleteString(request->client_id);
        if (request->properties) IMap_HSTRING_HSTRING_Release(request->properties);
        free(request);
    }
    return ref;
}
static HRESULT WINAPI request_iids(IWebTokenRequest *iface, ULONG *count, IID **iids)
{
    IID *result;
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(result = CoTaskMemAlloc(sizeof(*result)))) return E_OUTOFMEMORY;
    *result = IID_IWebTokenRequest;
    *count = 1; *iids = result;
    return S_OK;
}
static HRESULT WINAPI request_name(IWebTokenRequest *iface, HSTRING *name)
{
    static const WCHAR class_name[] = L"Windows.Security.Authentication.Web.Core.WebTokenRequest";
    if (!name) return E_POINTER;
    return WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, name);
}
static HRESULT WINAPI request_trust(IWebTokenRequest *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI request_provider(IWebTokenRequest *iface, IWebAccountProvider **out)
{
    if (!out) return E_POINTER;
    *out = impl_from_request(iface)->provider;
    if (*out) IWebAccountProvider_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI request_scope(IWebTokenRequest *iface, HSTRING *out)
{ return out ? WindowsDuplicateString(impl_from_request(iface)->scope, out) : E_POINTER; }
static HRESULT WINAPI request_client(IWebTokenRequest *iface, HSTRING *out)
{ return out ? WindowsDuplicateString(impl_from_request(iface)->client_id, out) : E_POINTER; }
static HRESULT WINAPI request_prompt(IWebTokenRequest *iface, WebTokenRequestPromptType *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_request(iface)->prompt;
    return S_OK;
}
static HRESULT WINAPI request_properties(IWebTokenRequest *iface, IMap_HSTRING_HSTRING **out)
{
    if (!out) return E_POINTER;
    *out = impl_from_request(iface)->properties;
    IMap_HSTRING_HSTRING_AddRef(*out);
    return S_OK;
}
static const IWebTokenRequestVtbl request_vtbl = {request_query, request_addref, request_release, request_iids,
    request_name, request_trust, request_provider, request_scope, request_client, request_prompt, request_properties};

HRESULT web_auth_create_request(IWebAccountProvider *provider, HSTRING scope, HSTRING client_id,
        WebTokenRequestPromptType prompt, IWebTokenRequest **out)
{
    struct web_request *request;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!provider || (prompt != WebTokenRequestPromptType_Default && prompt != WebTokenRequestPromptType_ForceAuthentication))
        return E_INVALIDARG;
    if (!(request = calloc(1, sizeof(*request)))) return E_OUTOFMEMORY;
    request->IWebTokenRequest_iface.lpVtbl = &request_vtbl;
    request->ref = 1;
    request->provider = provider;
    IWebAccountProvider_AddRef(provider);
    request->prompt = prompt;
    if (FAILED(hr = WindowsDuplicateString(scope, &request->scope)) ||
        FAILED(hr = WindowsDuplicateString(client_id, &request->client_id)) ||
        FAILED(hr = web_auth_create_string_map(&request->properties)))
    {
        IWebTokenRequest_Release(&request->IWebTokenRequest_iface);
        return hr;
    }
    *out = &request->IWebTokenRequest_iface;
    return S_OK;
}
