/* Exercise Application.Current and Exit through a packaged lifecycle, including
 * the worker-thread sequence used by applications shutting down their renderer. */
#define lifecycle_entry window_lifecycle_entry
#include "lifecycle_exit.c"
#undef lifecycle_entry

static IInspectable *application_inner;
static HANDLE exit_thread;

static HRESULT WINAPI exit_outer_query(IApplicationOverrides *iface, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IApplication) && application_inner)
        return IInspectable_QueryInterface(application_inner, iid, out);
    return outer_query(iface, iid, out);
}

static DWORD WINAPI request_application_exit(void *arg)
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Application";
    IApplicationStatics *statics;
    IInspectable *current;
    IApplication *application;
    HRESULT hr, init = S_FALSE;
    HSTRING name;
    HANDLE file;
    DWORD written;
    char result[8];
    unsigned int i;

    if (arg && FAILED(init = RoInitialize(RO_INIT_MULTITHREADED)))
    {
        hr = init;
        goto done;
    }
    hr = WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name);
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory(name, &IID_IApplicationStatics, (void **)&statics);
        WindowsDeleteString(name);
        if (SUCCEEDED(hr))
        {
            hr = IApplicationStatics_get_Current(statics, &current);
            IApplicationStatics_Release(statics);
            if (SUCCEEDED(hr) && !current) hr = E_UNEXPECTED;
            if (SUCCEEDED(hr))
            {
                hr = IInspectable_QueryInterface(current, &IID_IApplication, (void **)&application);
                IInspectable_Release(current);
                if (SUCCEEDED(hr))
                {
                    hr = IApplication_Exit(application);
                    IApplication_Release(application);
                }
            }
        }
    }
done:
    for (i = 0; i < 8; ++i) result[i] = "0123456789abcdef"[((unsigned int)hr >> (28 - i * 4)) & 15];
    file = CreateFileW(L"application-exit-result.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file != INVALID_HANDLE_VALUE)
    {
        WriteFile(file, result, sizeof(result), &written, NULL);
        CloseHandle(file);
    }
    if (arg && SUCCEEDED(init)) RoUninitialize();
    return hr;
}

static HRESULT WINAPI exit_launched(IApplicationOverrides *iface, IInspectable *args)
{
    char mode[16];
    if (GetEnvironmentVariableA("NEXUS_XAML_EXIT_WORKER", mode, sizeof(mode)))
    {
        exit_thread = CreateThread(NULL, 0, request_application_exit, (void *)1, 0, NULL);
        if (!exit_thread) return HRESULT_FROM_WIN32(GetLastError());
        return S_OK;
    }
    return request_application_exit(NULL);
}

static HRESULT WINAPI exit_callback(IApplicationInitializationCallback *iface, IInspectable *args)
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.Application";
    IApplicationFactory *factory;
    IInspectable *instance;
    HSTRING name;
    HRESULT hr;
    if (FAILED(hr = WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name))) return hr;
    hr = RoGetActivationFactory(name, &IID_IApplicationFactory, (void **)&factory);
    WindowsDeleteString(name);
    if (FAILED(hr)) return hr;
    hr = IApplicationFactory_CreateInstance(factory, (IInspectable *)&outer, &application_inner, &instance);
    if (SUCCEEDED(hr)) IInspectable_Release(instance);
    IApplicationFactory_Release(factory);
    return hr;
}

DWORD WINAPI lifecycle_entry(void *arg)
{
    DWORD code;
    outer_vtbl.QueryInterface = exit_outer_query;
    outer_vtbl.OnLaunched = exit_launched;
    callback_vtbl.Invoke = exit_callback;
    code = window_lifecycle_entry(arg);
    /* Exit posts asynchronously. Keep the entry alive until the worker has
     * recorded its result, even if the UI loop has already finished. */
    if (exit_thread)
    {
        if (WaitForSingleObject(exit_thread, 5000) != WAIT_OBJECT_0) code = 8;
        CloseHandle(exit_thread);
    }
    if (application_inner) IInspectable_Release(application_inner);
    return code;
}
