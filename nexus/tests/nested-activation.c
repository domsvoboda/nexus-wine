/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <stdio.h>

int main(void)
{
    const GUID activation = {0x35,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    const WCHAR cls[] = L"Nexus.Tests.NestedActivation";
    HSTRING name;
    IUnknown *factory = NULL;
    HRESULT hr;

    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(cls, ARRAYSIZE(cls) - 1, &name);
    hr = RoGetActivationFactory(name, &activation, (void **)&factory);
    printf("nested activation %08lx\n", hr);
    if (factory) IUnknown_Release(factory);
    WindowsDeleteString(name);
    RoUninitialize();
    return FAILED(hr);
}
