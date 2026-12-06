/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"

static HSTRING hs(const WCHAR *text) { HSTRING result = NULL; WindowsCreateString(text, lstrlenW(text), &result); return result; }
static HRESULT parse(HSTRING package, HSTRING client, const char *json, struct web_auth_package_context *out)
{ return web_auth_parse_context(package, client, json, strlen(json), out); }
int main(void)
{
    static const char with_client[] = "{\"TitleId\":123456,\"ClientId\":\"0123456789ABCDEF\"}";
    static const char no_client[] = "{\"TitleId\":123456}";
    struct web_auth_package_context context;
    HSTRING package = hs(L"Fixture.Package_abcd1234"), client = hs(L"0123456789ABCDEF"), other = hs(L"FEDCBA9876543210");
    int ret = 0;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(parse(package, NULL, with_client, &context)) || context.title_id != 123456 ||
        strcmp(context.package_family, "Fixture.Package_abcd1234") || strcmp(context.client_id, "0123456789ABCDEF")) ret = 2;
    if (FAILED(parse(package, client, no_client, &context)) || context.title_id != 123456) ret = 3;
    if (parse(package, NULL, no_client, &context) != S_FALSE || context.title_id != 123456 || *context.client_id) ret = 4;
    if (parse(package, other, with_client, &context) != E_INVALIDARG || context.title_id) ret = 5;
    if (parse(package, client, "{\"TitleId\":1.5}", &context) != E_INVALIDARG || context.title_id) ret = 6;
    if (parse(package, client, "{\"TitleId\":4294967296}", &context) != E_INVALIDARG || context.title_id) ret = 7;
    if (FAILED(parse(package, client, "{\"TitleId\":\"0x12ab\"}", &context)) || context.title_id != 0x12ab) ret = 8;
    if (parse(package, client, "{\"TitleId\":\"-1\"}", &context) != E_INVALIDARG) ret = 9;
    if (FAILED(parse(package, client, "\xef\xbb\xbf{\r\n\"TitleId\" : 123456,\r\n\"PrimaryServiceConfigId\" : \"00000000-0000-0000-0000-000000000001\"\r\n}\r\n", &context)) || context.title_id != 123456) ret = 12;
    if (SUCCEEDED(parse(package, client, "\xef\xbb\xbf{", &context)) || context.title_id) ret = 13;
#ifdef TEST_PACKAGE
    if (FAILED(web_auth_package_context(NULL, &context)) || context.title_id != 123456 ||
        strcmp(context.client_id, "0123456789ABCDEF") ||
        strncmp(context.package_family, "NexusWine.WebAuthFixture_", strlen("NexusWine.WebAuthFixture_"))) ret = 10;
    if (web_auth_package_context(other, &context) != E_INVALIDARG || context.title_id) ret = 11;
#endif
    WindowsDeleteString(package); WindowsDeleteString(client); WindowsDeleteString(other);
    RoUninitialize();
    return ret;
}
