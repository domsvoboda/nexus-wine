/* Touch capability activation regression. LGPL-2.1-or-later. */
#include <stdarg.h>
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "roapi.h"
#include "winstring.h"
#define WIDL_using_Windows_Devices_Input
#include "windows.devices.input.h"
#include "wine/test.h"

START_TEST(touchcapabilities)
{
    HSTRING name;
    IInspectable *object = NULL;
    ITouchCapabilities *touch = NULL;
    IUnknown *agile = NULL;
    HRESULT hr;
    INT32 present = -1;
    UINT32 contacts = ~0u;
    IID *iids = NULL;
    ULONG count = 0;
    static const WCHAR str[] = L"Windows.Devices.Input.TouchCapabilities";

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(SUCCEEDED(hr), "RoInitialize failed: %#lx.\n", hr);
    WindowsCreateString(str, ARRAY_SIZE(str) - 1, &name);
    hr = RoActivateInstance(name, &object);
    ok(hr == S_OK, "TouchCapabilities activation failed: %#lx.\n", hr);
    if (FAILED(hr)) goto done;
    hr = IInspectable_QueryInterface(object, &IID_ITouchCapabilities, (void **)&touch);
    ok(hr == S_OK, "Touch interface failed: %#lx.\n", hr);
    if (FAILED(hr)) goto release;
    hr = ITouchCapabilities_get_TouchPresent(touch, &present);
    ok(hr == S_OK, "TouchPresent failed: %#lx.\n", hr);
    ok(present == !!(GetSystemMetrics(SM_DIGITIZER) & (NID_INTEGRATED_TOUCH | NID_EXTERNAL_TOUCH)),
       "Unexpected touch availability %d.\n", present);
    hr = ITouchCapabilities_get_Contacts(touch, &contacts);
    ok(hr == S_OK, "Contacts failed: %#lx.\n", hr);
    ok(contacts == GetSystemMetrics(SM_MAXIMUMTOUCHES), "Unexpected contacts %u.\n", contacts);
    hr = ITouchCapabilities_get_TouchPresent(touch, NULL);
    ok(hr == E_POINTER, "Null TouchPresent returned %#lx.\n", hr);
    hr = ITouchCapabilities_get_Contacts(touch, NULL);
    ok(hr == E_POINTER, "Null Contacts returned %#lx.\n", hr);
    hr = ITouchCapabilities_QueryInterface(touch, &IID_IAgileObject, (void **)&agile);
    ok(hr == S_OK, "Agile interface failed: %#lx.\n", hr);
    if (agile) IUnknown_Release(agile);
    hr = ITouchCapabilities_GetIids(touch, &count, &iids);
    ok(hr == S_OK && count == 1, "GetIids returned %#lx, %lu.\n", hr, count);
    if (iids) { ok(IsEqualGUID(iids, &IID_ITouchCapabilities), "Wrong interface.\n"); CoTaskMemFree(iids); }
    ITouchCapabilities_Release(touch);
release:
    IInspectable_Release(object);
done:
    WindowsDeleteString(name);
    RoUninitialize();
}
