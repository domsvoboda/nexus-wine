/* The packaged entry thread may run cleanup after Application.Start returns. */
#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "objbase.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"

static HRESULT WINAPI outer_query(IApplicationOverrides *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IApplicationOverrides)) return E_NOINTERFACE;
    *out = iface; return S_OK;
}
static ULONG WINAPI outer_ref(IApplicationOverrides *iface) { return 2; }
static HRESULT WINAPI outer_iids(IApplicationOverrides *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI outer_name(IApplicationOverrides *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI outer_trust(IApplicationOverrides *iface, TrustLevel *level) { return E_NOTIMPL; }
static HRESULT WINAPI outer_other(IApplicationOverrides *iface, IInspectable *args) { return S_OK; }
static HRESULT WINAPI outer_launched(IApplicationOverrides *iface, IInspectable *args)
{
    IWindowStatics *statics; IInspectable *current; IWindow *window; HSTRING name; HRESULT hr;
    static const WCHAR cls[] = L"Windows.UI.Xaml.Window";
    if (FAILED(hr = WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name))) return hr;
    hr = RoGetActivationFactory(name, &IID_IWindowStatics, (void **)&statics); WindowsDeleteString(name);
    if (FAILED(hr)) return hr;
    hr = IWindowStatics_get_Current(statics, &current); IWindowStatics_Release(statics);
    if (FAILED(hr)) return hr;
    hr = IInspectable_QueryInterface(current, &IID_IWindow, (void **)&window); IInspectable_Release(current);
    if (FAILED(hr)) return hr;
    hr = IWindow_Activate(window);
    if (SUCCEEDED(hr)) hr = IWindow_Close(window);
    IWindow_Release(window); return hr;
}
static IApplicationOverridesVtbl outer_vtbl = {outer_query, outer_ref, outer_ref, outer_iids, outer_name, outer_trust,
    outer_other, outer_launched, outer_other, outer_other, outer_other, outer_other, outer_other, outer_other, outer_other};
static IApplicationOverrides outer = {&outer_vtbl};
static HRESULT WINAPI callback_query(IApplicationInitializationCallback *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IAgileObject) &&
        !IsEqualGUID(iid, &IID_IApplicationInitializationCallback)) return E_NOINTERFACE;
    *out = iface; return S_OK;
}
static ULONG WINAPI callback_ref(IApplicationInitializationCallback *iface) { return 2; }
static HRESULT WINAPI callback_invoke(IApplicationInitializationCallback *iface, IInspectable *args)
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Application";
    IApplicationFactory *factory; IInspectable *inner, *instance; HSTRING name; HRESULT hr;
    if (FAILED(hr = WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name))) return hr;
    hr = RoGetActivationFactory(name, &IID_IApplicationFactory, (void **)&factory); WindowsDeleteString(name);
    if (FAILED(hr)) return hr;
    hr = IApplicationFactory_CreateInstance(factory, (IInspectable *)&outer, &inner, &instance);
    if (SUCCEEDED(hr)) { IInspectable_Release(instance); IInspectable_Release(inner); }
    IApplicationFactory_Release(factory); return hr;
}
static IApplicationInitializationCallbackVtbl callback_vtbl = {callback_query, callback_ref, callback_ref, callback_invoke};
static IApplicationInitializationCallback callback = {&callback_vtbl};
static DWORD WINAPI worker(void *arg) { Sleep(INFINITE); return 0; }

/* Use a raw PE entry point: returning exits only this thread, leaving worker
 * threads alive.  The parent checks process status 37 and the marker file. */
DWORD WINAPI lifecycle_entry(void *arg)
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Application", marker[] = L"lifecycle-after-start.txt";
    IApplicationStatics *statics; HSTRING name; HRESULT hr; HANDLE thread, file; DWORD written;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    if (!(thread = CreateThread(NULL, 0, worker, NULL, 0, NULL))) return 2;
    CloseHandle(thread);
    if (FAILED(WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name))) return 3;
    hr = RoGetActivationFactory(name, &IID_IApplicationStatics, (void **)&statics); WindowsDeleteString(name);
    if (FAILED(hr)) return 4;
    hr = IApplicationStatics_Start(statics, &callback); IApplicationStatics_Release(statics);
    if (FAILED(hr)) return 5;
    file = CreateFileW(marker, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 6;
    WriteFile(file, "ok", 2, &written, NULL); CloseHandle(file);
    return written == 2 ? 37 : 7;
}
