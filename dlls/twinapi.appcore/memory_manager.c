/* Windows.System.MemoryManager process memory estimates. */
#define WIDL_using_Windows_System
#include "private.h"
#include "psapi.h"
#include "windows.system.h"

static const GUID memory_statics_iid = {0x5c6c279c,0xd7ca,0x4779,{0x91,0x88,0x40,0x57,0x21,0x9c,0xe6,0x4c}};
struct memory_statics;
struct memory_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *usage)(struct memory_statics *, UINT64 *); HRESULT (WINAPI *limit)(struct memory_statics *, UINT64 *); HRESULT (WINAPI *level)(struct memory_statics *, INT32 *); HRESULT (WINAPI *add1)(struct memory_statics *, IUnknown *, EventRegistrationToken *); HRESULT (WINAPI *remove1)(struct memory_statics *, EventRegistrationToken); HRESULT (WINAPI *add2)(struct memory_statics *, IUnknown *, EventRegistrationToken *); HRESULT (WINAPI *remove2)(struct memory_statics *, EventRegistrationToken); HRESULT (WINAPI *add3)(struct memory_statics *, IUnknown *, EventRegistrationToken *); HRESULT (WINAPI *remove3)(struct memory_statics *, EventRegistrationToken); };
struct memory_statics { const struct memory_vtbl *lpVtbl; };
struct memory_factory { IActivationFactory activation; struct memory_statics statics; IMemoryManagerStatics2 statics2; };
static struct memory_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory.activation; else if (IsEqualGUID(iid, &memory_statics_iid)) *out = &factory.statics; else if (IsEqualGUID(iid, &IID_IMemoryManagerStatics2)) *out = &factory.statics2; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.System.MemoryManager"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IInspectable *iface, REFIID iid, void **out) { return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IInspectable *iface) { return 2; }
static HRESULT WINAPI statics_iids(IInspectable *iface, ULONG *count, IID **out) { return factory_iids(&factory.activation, count, out); }
static HRESULT WINAPI statics_name(IInspectable *iface, HSTRING *out) { return factory_name(&factory.activation, out); }
static HRESULT WINAPI statics_trust(IInspectable *iface, TrustLevel *out) { return factory_trust(&factory.activation, out); }
static HRESULT WINAPI memory_usage(struct memory_statics *iface, UINT64 *out)
{
    PROCESS_MEMORY_COUNTERS info; if (!out) return E_POINTER;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&info, sizeof(info))) return HRESULT_FROM_WIN32(GetLastError());
    *out = info.PagefileUsage; return S_OK;
}
static HRESULT WINAPI memory_limit(struct memory_statics *iface, UINT64 *out)
{
    MEMORYSTATUSEX info = { .dwLength = sizeof(info) }; if (!out) return E_POINTER;
    if (!GlobalMemoryStatusEx(&info)) return HRESULT_FROM_WIN32(GetLastError());
    *out = info.ullTotalPhys; return S_OK;
}
static HRESULT WINAPI memory_level(struct memory_statics *iface, INT32 *out)
{ UINT64 usage = 0, limit = 0; HRESULT hr; if (!out) return E_POINTER; if (FAILED(hr = memory_usage(iface, &usage)) || FAILED(hr = memory_limit(iface, &limit))) return hr; *out = !limit ? 0 : usage >= limit * 9 / 10 ? 3 : usage >= limit * 8 / 10 ? 2 : usage >= limit * 6 / 10 ? 1 : 0; return S_OK; }
static HRESULT WINAPI memory_add(struct memory_statics *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI memory_remove(struct memory_statics *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const struct memory_vtbl statics_vtbl = {{statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust}, memory_usage, memory_limit, memory_level, memory_add, memory_remove, memory_add, memory_remove, memory_add, memory_remove};
/* Reports are immutable snapshots, scoped to this process until Wine gains
 * package-wide memory accounting. Do not return mutable singleton reports. */
struct app_memory_report
{
    IAppMemoryReport IAppMemoryReport_iface;
    LONG ref;
    UINT64 usage, peak, limit;
};

static struct app_memory_report *impl_from_report(IAppMemoryReport *iface)
{
    return CONTAINING_RECORD(iface, struct app_memory_report, IAppMemoryReport_iface);
}

static HRESULT WINAPI report_QueryInterface(IAppMemoryReport *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable)
        && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IAppMemoryReport))
        return E_NOINTERFACE;
    *out = iface;
    IAppMemoryReport_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI report_AddRef(IAppMemoryReport *iface)
{
    return InterlockedIncrement(&impl_from_report(iface)->ref);
}

static ULONG WINAPI report_Release(IAppMemoryReport *iface)
{
    struct app_memory_report *report = impl_from_report(iface);
    ULONG ref = InterlockedDecrement(&report->ref);
    if (!ref) free(report);
    return ref;
}

static HRESULT WINAPI report_GetIids(IAppMemoryReport *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out) return E_OUTOFMEMORY;
    **out = IID_IAppMemoryReport;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI report_GetRuntimeClassName(IAppMemoryReport *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.System.AppMemoryReport";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}

static HRESULT WINAPI report_GetTrustLevel(IAppMemoryReport *iface, TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI report_get_PrivateCommitUsage(IAppMemoryReport *iface, UINT64 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_report(iface)->usage;
    return S_OK;
}

static HRESULT WINAPI report_get_PeakPrivateCommitUsage(IAppMemoryReport *iface, UINT64 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_report(iface)->peak;
    return S_OK;
}

static HRESULT WINAPI report_get_TotalCommitLimit(IAppMemoryReport *iface, UINT64 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_report(iface)->limit;
    return S_OK;
}

static const IAppMemoryReportVtbl report_vtbl =
{
    report_QueryInterface, report_AddRef, report_Release, report_GetIids,
    report_GetRuntimeClassName, report_GetTrustLevel,
    report_get_PrivateCommitUsage, report_get_PeakPrivateCommitUsage,
    report_get_PrivateCommitUsage, report_get_TotalCommitLimit
};

struct process_memory_report
{
    IProcessMemoryReport IProcessMemoryReport_iface;
    LONG ref;
    UINT64 private_working_set, working_set;
};

static struct process_memory_report *impl_from_process_report(IProcessMemoryReport *iface)
{
    return CONTAINING_RECORD(iface, struct process_memory_report, IProcessMemoryReport_iface);
}

static HRESULT WINAPI process_report_QueryInterface(IProcessMemoryReport *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable)
        && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IProcessMemoryReport))
        return E_NOINTERFACE;
    *out = iface;
    IProcessMemoryReport_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI process_report_AddRef(IProcessMemoryReport *iface)
{
    return InterlockedIncrement(&impl_from_process_report(iface)->ref);
}

static ULONG WINAPI process_report_Release(IProcessMemoryReport *iface)
{
    struct process_memory_report *report = impl_from_process_report(iface);
    ULONG ref = InterlockedDecrement(&report->ref);
    if (!ref) free(report);
    return ref;
}

static HRESULT WINAPI process_report_GetIids(IProcessMemoryReport *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out) return E_OUTOFMEMORY;
    **out = IID_IProcessMemoryReport;
    *count = 1;
    return S_OK;
}

static HRESULT WINAPI process_report_GetRuntimeClassName(IProcessMemoryReport *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.System.ProcessMemoryReport";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}

static HRESULT WINAPI process_report_GetTrustLevel(IProcessMemoryReport *iface, TrustLevel *out)
{
    if (!out) return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI process_report_get_PrivateWorkingSetUsage(IProcessMemoryReport *iface, UINT64 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_process_report(iface)->private_working_set;
    return S_OK;
}

static HRESULT WINAPI process_report_get_TotalWorkingSetUsage(IProcessMemoryReport *iface, UINT64 *out)
{
    if (!out) return E_POINTER;
    *out = impl_from_process_report(iface)->working_set;
    return S_OK;
}

static const IProcessMemoryReportVtbl process_report_vtbl =
{
    process_report_QueryInterface, process_report_AddRef, process_report_Release, process_report_GetIids,
    process_report_GetRuntimeClassName, process_report_GetTrustLevel,
    process_report_get_PrivateWorkingSetUsage, process_report_get_TotalWorkingSetUsage
};

static HRESULT WINAPI statics2_QueryInterface(IMemoryManagerStatics2 *iface, REFIID iid, void **out)
{
    return factory_query(&factory.activation, iid, out);
}
static ULONG WINAPI statics2_AddRef(IMemoryManagerStatics2 *iface) { return 2; }
static ULONG WINAPI statics2_Release(IMemoryManagerStatics2 *iface) { return 2; }
static HRESULT WINAPI statics2_GetIids(IMemoryManagerStatics2 *iface, ULONG *count, IID **out)
{
    return factory_iids(&factory.activation, count, out);
}
static HRESULT WINAPI statics2_GetRuntimeClassName(IMemoryManagerStatics2 *iface, HSTRING *out)
{
    return factory_name(&factory.activation, out);
}
static HRESULT WINAPI statics2_GetTrustLevel(IMemoryManagerStatics2 *iface, TrustLevel *out)
{
    return factory_trust(&factory.activation, out);
}
static HRESULT WINAPI statics2_GetAppMemoryReport(IMemoryManagerStatics2 *iface, IAppMemoryReport **out)
{
    PROCESS_MEMORY_COUNTERS info = {0};
    struct app_memory_report *report;
    UINT64 limit = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&info, sizeof(info)))
        return HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(hr = memory_limit(&factory.statics, &limit))) return hr;
    if (!(report = calloc(1, sizeof(*report)))) return E_OUTOFMEMORY;
    report->IAppMemoryReport_iface.lpVtbl = &report_vtbl;
    report->ref = 1;
    report->usage = info.PagefileUsage;
    report->peak = max(info.PagefileUsage, info.PeakPagefileUsage);
    report->limit = limit;
    *out = &report->IAppMemoryReport_iface;
    return S_OK;
}
static HRESULT WINAPI statics2_GetProcessMemoryReport(IMemoryManagerStatics2 *iface, IProcessMemoryReport **out)
{
    PROCESS_MEMORY_COUNTERS info = {0};
    struct process_memory_report *report;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
        return HRESULT_FROM_WIN32(GetLastError());
    if (!(report = calloc(1, sizeof(*report)))) return E_OUTOFMEMORY;
    report->IProcessMemoryReport_iface.lpVtbl = &process_report_vtbl;
    report->ref = 1;
    report->working_set = info.WorkingSetSize;
    /* Wine does not expose a distinct resident private byte counter. Cap
     * the process's private commit estimate at its resident working set. */
    report->private_working_set = min(info.PagefileUsage, info.WorkingSetSize);
    *out = &report->IProcessMemoryReport_iface;
    return S_OK;
}
static const IMemoryManagerStatics2Vtbl statics2_vtbl =
{
    statics2_QueryInterface, statics2_AddRef, statics2_Release, statics2_GetIids,
    statics2_GetRuntimeClassName, statics2_GetTrustLevel,
    statics2_GetAppMemoryReport, statics2_GetProcessMemoryReport
};

static struct memory_factory factory = {{&activation_vtbl}, {&statics_vtbl}, {&statics2_vtbl}};
IActivationFactory *memory_manager_factory = &factory.activation;
