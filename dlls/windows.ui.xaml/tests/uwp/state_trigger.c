#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"
int main(void)
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.StateTriggerBase";
    IStateTriggerBaseFactory *factory; IStateTriggerBase *trigger;
    IStateTriggerBaseProtected *protected; IInspectable *inner; HSTRING name; HRESULT hr;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (FAILED(WindowsCreateString(class_name, ARRAYSIZE(class_name)-1, &name))) return 2;
    hr = RoGetActivationFactory(name, &IID_IStateTriggerBaseFactory, (void **)&factory);
    WindowsDeleteString(name); if (FAILED(hr)) return 3;
    hr = IStateTriggerBaseFactory_CreateInstance(factory, NULL, &inner, &trigger);
    if (FAILED(hr) || !inner || !trigger) return 4;
    hr = IStateTriggerBase_QueryInterface(trigger, &IID_IStateTriggerBaseProtected, (void **)&protected);
    if (FAILED(hr) || FAILED(IStateTriggerBaseProtected_SetActive(protected, TRUE)) ||
        FAILED(IStateTriggerBaseProtected_SetActive(protected, FALSE))) return 5;
    IStateTriggerBaseProtected_Release(protected); IStateTriggerBase_Release(trigger);
    IInspectable_Release(inner); IStateTriggerBaseFactory_Release(factory); RoUninitialize(); return 0;
}
