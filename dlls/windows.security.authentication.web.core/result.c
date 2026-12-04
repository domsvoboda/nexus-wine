/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct provider_error { IWebProviderError iface; LONG ref; UINT32 code; IMap_HSTRING_HSTRING *properties; };
static struct provider_error *from_error(IWebProviderError *iface) { return CONTAINING_RECORD(iface, struct provider_error, iface); }
static HRESULT WINAPI error_query(IWebProviderError *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IWebProviderError)) return E_NOINTERFACE;
    *out = iface; IWebProviderError_AddRef(iface); return S_OK;
}
static ULONG WINAPI error_addref(IWebProviderError *iface) { return InterlockedIncrement(&from_error(iface)->ref); }
static ULONG WINAPI error_release(IWebProviderError *iface)
{
    struct provider_error *error = from_error(iface);
    ULONG ref = InterlockedDecrement(&error->ref);
    if (!ref) { if (error->properties) IMap_HSTRING_HSTRING_Release(error->properties); free(error); }
    return ref;
}
static HRESULT WINAPI error_iids(IWebProviderError *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IWebProviderError; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI error_name(IWebProviderError *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebProviderError";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI error_trust(IWebProviderError *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI error_code(IWebProviderError *iface, UINT32 *out)
{ if (!out) return E_POINTER; *out = from_error(iface)->code; return S_OK; }
static HRESULT WINAPI error_message(IWebProviderError *iface, HSTRING *out)
{
    static const WCHAR message[] = L"The Xbox web-account request is not supported by this runtime.";
    static const WCHAR missing_client[] = L"No client ID is available for this package.";
    if (!out) return E_POINTER;
    if (from_error(iface)->code == (UINT32)HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
        return WindowsCreateString(missing_client, ARRAY_SIZE(missing_client) - 1, out);
    return WindowsCreateString(message, ARRAY_SIZE(message) - 1, out);
}
static HRESULT WINAPI error_properties(IWebProviderError *iface, IMap_HSTRING_HSTRING **out)
{
    if (!out) return E_POINTER;
    *out = from_error(iface)->properties;
    IMap_HSTRING_HSTRING_AddRef(*out); return S_OK;
}
static const IWebProviderErrorVtbl error_vtbl = {error_query, error_addref, error_release, error_iids,
    error_name, error_trust, error_code, error_message, error_properties};

struct token_result { IWebTokenRequestResult iface; LONG ref; IWebProviderError *error; IVectorView_WebTokenResponse *responses; WebTokenRequestStatus status; };
static struct token_result *from_result(IWebTokenRequestResult *iface) { return CONTAINING_RECORD(iface, struct token_result, iface); }
static HRESULT WINAPI result_query(IWebTokenRequestResult *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IWebTokenRequestResult)) return E_NOINTERFACE;
    *out = iface; IWebTokenRequestResult_AddRef(iface); return S_OK;
}
static ULONG WINAPI result_addref(IWebTokenRequestResult *iface) { return InterlockedIncrement(&from_result(iface)->ref); }
static ULONG WINAPI result_release(IWebTokenRequestResult *iface)
{
    struct token_result *result = from_result(iface);
    ULONG ref = InterlockedDecrement(&result->ref);
    if (!ref) { if (result->error) IWebProviderError_Release(result->error); if (result->responses) IVectorView_WebTokenResponse_Release(result->responses); free(result); }
    return ref;
}
static HRESULT WINAPI result_iids(IWebTokenRequestResult *iface, ULONG *count, IID **out)
{
    IID *iid;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iid = CoTaskMemAlloc(sizeof(*iid)))) return E_OUTOFMEMORY;
    *iid = IID_IWebTokenRequestResult; *count = 1; *out = iid; return S_OK;
}
static HRESULT WINAPI result_name(IWebTokenRequestResult *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebTokenRequestResult";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI result_trust(IWebTokenRequestResult *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI result_data(IWebTokenRequestResult *iface, IVectorView_WebTokenResponse **out)
{ struct token_result *result = from_result(iface);
    if (!out) return E_POINTER;
    if ((*out = result->responses)) IVectorView_WebTokenResponse_AddRef(*out);
    else *out = web_auth_empty_responses();
    return S_OK;
}
static HRESULT WINAPI result_status(IWebTokenRequestResult *iface, WebTokenRequestStatus *out)
{ if (!out) return E_POINTER; *out = from_result(iface)->status; return S_OK; }
static HRESULT WINAPI result_error(IWebTokenRequestResult *iface, IWebProviderError **out)
{ if (!out) return E_POINTER;
    *out = from_result(iface)->error;
    if (*out) IWebProviderError_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI result_invalidate(IWebTokenRequestResult *iface, IAsyncAction **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IWebTokenRequestResultVtbl result_vtbl = {result_query, result_addref, result_release,
    result_iids, result_name, result_trust, result_data, result_status, result_error, result_invalidate};

HRESULT web_auth_create_provider_result(WebTokenRequestStatus status, HRESULT code, IWebTokenRequestResult **out)
{
    struct provider_error *error = NULL;
    struct token_result *result;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (status < WebTokenRequestStatus_UserCancel || status > WebTokenRequestStatus_ProviderError)
        return E_INVALIDARG;
    if (status == WebTokenRequestStatus_ProviderError)
    {
        if (!(error = calloc(1, sizeof(*error)))) return E_OUTOFMEMORY;
        error->iface.lpVtbl = &error_vtbl; error->ref = 1; error->code = code;
        if (FAILED(hr = web_auth_create_string_map(&error->properties))) { IWebProviderError_Release(&error->iface); return hr; }
    }
    if (!(result = calloc(1, sizeof(*result)))) { if (error) IWebProviderError_Release(&error->iface); return E_OUTOFMEMORY; }
    result->iface.lpVtbl = &result_vtbl; result->ref = 1; result->error = error ? &error->iface : NULL; result->status = status;
    *out = &result->iface;
    return S_OK;
}

HRESULT web_auth_create_error_result(HRESULT code, IWebTokenRequestResult **out)
{ return web_auth_create_provider_result(WebTokenRequestStatus_ProviderError, code, out); }

HRESULT web_auth_create_success_result(IWebTokenResponse *response, IWebTokenRequestResult **out)
{
    struct token_result *result;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!response) return E_INVALIDARG;
    if (!(result = calloc(1, sizeof(*result)))) return E_OUTOFMEMORY;
    result->iface.lpVtbl = &result_vtbl; result->ref = 1; result->status = WebTokenRequestStatus_Success;
    if (FAILED(hr = web_auth_single_response(response, &result->responses))) { free(result); return hr; }
    *out = &result->iface;
    return S_OK;
}
