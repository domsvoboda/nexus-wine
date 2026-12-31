/* Windows.UI.Core.CoreWindow static thread lookup.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#define WIDL_using_Windows_UI_Core
#include "private.h"
#include "windows.ui.core.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

struct corewindow_statics
{
    IActivationFactory IActivationFactory_iface;
    ICoreWindowStatic ICoreWindowStatic_iface;
    LONG refs;
};

static INIT_ONCE thread_window_once = INIT_ONCE_STATIC_INIT;
static DWORD thread_window_slot = FLS_OUT_OF_INDEXES;

static VOID CALLBACK release_core_window(void *object)
{
    if (object) ICoreWindow_Release((ICoreWindow *)object);
}

static BOOL CALLBACK initialize_thread_window(INIT_ONCE *once, void *parameter, void **context)
{
    thread_window_slot = FlsAlloc(release_core_window);
    return thread_window_slot != FLS_OUT_OF_INDEXES;
}

static HRESULT get_thread_window_slot(void)
{
    /* FLS is thread-local for nonfibers. Do not silently hide an association
     * on a different fiber of the same thread. */
    if (IsThreadAFiber()) return E_NOTIMPL;
    if (!InitOnceExecuteOnce(&thread_window_once, initialize_thread_window, NULL, NULL))
        return E_OUTOFMEMORY;
    return S_OK;
}

/* Private producer hook. A genuine CoreWindow provider must make and revoke
 * its own same-thread association; ordinary HWNDs are never cast to it. */
HRESULT WINAPI __wine_set_thread_core_window(IUnknown *window)
{
    ICoreWindow *previous, *next = NULL;
    HMODULE self;
    HRESULT hr;

    if (FAILED(hr = get_thread_window_slot())) return hr;
    if (window)
    {
        if (FAILED(hr = IUnknown_QueryInterface(window, &IID_ICoreWindow, (void **)&next))) return hr;
        if (!next) return E_UNEXPECTED;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                (const WCHAR *)release_core_window, &self))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            ICoreWindow_Release(next);
            return hr;
        }
    }
    SetLastError(ERROR_SUCCESS);
    previous = FlsGetValue(thread_window_slot);
    if (!previous && GetLastError())
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (next) ICoreWindow_Release(next);
        return hr;
    }
    if (!FlsSetValue(thread_window_slot, next))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        if (next) ICoreWindow_Release(next);
        return hr;
    }
    if (previous) ICoreWindow_Release(previous);
    return S_OK;
}

static HRESULT WINAPI corewindow_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct corewindow_statics *impl = CONTAINING_RECORD(iface, struct corewindow_statics, IActivationFactory_iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
        *out = iface;
    else if (IsEqualGUID(iid, &IID_ICoreWindowStatic))
        *out = &impl->ICoreWindowStatic_iface;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI corewindow_factory_AddRef(IActivationFactory *iface)
{
    struct corewindow_statics *impl = CONTAINING_RECORD(iface, struct corewindow_statics, IActivationFactory_iface);
    return InterlockedIncrement(&impl->refs);
}

static ULONG WINAPI corewindow_factory_Release(IActivationFactory *iface)
{
    struct corewindow_statics *impl = CONTAINING_RECORD(iface, struct corewindow_statics, IActivationFactory_iface);
    return InterlockedDecrement(&impl->refs);
}

static HRESULT WINAPI corewindow_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IActivationFactory;
    (*iids)[1] = IID_ICoreWindowStatic;
    *count = 2;
    return S_OK;
}

static HRESULT WINAPI corewindow_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return WindowsCreateString(RuntimeClass_Windows_UI_Core_CoreWindow,
                               ARRAY_SIZE(RuntimeClass_Windows_UI_Core_CoreWindow) - 1, name);
}

static HRESULT WINAPI corewindow_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI corewindow_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (!instance) return E_POINTER;
    *instance = NULL;
    return E_NOTIMPL;
}

DEFINE_IINSPECTABLE(corewindow_static, ICoreWindowStatic, struct corewindow_statics, IActivationFactory_iface)

static HRESULT WINAPI corewindow_static_GetForCurrentThread(ICoreWindowStatic *iface, ICoreWindow **out)
{
    DWORD is_appcontainer, bytes, error;
    ICoreWindow *window;
    HANDLE token;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = get_thread_window_slot())) return hr;
    SetLastError(ERROR_SUCCESS);
    if ((window = FlsGetValue(thread_window_slot)))
    {
        ICoreWindow_AddRef(window);
        *out = window;
        TRACE("thread %lx has its associated CoreWindow %p\n", GetCurrentThreadId(), window);
        return S_OK;
    }
    if ((error = GetLastError())) return HRESULT_FROM_WIN32(error);

    /* This Wine desktop path has no UWP CoreWindow producer. Only report an
     * absent association when the calling process is real Win32/full trust;
     * leave unimplemented container/unknown contexts as failures. */
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return HRESULT_FROM_WIN32(GetLastError());
    if (!GetTokenInformation(token, TokenIsAppContainer, &is_appcontainer, sizeof(is_appcontainer), &bytes))
    {
        error = GetLastError();
        CloseHandle(token);
        return HRESULT_FROM_WIN32(error);
    }
    CloseHandle(token);
    if (bytes != sizeof(is_appcontainer) || is_appcontainer) return E_NOTIMPL;
    TRACE("desktop thread %lx has no associated CoreWindow\n", GetCurrentThreadId());
    return S_OK;
}

static const IActivationFactoryVtbl factory_vtbl =
{
    corewindow_factory_QueryInterface,
    corewindow_factory_AddRef,
    corewindow_factory_Release,
    corewindow_factory_GetIids,
    corewindow_factory_GetRuntimeClassName,
    corewindow_factory_GetTrustLevel,
    corewindow_factory_ActivateInstance,
};

static const ICoreWindowStaticVtbl statics_vtbl =
{
    corewindow_static_QueryInterface,
    corewindow_static_AddRef,
    corewindow_static_Release,
    corewindow_static_GetIids,
    corewindow_static_GetRuntimeClassName,
    corewindow_static_GetTrustLevel,
    corewindow_static_GetForCurrentThread,
};

static struct corewindow_statics statics = {{&factory_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *corewindow_factory = &statics.IActivationFactory_iface;
