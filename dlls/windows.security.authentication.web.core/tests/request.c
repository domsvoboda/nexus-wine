/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static LONG provider_refs = 1;
static HRESULT WINAPI provider_query(IWebAccountProvider *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IWebAccountProvider)) return E_NOINTERFACE;
    *out = iface;
    InterlockedIncrement(&provider_refs);
    return S_OK;
}
static ULONG WINAPI provider_addref(IWebAccountProvider *iface) { return InterlockedIncrement(&provider_refs); }
static ULONG WINAPI provider_release(IWebAccountProvider *iface) { return InterlockedDecrement(&provider_refs); }
static HRESULT WINAPI provider_iids(IWebAccountProvider *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI provider_name(IWebAccountProvider *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI provider_trust(IWebAccountProvider *iface, TrustLevel *level) { return E_NOTIMPL; }
static HRESULT WINAPI provider_string(IWebAccountProvider *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI provider_uri(IWebAccountProvider *iface, IUriRuntimeClass **out) { return E_NOTIMPL; }
static const IWebAccountProviderVtbl provider_vtbl = {provider_query, provider_addref, provider_release,
    provider_iids, provider_name, provider_trust, provider_string, provider_string, provider_uri};
static IWebAccountProvider provider = {&provider_vtbl};

int main(void)
{
    IWebTokenRequest *request = NULL;
    IWebAccountProvider *returned;
    IMap_HSTRING_HSTRING *map;
    HSTRING key = NULL, value = NULL, got = NULL;
    boolean replaced;
#ifndef TEST_ACTIVATION
    struct web_auth_snapshot snapshot;
#endif
    int ret = 0;
#ifdef TEST_ACTIVATION
    IActivationFactory *activation;
    IWebTokenRequestFactory *factory;
    HSTRING class_name;
    static const WCHAR name[] = L"Windows.Security.Authentication.Web.Core.WebTokenRequest";
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 20;
    if (FAILED(WindowsCreateString(name, ARRAY_SIZE(name) - 1, &class_name))) return 21;
    if (FAILED(RoGetActivationFactory(class_name, &IID_IActivationFactory, (void **)&activation))) return 22;
    WindowsDeleteString(class_name);
    if (FAILED(IActivationFactory_QueryInterface(activation, &IID_IWebTokenRequestFactory, (void **)&factory))) return 23;
    IActivationFactory_Release(activation);
    if (FAILED(IWebTokenRequestFactory_CreateWithProvider(factory, &provider, &request))) return 24;
    IWebTokenRequestFactory_Release(factory);
#else
    if (FAILED(web_auth_create_request(&provider, NULL, NULL, WebTokenRequestPromptType_Default, &request))) return 1;
#endif
    if (provider_refs != 2) ret = 2;
    if (FAILED(IWebTokenRequest_get_WebAccountProvider(request, &returned)) || returned != &provider) ret = 3;
    else IWebAccountProvider_Release(returned);
    if (FAILED(IWebTokenRequest_get_Properties(request, &map))) ret = 4;
    else
    {
        WindowsCreateString(L"Target", 6, &key);
        WindowsCreateString(L"value", 5, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced)) || replaced ||
            FAILED(IMap_HSTRING_HSTRING_Lookup(map, key, &got))) ret = 5;
        else
        {
            INT32 order;
            if (FAILED(WindowsCompareStringOrdinal(got, value, &order)) || order) ret = 6;
        }
        WindowsDeleteString(key); WindowsDeleteString(value); WindowsDeleteString(got);
#ifndef TEST_ACTIVATION
        WindowsCreateString(L"RequestBody", 11, &key);
        WindowsCreateString(L"AP+AAA==", 8, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 8;
        WindowsDeleteString(key); WindowsDeleteString(value);
        if (FAILED(web_auth_snapshot_request(request, &snapshot))) ret = 9;
        else
        {
            static const BYTE expected[] = {0, 0xff, 0x80, 0};
            if (snapshot.body_size != sizeof(expected) || memcmp(snapshot.body, expected, sizeof(expected))) ret = 10;
            web_auth_snapshot_clear(&snapshot);
        }
        WindowsCreateString(L"ForceRefresh", 12, &key);
        WindowsCreateString(L"true", 4, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 13;
        WindowsDeleteString(key); WindowsDeleteString(value);
        WindowsCreateString(L"SwitchAccount", 13, &key);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, NULL, &replaced))) ret = 14;
        WindowsDeleteString(key);
        if (FAILED(web_auth_snapshot_request(request, &snapshot))) ret = 15;
        else { if (!snapshot.force_refresh || !snapshot.switch_account) ret = 16; web_auth_snapshot_clear(&snapshot); }
        WindowsCreateString(L"PackageFamilyName", 17, &key);
        WindowsCreateString(L"Fixture.Package_123", 19, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 17;
        WindowsDeleteString(key); WindowsDeleteString(value);
        WindowsCreateString(L"TitleUpsellFeatures", 19, &key);
        WindowsCreateString(L"multiplayer,party", 17, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 18;
        WindowsDeleteString(key); WindowsDeleteString(value);
        if (FAILED(web_auth_snapshot_request(request, &snapshot))) ret = 19;
        else
        {
            if (web_auth_snapshot_validate_package(&snapshot, "Fixture.Package_123") != S_OK) ret = 20;
            if (web_auth_snapshot_validate_package(&snapshot, "fixture.package_123") != S_OK) ret = 21;
            if (web_auth_snapshot_validate_package(&snapshot, "Other.Package_123") != E_ACCESSDENIED) ret = 22;
            web_auth_snapshot_clear(&snapshot);
        }
        WindowsCreateString(L"UnknownProperty", 15, &key);
        WindowsCreateString(L"value", 5, &value);
        if (FAILED(IMap_HSTRING_HSTRING_Insert(map, key, value, &replaced))) ret = 11;
        if (web_auth_snapshot_request(request, &snapshot) != HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)) ret = 12;
        WindowsDeleteString(key); WindowsDeleteString(value);
#endif
        IMap_HSTRING_HSTRING_Release(map);
    }
    IWebTokenRequest_Release(request);
    if (provider_refs != 1) ret = 7;
#ifdef TEST_ACTIVATION
    RoUninitialize();
#endif
    return ret;
}
