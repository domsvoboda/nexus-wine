/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct token_response
{
    IWebTokenResponse iface;
    LONG ref;
    HSTRING token;
    IWebAccount *account;
    IMap_HSTRING_HSTRING *properties;
};
static struct token_response *from_response(IWebTokenResponse *iface)
{ return CONTAINING_RECORD(iface, struct token_response, iface); }
static HRESULT WINAPI response_query(IWebTokenResponse *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IWebTokenResponse)) return E_NOINTERFACE;
    *out = iface; IWebTokenResponse_AddRef(iface); return S_OK;
}
static ULONG WINAPI response_addref(IWebTokenResponse *iface) { return InterlockedIncrement(&from_response(iface)->ref); }
static ULONG WINAPI response_release(IWebTokenResponse *iface)
{
    struct token_response *response = from_response(iface);
    ULONG ref = InterlockedDecrement(&response->ref);
    if (!ref)
    {
        WindowsDeleteString(response->token);
        IWebAccount_Release(response->account);
        IMap_HSTRING_HSTRING_Release(response->properties);
        free(response);
    }
    return ref;
}
static HRESULT WINAPI response_iids(IWebTokenResponse *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IWebTokenResponse; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI response_name(IWebTokenResponse *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebTokenResponse";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI response_trust(IWebTokenResponse *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI response_token(IWebTokenResponse *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(from_response(iface)->token, out); }
static HRESULT WINAPI response_error(IWebTokenResponse *iface, IWebProviderError **out)
{ if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI response_account(IWebTokenResponse *iface, IWebAccount **out)
{ if (!out) return E_POINTER; *out = from_response(iface)->account; IWebAccount_AddRef(*out); return S_OK; }
static HRESULT WINAPI response_properties(IWebTokenResponse *iface, IMap_HSTRING_HSTRING **out)
{ if (!out) return E_POINTER; *out = from_response(iface)->properties; IMap_HSTRING_HSTRING_AddRef(*out); return S_OK; }
static const IWebTokenResponseVtbl response_vtbl = {response_query, response_addref, response_release, response_iids,
    response_name, response_trust, response_token, response_error, response_account, response_properties};

/* This constructor only projects its inputs; callers must establish token and
 * account provenance before making a success result available to an app. */
HRESULT web_auth_create_response(HSTRING token, IWebAccount *account, IMap_HSTRING_HSTRING *properties,
        IWebTokenResponse **out)
{
    struct token_response *response;
    char handle[65];
    UINT64 generation;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (WindowsIsStringEmpty(token) || !account || !properties) return E_INVALIDARG;
    hr = web_auth_account_binding(account, handle, &generation);
    SecureZeroMemory(handle, sizeof(handle));
    if (FAILED(hr)) return hr;
    if (!(response = calloc(1, sizeof(*response)))) return E_OUTOFMEMORY;
    response->iface.lpVtbl = &response_vtbl; response->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(token, &response->token))) { free(response); return hr; }
    response->account = account; IWebAccount_AddRef(account);
    response->properties = properties; IMap_HSTRING_HSTRING_AddRef(properties);
    *out = &response->iface;
    return S_OK;
}
