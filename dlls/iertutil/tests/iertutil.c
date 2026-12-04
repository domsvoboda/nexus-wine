/*
 * Copyright 2024 Zhiyi Zhang for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */
#define COBJMACROS
#include <stdarg.h>
#include "initguid.h"
#include "roapi.h"
#include "winbase.h"
#include "winstring.h"
#include "wine/debug.h"
#include "wine/test.h"

#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"

static void test_IUriRuntimeClassFactory(void)
{
    static const WCHAR *class_name = L"Windows.Foundation.Uri";
    IAgileObject *agile_object = NULL, *tmp_agile_object = NULL;
    IInspectable *inspectable = NULL, *tmp_inspectable = NULL;
    IUriRuntimeClassFactory *uri_factory = NULL;
    IActivationFactory *factory = NULL;
    IUriRuntimeClass *uri_class = NULL;
    HSTRING str, uri;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory failed, hr %#lx.\n", hr);
    WindowsDeleteString(str);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        RoUninitialize();
        return;
    }

    hr = IActivationFactory_QueryInterface(factory, &IID_IInspectable, (void **)&inspectable);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IAgileObject, (void **)&agile_object);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IActivationFactory_QueryInterface(factory, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_QueryInterface(uri_factory, &IID_IInspectable, (void **)&tmp_inspectable);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(tmp_inspectable == inspectable, "QueryInterface IID_IInspectable returned %p, expected %p.\n",
       tmp_inspectable, inspectable);
    IInspectable_Release(tmp_inspectable);
    IInspectable_Release(inspectable);

    hr = IUriRuntimeClassFactory_QueryInterface(uri_factory, &IID_IAgileObject, (void **)&tmp_agile_object);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(tmp_agile_object == agile_object, "QueryInterface IID_IAgileObject returned %p, expected %p.\n",
       tmp_agile_object, agile_object);
    IAgileObject_Release(tmp_agile_object);
    IAgileObject_Release(agile_object);

    /* Test IUriRuntimeClassFactory_CreateUri() */
    hr = WindowsCreateString(L"https://www.winehq.org", wcslen(L"https://www.winehq.org"), &uri);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, NULL, &uri_class);
    ok(hr == E_POINTER, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, uri, &uri_class);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    IUriRuntimeClass_Release(uri_class);

    WindowsDeleteString(uri);

    IUriRuntimeClassFactory_Release(uri_factory);
    IActivationFactory_Release(factory);
    RoUninitialize();
}


static void check_uri_parts(IUriRuntimeClass *uri, const WCHAR *fragment, const WCHAR *path, const WCHAR *query)
{
    HSTRING value;
    const WCHAR *raw;
    HRESULT hr;
#define CHECK_PART(name, expected) do { \
    value = (HSTRING)0xdeadbeef; \
    hr = IUriRuntimeClass_get_##name(uri, &value); \
    ok(hr == S_OK, #name " returned %#lx\n", hr); \
    if (SUCCEEDED(hr)) { \
        raw = WindowsGetStringRawBuffer(value, NULL); \
        ok(!lstrcmpW(raw, expected), #name " value %s\n", debugstr_w(raw)); \
        WindowsDeleteString(value); \
    } \
} while (0)
    CHECK_PART(Fragment, fragment);
    CHECK_PART(Path, path);
    CHECK_PART(Query, query);
    CHECK_PART(SchemeName, L"https");
    CHECK_PART(Host, L"www.winehq.org");
#undef CHECK_PART
    hr = IUriRuntimeClass_get_Fragment(uri, NULL);
    ok(hr == E_POINTER, "Fragment null output returned %#lx\n", hr);
}

static void test_IUriRuntimeClass(void)
{
    static const WCHAR *class_name = L"Windows.Foundation.Uri";
    IActivationFactory *activation_factory = NULL;
    IUriRuntimeClassFactory *uri_factory = NULL;
    IUriRuntimeClass *uri_class = NULL;
    IInspectable *inspectable = NULL;
    IPropertyValue *value;
    HSTRING str, uri;
    HRESULT hr;
    INT32 res;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(class_name, wcslen(class_name), &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = RoGetActivationFactory(str, &IID_IActivationFactory, (void **)&activation_factory);
    ok(hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "RoGetActivationFactory failed, hr %#lx.\n", hr);
    WindowsDeleteString(str);
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip("%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w(class_name));
        RoUninitialize();
        return;
    }

    hr = IActivationFactory_QueryInterface(activation_factory, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = WindowsCreateString(L"https://www.winehq.org/", wcslen(L"https://www.winehq.org/"), &uri);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, uri, &uri_class);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);

    hr = IUriRuntimeClass_QueryInterface(uri_class, &IID_IInspectable, (void **)&inspectable);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(uri_class == (void *)inspectable, "QueryInterface IID_IInspectable returned %p, expected %p.\n",
       inspectable, uri_factory);
    IInspectable_Release(inspectable);

    hr = IUriRuntimeClass_QueryInterface(uri_class, &IID_IPropertyValue, (void **)&value);
    ok(hr == E_NOINTERFACE, "Got unexpected hr %#lx.\n", hr);

    /* Test IUriRuntimeClass_get_RawUri() */
    hr = IUriRuntimeClass_get_RawUri(uri_class, &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(str != uri, "Expected a different pointer.\n");
    hr = WindowsCompareStringOrdinal(uri, str, &res);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(res == 0, "Expected %s, got %s.\n", debugstr_hstring(uri), debugstr_hstring(str));
    WindowsDeleteString(str);

    /* Test IUriRuntimeClass_get_AbsoluteUri() */
    hr = IUriRuntimeClass_get_AbsoluteUri(uri_class, &str);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(str != uri, "Expected a different pointer.\n");
    hr = WindowsCompareStringOrdinal(uri, str, &res);
    ok(hr == S_OK, "Got unexpected hr %#lx.\n", hr);
    ok(res == 0, "Expected %s, got %s.\n", debugstr_hstring(uri), debugstr_hstring(str));
    WindowsDeleteString(str);

    /* The profile-image URL path used after sign-in must allow absent components. */
    check_uri_parts(uri_class, L"", L"/", L"");
    IUriRuntimeClass_Release(uri_class);
    WindowsDeleteString(uri);
    WindowsCreateString(L"https://www.winehq.org/image?format=png&w=64#avatar", wcslen(L"https://www.winehq.org/image?format=png&w=64#avatar"), &uri);
    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, uri, &uri_class);
    ok(hr == S_OK, "Create profile-image URI: %#lx\n", hr);
    if (SUCCEEDED(hr)) check_uri_parts(uri_class, L"#avatar", L"/image", L"?format=png&w=64");

    WindowsDeleteString(uri);
    IUriRuntimeClass_Release(uri_class);
    IUriRuntimeClassFactory_Release(uri_factory);
    IActivationFactory_Release(activation_factory);
    RoUninitialize();
}


START_TEST(iertutil)
{
    test_IUriRuntimeClassFactory();
    test_IUriRuntimeClass();
}
