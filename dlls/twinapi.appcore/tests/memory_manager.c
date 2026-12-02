/* Windows.System.MemoryManager reports. SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_System
#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#include "windows.system.h"
#include "wine/test.h"

START_TEST(memory_manager)
{
    IMemoryManagerStatics2 *statics = NULL;
    IAppMemoryReport *app = NULL;
    IProcessMemoryReport *process = NULL;
    IUnknown *identity = NULL;
    HSTRING name;
    UINT64 usage, peak, total, limit;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(SUCCEEDED(hr), "RoInitialize: %#lx\n", hr);
    WindowsCreateString(L"Windows.System.MemoryManager", 28, &name);
    hr = RoGetActivationFactory(name, &IID_IMemoryManagerStatics2, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "MemoryManager statics2: %#lx\n", hr);
    if (FAILED(hr)) { RoUninitialize(); return; }
    hr = IMemoryManagerStatics2_GetAppMemoryReport(statics, NULL);
    ok(hr == E_POINTER, "NULL app report: %#lx\n", hr);
    hr = IMemoryManagerStatics2_GetAppMemoryReport(statics, &app);
    ok(hr == S_OK && app, "App report: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IAppMemoryReport_get_PrivateCommitUsage(app, NULL);
        ok(hr == E_POINTER, "NULL usage: %#lx\n", hr);
        hr = IAppMemoryReport_get_PrivateCommitUsage(app, &usage);
        ok(hr == S_OK && usage, "Private usage: %#lx, %I64u\n", hr, usage);
        hr = IAppMemoryReport_get_PeakPrivateCommitUsage(app, &peak);
        ok(hr == S_OK && peak >= usage, "Peak: %#lx, %I64u < %I64u\n", hr, peak, usage);
        hr = IAppMemoryReport_get_TotalCommitUsage(app, &total);
        ok(hr == S_OK && total >= usage, "Total: %#lx, %I64u\n", hr, total);
        hr = IAppMemoryReport_get_TotalCommitLimit(app, &limit);
        ok(hr == S_OK && limit, "Limit: %#lx, %I64u\n", hr, limit);
        hr = IAppMemoryReport_QueryInterface(app, &IID_IUnknown, (void **)&identity);
        ok(hr == S_OK, "Identity: %#lx\n", hr);
        if (identity) IUnknown_Release(identity);
        IAppMemoryReport_Release(app);
    }
    hr = IMemoryManagerStatics2_GetProcessMemoryReport(statics, NULL);
    ok(hr == E_POINTER, "NULL process report: %#lx\n", hr);
    hr = IMemoryManagerStatics2_GetProcessMemoryReport(statics, &process);
    ok(hr == E_NOTIMPL && !process, "Process report: %#lx\n", hr);
    IMemoryManagerStatics2_Release(statics);
    RoUninitialize();
}
