/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG provider_refs = 1;
static ULONG WINAPI provider_addref(IWebAccountProvider *iface) { return InterlockedIncrement(&provider_refs); }
static ULONG WINAPI provider_release(IWebAccountProvider *iface) { return InterlockedDecrement(&provider_refs); }
static const IWebAccountProviderVtbl provider_vtbl = {.AddRef = provider_addref, .Release = provider_release};
static IWebAccountProvider provider = {&provider_vtbl};
BOOL web_auth_is_provider(IWebAccountProvider *value) { return value == &provider; }

int main(void)
{
    IWebAccount *account, *identity;
    IWebAccount2 *account2;
    IWebAccountProvider *actual_provider;
    IMapView_HSTRING_HSTRING *properties;
    HSTRING id, actual_id;
    WebAccountState state;
    char handle[65], copy[65];
    UINT64 generation;
    INT32 order;
    UINT32 size;
    memset(handle, 'b', 64); handle[64] = 0;
    if (FAILED(WindowsCreateString(L"synthetic-account-id", 20, &id))) return 1;
    if (FAILED(web_auth_create_account(&provider, id, handle, 7, &account))) return 2;
    if (provider_refs != 2) return 3;
    if (FAILED(IWebAccount_QueryInterface(account, &IID_IWebAccount2, (void **)&account2))) return 4;
    if (FAILED(IWebAccount2_QueryInterface(account2, &IID_IUnknown, (void **)&identity)) || identity != account) return 5;
    IWebAccount_Release(identity);
    if (FAILED(IWebAccount2_get_Id(account2, &actual_id)) ||
        FAILED(WindowsCompareStringOrdinal(id, actual_id, &order)) || order) return 6;
    WindowsDeleteString(actual_id);
    if (FAILED(IWebAccount_get_WebAccountProvider(account, &actual_provider)) || actual_provider != &provider) return 7;
    IWebAccountProvider_Release(actual_provider);
    if (FAILED(IWebAccount_get_State(account, &state)) || state != WebAccountState_Connected) return 8;
    if (FAILED(IWebAccount2_get_Properties(account2, &properties)) ||
        FAILED(IMapView_HSTRING_HSTRING_get_Size(properties, &size)) || size) return 9;
    IMapView_HSTRING_HSTRING_Release(properties);
    if (FAILED(web_auth_account_binding(account, copy, &generation)) || generation != 7 || memcmp(handle, copy, 65)) return 10;
    IWebAccount2_Release(account2); IWebAccount_Release(account);
    if (provider_refs != 1) return 11;
    handle[0] = 'z';
    if (web_auth_create_account(&provider, id, handle, 7, &account) != E_INVALIDARG) return 12;
    WindowsDeleteString(id);
    return 0;
}
