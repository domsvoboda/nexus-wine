#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
#include <stdio.h>
int main(void)
{
    static const WCHAR name[] = L"NexusWine.PackageActivation.Probe";
    IActivationFactory *factory = NULL;
    HSTRING classid;
    HRESULT hr;
    if (FAILED(hr = RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(hr = WindowsCreateString(name, lstrlenW(name), &classid))) return 2;
    hr = RoGetActivationFactory(classid, &IID_IActivationFactory, (void **)&factory);
    printf("package class activation: %#lx\n", hr);
    if (factory) IActivationFactory_Release(factory);
    WindowsDeleteString(classid);
    if (hr != S_OK) return 3;
    if (FAILED(WindowsCreateString(L"NexusWine.PackageActivation.Missing", 35, &classid))) return 4;
    factory = NULL;
    hr = RoGetActivationFactory(classid, &IID_IActivationFactory, (void **)&factory);
    printf("undeclared class: %#lx\n", hr);
    if (factory) IActivationFactory_Release(factory);
    WindowsDeleteString(classid);
    RoUninitialize();
    return hr != REGDB_E_CLASSNOTREG;
}
