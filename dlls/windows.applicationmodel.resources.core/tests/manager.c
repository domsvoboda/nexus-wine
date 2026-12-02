/* ResourceManager reads through the prepared package's PRI resolver.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Wine_Resources
#include "initguid.h"
#include "roapi.h"
#include "appmodel.h"
#include "winstring.h"
#include "windows.foundation.h"
#include "../resources_private.h"
#include "wine/test.h"
START_TEST(manager)
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Resources.Core.ResourceManager";
    IResourceManagerStatics *statics = NULL;
    IResourceManager *manager = NULL;
    IResourceMap *map = NULL, *subtree = NULL;
    IResourceCandidate *candidate = NULL;
    HSTRING name, key, value;
    HRESULT hr;
    UINT32 package_length = 0;
    if (GetCurrentPackagePath(&package_length, NULL) != ERROR_INSUFFICIENT_BUFFER)
    {
        win_skip("Run from the package fixture built by tools/build-uwp-package-fixtures.py\n");
        return;
    }
    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name);
    hr = RoGetActivationFactory(name, &IID_IResourceManagerStatics, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "ResourceManager activation: %#lx\n", hr);
    if (FAILED(hr)) goto done;
    hr = IResourceManagerStatics_get_Current(statics, &manager);
    ok(hr == S_OK, "Current: %#lx\n", hr);
    if (FAILED(hr)) goto done;
    hr = IResourceManager_get_MainResourceMap(manager, &map);
    ok(hr == S_OK, "Main map: %#lx\n", hr);
    if (FAILED(hr)) goto done;
    WindowsCreateString(L"Resources/Greeting", 18, &key);
    hr = IResourceMap_GetValue(map, key, &candidate);
    WindowsDeleteString(key);
    ok(hr == S_OK, "PRI lookup: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IResourceCandidate_get_ValueAsString(candidate, &value);
        ok(hr == S_OK, "ValueAsString: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            ok(!wcscmp(WindowsGetStringRawBuffer(value, NULL), L"Application fallback"), "Wrong resource value\n");
            WindowsDeleteString(value);
        }
        IResourceCandidate_Release(candidate);
    }
    WindowsCreateString(L"Resources", 9, &key);
    hr = IResourceMap_GetSubtree(map, key, &subtree);
    WindowsDeleteString(key);
    ok(hr == S_OK && subtree, "Resource subtree: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        WindowsCreateString(L"Greeting", 8, &key);
        hr = IResourceMap_GetValue(subtree, key, &candidate);
        WindowsDeleteString(key);
        ok(hr == S_OK, "Subtree lookup: %#lx\n", hr);
        if (SUCCEEDED(hr)) IResourceCandidate_Release(candidate);
        IResourceMap_Release(subtree);
    }
    WindowsCreateString(L"Absent", 6, &key);
    subtree = (void *)0xdeadbeef;
    hr = IResourceMap_GetSubtree(map, key, &subtree);
    ok(FAILED(hr) && !subtree, "Missing subtree: %#lx\n", hr);
    WindowsDeleteString(key);
    WindowsCreateString(L"Resources/Absent", 16, &key);
    candidate = (void *)0xdeadbeef;
    hr = IResourceMap_GetValue(map, key, &candidate);
    ok(FAILED(hr) && !candidate, "Missing resource: %#lx\n", hr);
    WindowsDeleteString(key);
done:
    if (map) IResourceMap_Release(map);
    if (manager) IResourceManager_Release(manager);
    if (statics) IResourceManagerStatics_Release(statics);
    RoUninitialize();
}
