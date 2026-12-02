/* Local hostname activation regression. LGPL-2.1-or-later. */
#include <stdarg.h>
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Networking
#define WIDL_using_Windows_Networking_Connectivity
#include "windows.foundation.h"
#include "windows.networking.h"
#include "windows.networking.connectivity.h"
#include "wine/test.h"

START_TEST(hostnames)
{
    INetworkInformationStatics *statics = NULL;
    IVectorView_HostName *view = NULL;
    IIterable_HostName *iterable = NULL;
    IIterator_HostName *iter = NULL;
    IHostName *host = NULL, *other = NULL;
    HSTRING cls, name;
    HRESULT hr;
    UINT32 size = 0, index = ~0u, actual = ~0u;
    boolean found = FALSE;
    HostNameType type;
    static const WCHAR str[] = L"Windows.Networking.Connectivity.NetworkInformation";

    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(str, ARRAY_SIZE(str)-1, &cls);
    hr = RoGetActivationFactory(cls, &IID_INetworkInformationStatics, (void **)&statics);
    ok(hr == S_OK, "Activation failed: %#lx.\n", hr);
    if (FAILED(hr)) goto done;
    hr = INetworkInformationStatics_GetHostNames(statics, NULL);
    ok(hr == E_POINTER, "Null result returned %#lx.\n", hr);
    hr = INetworkInformationStatics_GetHostNames(statics, &view);
    ok(hr == S_OK, "GetHostNames failed: %#lx.\n", hr);
    if (FAILED(hr)) goto release_statics;
    hr = IVectorView_HostName_get_Size(view, &size);
    ok(hr == S_OK && size, "No host names: %#lx, %u.\n", hr, size);
    hr = IVectorView_HostName_GetAt(view, 0, &host);
    ok(hr == S_OK, "GetAt failed: %#lx.\n", hr);
    if (FAILED(hr)) goto release_view;
    hr = IHostName_get_RawName(host, &name);
    ok(hr == S_OK, "RawName failed: %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        ok(WindowsGetStringLen(name) != 0, "Empty host name.\n");
        WindowsDeleteString(name);
    }
    hr = IHostName_get_Type(host, &type);
    ok(hr == S_OK && type >= HostNameType_DomainName && type <= HostNameType_Bluetooth, "Unexpected type: %#lx, %d.\n", hr, type);
    hr = IVectorView_HostName_IndexOf(view,host,&index,&found);
    ok(hr == S_OK && found && index == 0, "IndexOf failed: %#lx.\n", hr);
    hr = IVectorView_HostName_GetAt(view,size,&other);
    ok(hr == E_BOUNDS && !other, "Out-of-range GetAt returned %#lx.\n", hr);
    hr = IVectorView_HostName_QueryInterface(view,&IID_IIterable_HostName,(void **)&iterable);
    ok(hr == S_OK, "Iterable query failed: %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IIterable_HostName_First(iterable,&iter);
        ok(hr == S_OK, "First failed: %#lx.\n", hr);
        IIterable_HostName_Release(iterable);
        if (SUCCEEDED(hr))
        {
            IVectorView_HostName_Release(view); view = NULL;
            hr = IIterator_HostName_get_Current(iter,&other);
            ok(hr == S_OK && other == host, "Iterator lost snapshot: %#lx.\n", hr);
            if (other) IHostName_Release(other);
            hr = IIterator_HostName_GetMany(iter,1,&other,&actual);
            ok(hr == S_OK && actual == 1, "GetMany failed: %#lx, %u.\n", hr, actual);
            if (actual == 1) IHostName_Release(other);
            hr = IIterator_HostName_get_HasCurrent(iter,&found);
            ok(hr == S_OK && found == (size > 1), "Unexpected iterator state for %u entries.\n", size);
            IIterator_HostName_Release(iter);
        }
    }
    IHostName_Release(host);
release_view:
    if (view) IVectorView_HostName_Release(view);
release_statics:
    INetworkInformationStatics_Release(statics);
done:
    WindowsDeleteString(cls);
    RoUninitialize();
}
