/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "private.h"

struct web_account
{
    IWebAccount IWebAccount_iface;
    IWebAccount2 IWebAccount2_iface;
    LONG ref;
    IWebAccountProvider *provider;
    HSTRING id;
    IMap_HSTRING_HSTRING *properties;
    char handle[65];
    UINT64 generation, expires;
};
static struct web_account *from_account(IWebAccount *iface)
{ return CONTAINING_RECORD(iface, struct web_account, IWebAccount_iface); }
static struct web_account *from_account2(IWebAccount2 *iface)
{ return CONTAINING_RECORD(iface, struct web_account, IWebAccount2_iface); }
static HRESULT WINAPI account_query(IWebAccount *iface, REFIID iid, void **out)
{
    struct web_account *account = from_account(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IWebAccount)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IWebAccount2)) *out = &account->IWebAccount2_iface;
    else return E_NOINTERFACE;
    IWebAccount_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI account_addref(IWebAccount *iface) { return InterlockedIncrement(&from_account(iface)->ref); }
static ULONG WINAPI account_release(IWebAccount *iface)
{
    struct web_account *account = from_account(iface);
    ULONG ref = InterlockedDecrement(&account->ref);
    if (!ref)
    {
        IWebAccountProvider_Release(account->provider);
        IMap_HSTRING_HSTRING_Release(account->properties);
        WindowsDeleteString(account->id);
        SecureZeroMemory(account->handle, sizeof(account->handle));
        free(account);
    }
    return ref;
}
static HRESULT WINAPI account_iids(IWebAccount *iface, ULONG *count, IID **out)
{
    IID *iids;
    if (!count || !out) return E_POINTER;
    *count = 0; *out = NULL;
    if (!(iids = CoTaskMemAlloc(2 * sizeof(*iids)))) return E_OUTOFMEMORY;
    iids[0] = IID_IWebAccount; iids[1] = IID_IWebAccount2;
    *count = 2; *out = iids; return S_OK;
}
static HRESULT WINAPI account_name(IWebAccount *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Security.Credentials.WebAccount";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI account_trust(IWebAccount *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI account_provider(IWebAccount *iface, IWebAccountProvider **out)
{
    if (!out) return E_POINTER;
    *out = from_account(iface)->provider;
    IWebAccountProvider_AddRef(*out); return S_OK;
}
static HRESULT WINAPI account_username(IWebAccount *iface, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI account_state(IWebAccount *iface, WebAccountState *out)
{ if (!out) return E_POINTER; *out = WebAccountState_Connected; return S_OK; }
static const IWebAccountVtbl account_vtbl = {account_query, account_addref, account_release, account_iids,
    account_name, account_trust, account_provider, account_username, account_state};
static HRESULT WINAPI account2_query(IWebAccount2 *iface, REFIID iid, void **out)
{ return account_query(&from_account2(iface)->IWebAccount_iface, iid, out); }
static ULONG WINAPI account2_addref(IWebAccount2 *iface)
{ return account_addref(&from_account2(iface)->IWebAccount_iface); }
static ULONG WINAPI account2_release(IWebAccount2 *iface)
{ return account_release(&from_account2(iface)->IWebAccount_iface); }
static HRESULT WINAPI account2_iids(IWebAccount2 *iface, ULONG *count, IID **out)
{ return account_iids(&from_account2(iface)->IWebAccount_iface, count, out); }
static HRESULT WINAPI account2_name(IWebAccount2 *iface, HSTRING *out)
{ return account_name(&from_account2(iface)->IWebAccount_iface, out); }
static HRESULT WINAPI account2_trust(IWebAccount2 *iface, TrustLevel *out)
{ return account_trust(&from_account2(iface)->IWebAccount_iface, out); }
static HRESULT WINAPI account2_id(IWebAccount2 *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(from_account2(iface)->id, out); }
static HRESULT WINAPI account2_properties(IWebAccount2 *iface, IMapView_HSTRING_HSTRING **out)
{ if (!out) return E_POINTER; return IMap_HSTRING_HSTRING_GetView(from_account2(iface)->properties, out); }
static HRESULT WINAPI account2_picture(IWebAccount2 *iface, WebAccountPictureSize size,
        __FIAsyncOperation_1_Windows__CStorage__CStreams__CIRandomAccessStream **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI account2_signout(IWebAccount2 *iface, IAsyncAction **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI account2_signout_client(IWebAccount2 *iface, HSTRING client, IAsyncAction **out)
{ return account2_signout(iface, out); }
static const IWebAccount2Vtbl account2_vtbl = {account2_query, account2_addref, account2_release,
    account2_iids, account2_name, account2_trust, account2_id, account2_properties,
    account2_picture, account2_signout, account2_signout_client};

HRESULT web_auth_create_account(IWebAccountProvider *provider, HSTRING id, const char *handle,
        UINT64 generation, IWebAccount **out)
{
    struct web_account *account;
    SIZE_T i;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!web_auth_is_provider(provider) || WindowsIsStringEmpty(id) || !handle ||
        strnlen(handle, 65) != 64 || !generation) return E_INVALIDARG;
    for (i = 0; i < 64; ++i)
        if (!((handle[i] >= '0' && handle[i] <= '9') || (handle[i] >= 'a' && handle[i] <= 'f')))
            return E_INVALIDARG;
    if (!(account = calloc(1, sizeof(*account)))) return E_OUTOFMEMORY;
    account->IWebAccount_iface.lpVtbl = &account_vtbl;
    account->IWebAccount2_iface.lpVtbl = &account2_vtbl;
    account->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(id, &account->id))) { free(account); return hr; }
    if (FAILED(hr = web_auth_create_string_map(&account->properties)))
    { WindowsDeleteString(account->id); free(account); return hr; }
    account->provider = provider; IWebAccountProvider_AddRef(provider);
    memcpy(account->handle, handle, sizeof(account->handle)); account->generation = generation;
    *out = &account->IWebAccount_iface;
    return S_OK;
}
HRESULT web_auth_account_binding(IWebAccount *iface, char handle[65], UINT64 *generation)
{
    struct web_account *account;
    if (!iface || !handle || !generation) return E_POINTER;
    if (iface->lpVtbl != &account_vtbl) return E_INVALIDARG;
    account = from_account(iface);
    memcpy(handle, account->handle, sizeof(account->handle)); *generation = account->generation;
    return S_OK;
}

void web_auth_account_set_expiry(IWebAccount *iface, UINT64 expires)
{ if (iface && iface->lpVtbl == &account_vtbl) from_account(iface)->expires = expires; }
UINT64 web_auth_account_expiry(IWebAccount *iface)
{ return iface && iface->lpVtbl == &account_vtbl ? from_account(iface)->expires : 0; }
