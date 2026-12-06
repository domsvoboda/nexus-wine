#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage
#include "windows.storage.h"
#include <stdio.h>
int main(int argc, char **argv)
{
    IApplicationDataStatics *statics; IApplicationData *data; IApplicationDataContainer *container;
    IApplicationDataContainer *child, *nested;
    IPropertySet *set; IMap_HSTRING_IInspectable *map; IPropertyValueStatics *ps; IInspectable *value;
    IPropertyValue *pv; HSTRING name, key, lower; HRESULT hr; boolean replaced, found, result;
    FLOAT input[] = {1.5f, -2.0f, 3.25f}, *output; UINT32 count;
    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(L"Windows.Storage.ApplicationData", 31, &name);
    hr = RoGetActivationFactory(name, &IID_IApplicationDataStatics, (void **)&statics); WindowsDeleteString(name);
    if (FAILED(hr)) return 1;
    hr = IApplicationDataStatics_get_Current(statics, &data); IApplicationDataStatics_Release(statics);
    if (FAILED(hr)) return 2;
    hr = IApplicationData_get_LocalSettings(data, &container); IApplicationData_Release(data);
    if (FAILED(hr)) return 3;
    WindowsCreateString(L"FixtureChild", 12, &name);
    hr = IApplicationDataContainer_CreateContainer(container, name, ApplicationDataCreateDisposition_Always, &child);
    if (FAILED(hr)) return 24;
    WindowsCreateString(L"Nested", 6, &key);
    hr = IApplicationDataContainer_CreateContainer(child, key, ApplicationDataCreateDisposition_Always, &nested);
    if (FAILED(hr)) return 25;
    IApplicationDataContainer_Release(nested);
    IApplicationDataContainer_Release(child);
    hr = IApplicationDataContainer_CreateContainer(container, name, ApplicationDataCreateDisposition_Existing, &child);
    if (FAILED(hr)) return 26;
    hr = IApplicationDataContainer_CreateContainer(child, key, ApplicationDataCreateDisposition_Existing, &nested);
    if (FAILED(hr)) return 27;
    IApplicationDataContainer_Release(nested);
    IApplicationDataContainer_Release(child);
    hr = IApplicationDataContainer_DeleteContainer(container, name);
    if (FAILED(hr)) return 28;
    hr = IApplicationDataContainer_CreateContainer(container, name, ApplicationDataCreateDisposition_Existing, &child);
    if (SUCCEEDED(hr)) { IApplicationDataContainer_Release(child); return 29; }
    WindowsDeleteString(name); WindowsDeleteString(key);
    hr = IApplicationDataContainer_get_Values(container, &set); IApplicationDataContainer_Release(container);
    if (FAILED(hr)) return 4;
    hr = IPropertySet_QueryInterface(set, &IID_IMap_HSTRING_IInspectable, (void **)&map); IPropertySet_Release(set);
    if (FAILED(hr)) return 5;
    WindowsCreateString(L"Probe", 5, &key); WindowsCreateString(L"probe", 5, &lower);
    value = (IInspectable *)0xdeadbeef;
    hr = IMap_HSTRING_IInspectable_Lookup(map, lower, &value);
    if (hr != S_OK || value) return 15;
    if (argc > 1)
    {
        WindowsCreateString(L"Windows.Foundation.PropertyValue", 32, &name);
        hr = RoGetActivationFactory(name, &IID_IPropertyValueStatics, (void **)&ps); WindowsDeleteString(name);
        if (FAILED(hr)) return 6;
        hr = IPropertyValueStatics_CreateBoolean(ps, TRUE, &value);
        if (FAILED(hr)) return 7;
        hr = IMap_HSTRING_IInspectable_Insert(map, key, value, &replaced); IInspectable_Release(value);
        if (FAILED(hr)) return 8;
        WindowsDeleteString(key); WindowsCreateString(L"Vector", 6, &key);
        hr = IPropertyValueStatics_CreateSingleArray(ps, 3, input, &value); IPropertyValueStatics_Release(ps);
        if (FAILED(hr)) return 18;
        hr = IMap_HSTRING_IInspectable_Insert(map, key, value, &replaced); IInspectable_Release(value);
        if (FAILED(hr)) return 19;
    }
    else
    {
        hr = IMap_HSTRING_IInspectable_HasKey(map, key, &found); if (FAILED(hr) || !found) return 9;
        hr = IMap_HSTRING_IInspectable_HasKey(map, lower, &found); if (FAILED(hr) || found) return 10;
        hr = IMap_HSTRING_IInspectable_Lookup(map, key, &value); if (FAILED(hr)) return 11;
        hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&pv); IInspectable_Release(value); if (FAILED(hr)) return 12;
        hr = IPropertyValue_GetBoolean(pv, &result); IPropertyValue_Release(pv); if (FAILED(hr) || !result) return 13;
        hr = IMap_HSTRING_IInspectable_Remove(map, key); if (FAILED(hr)) return 14;
        hr = IMap_HSTRING_IInspectable_HasKey(map, key, &found); if (FAILED(hr) || found) return 16;
        value = (IInspectable *)0xdeadbeef;
        hr = IMap_HSTRING_IInspectable_Lookup(map, key, &value);
        if (hr != S_OK || value) return 17;
        WindowsDeleteString(key); WindowsCreateString(L"Vector", 6, &key);
        hr = IMap_HSTRING_IInspectable_Lookup(map, key, &value); if (FAILED(hr) || !value) return 20;
        hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&pv); IInspectable_Release(value); if (FAILED(hr)) return 21;
        hr = IPropertyValue_GetSingleArray(pv, &count, &output); IPropertyValue_Release(pv);
        if (FAILED(hr) || count != 3 || output[0] != input[0] || output[1] != input[1] || output[2] != input[2]) return 22;
        CoTaskMemFree(output);
        hr = IMap_HSTRING_IInspectable_Remove(map, key); if (FAILED(hr)) return 23;
    }
    WindowsDeleteString(key); WindowsDeleteString(lower); IMap_HSTRING_IInspectable_Release(map); RoUninitialize();
    puts("settings fixture passed"); return 0;
}
