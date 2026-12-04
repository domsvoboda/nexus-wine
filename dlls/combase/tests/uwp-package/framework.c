#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    static const WCHAR name[] = L"NexusWine.Framework.Probe";
    IActivationFactory *factory = NULL;
    HSTRING classid;
    HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(WindowsCreateString(name, lstrlenW(name), &classid))) return 2;
    hr = RoGetActivationFactory(classid, &IID_IActivationFactory, (void **)&factory);
    printf("framework class activation: %#lx\n", hr);
    if (factory) IActivationFactory_Release(factory);
    WindowsDeleteString(classid);
    RoUninitialize();
    return argc > 1 ? hr != REGDB_E_CLASSNOTREG : hr != S_OK;
}
