/* Per-package roaming storage. SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Storage
#include "initguid.h"
#include "roapi.h"
#include "appmodel.h"
#include "winstring.h"
#include "windows.storage.h"
#include "wine/test.h"

START_TEST(roaming)
{
    static const WCHAR class_name[] = L"Windows.Storage.ApplicationData";
    IApplicationDataStatics *statics;
    IApplicationData *data;
    IStorageFolder *folder = NULL;
    IStorageItem *item;
    HSTRING name, path;
    const WCHAR *text;
    HRESULT hr;
    UINT32 package_length = 0;
    if (GetCurrentPackagePath(&package_length, NULL) != ERROR_INSUFFICIENT_BUFFER)
    {
        win_skip("Run from the package fixture built by tools/build-uwp-package-fixtures.py\n");
        return;
    }
    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name);
    hr = RoGetActivationFactory(name, &IID_IApplicationDataStatics, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "ApplicationData: %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = IApplicationDataStatics_get_Current(statics, &data);
    ok(hr == S_OK, "Current: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IApplicationData_get_RoamingFolder(data, NULL);
        ok(hr == E_POINTER, "NULL roaming folder: %#lx\n", hr);
        hr = IApplicationData_get_RoamingFolder(data, &folder);
        ok(hr == S_OK && folder, "Roaming folder: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IStorageFolder_QueryInterface(folder, &IID_IStorageItem, (void **)&item);
            ok(hr == S_OK, "Storage item: %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IStorageItem_get_Path(item, &path);
                ok(hr == S_OK, "Folder path: %#lx\n", hr);
                if (SUCCEEDED(hr))
                {
                    text = WindowsGetStringRawBuffer(path, NULL);
                    ok(wcsstr(text, L"\\Packages\\") && wcsstr(text, L"\\RoamingState"), "Unexpected roaming path\n");
                    ok(GetFileAttributesW(text) & FILE_ATTRIBUTE_DIRECTORY, "Folder was not created\n");
                    WindowsDeleteString(path);
                }
                IStorageItem_Release(item);
            }
            IStorageFolder_Release(folder);
        }
        IApplicationData_Release(data);
    }
    IApplicationDataStatics_Release(statics);
    RoUninitialize();
}
