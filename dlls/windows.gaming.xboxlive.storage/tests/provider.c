/* Legacy save-provider activation and validation. */
#define COBJMACROS
#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#define WIDL_using_Windows_Gaming_XboxLive_Storage
#include "windows.gaming.xboxlive.storage.h"
#include "wine/test.h"

START_TEST(provider)
{
    IGameSaveProviderStatics *statics;
    IActivationFactory *activation;
    IInspectable *instance = (void *)0xdeadbeef;
    IUnknown *identity1, *identity2;
    HSTRING name;
    HRESULT hr;
    static const WCHAR class_name[] = L"Windows.Gaming.XboxLive.Storage.GameSaveProvider";
    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(class_name, ARRAY_SIZE(class_name)-1, &name);
    hr = RoGetActivationFactory(name, &IID_IGameSaveProviderStatics, (void **)&statics);
    ok(hr == S_OK, "Save provider activation failed %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IGameSaveProviderStatics_QueryInterface(statics, &IID_IActivationFactory, (void **)&activation);
        ok(hr == S_OK, "Missing activation interface %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            IActivationFactory_QueryInterface(activation, &IID_IUnknown, (void **)&identity1);
            IGameSaveProviderStatics_QueryInterface(statics, &IID_IUnknown, (void **)&identity2);
            ok(identity1 == identity2, "Factory COM identity differs.\n");
            IUnknown_Release(identity1); IUnknown_Release(identity2);
            hr = IActivationFactory_ActivateInstance(activation, &instance);
            ok(FAILED(hr) && !instance, "Provider must be acquired for a user, hr %#lx.\n", hr);
            IActivationFactory_Release(activation);
        }
        hr = IGameSaveProviderStatics_GetForUserAsync(statics, NULL, NULL, NULL);
        ok(hr == E_POINTER, "NULL operation output returned %#lx.\n", hr);
        IGameSaveProviderStatics_Release(statics);
    }
    WindowsDeleteString(name); RoUninitialize();
}
