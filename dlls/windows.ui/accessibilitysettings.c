/* WinRT Windows.UI.ViewManagement.AccessibilitySettings Implementation
 *
 * Copyright 2025 Zhiyi Zhang for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "private.h"
#include "weakref.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ui);

struct accessibilitysettings
{
    IAccessibilitySettings IAccessibilitySettings_iface;
    struct weak_reference_source weak_reference_source;
    HWND window;
    CRITICAL_SECTION lock;
    struct accessibility_handler *handlers;
    INT64 next_token;
    BOOL high_contrast;
};

struct accessibility_handler
{
    struct accessibility_handler *next;
    ITypedEventHandler_AccessibilitySettings_IInspectable *handler;
    INT64 token;
};

static LRESULT CALLBACK accessibility_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    struct accessibilitysettings *settings = (void *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTW *create = (void *)lparam;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    }
    if (settings && msg == WM_SETTINGCHANGE)
    {
        HIGHCONTRASTW contrast = {.cbSize = sizeof(contrast)};
        struct accessibility_handler *entry;
        ITypedEventHandler_AccessibilitySettings_IInspectable **handlers;
        unsigned int count = 0, i = 0;
        BOOL value;
        if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)) return 0;
        value = !!(contrast.dwFlags & HCF_HIGHCONTRASTON);
        EnterCriticalSection(&settings->lock);
        if (value == settings->high_contrast) { LeaveCriticalSection(&settings->lock); return 0; }
        settings->high_contrast = value;
        for (entry = settings->handlers; entry; entry = entry->next) ++count;
        handlers = calloc(count, sizeof(*handlers));
        if (handlers) for (entry = settings->handlers; entry; entry = entry->next)
        { handlers[i] = entry->handler; ITypedEventHandler_AccessibilitySettings_IInspectable_AddRef(handlers[i++]); }
        LeaveCriticalSection(&settings->lock);
        IAccessibilitySettings_AddRef(&settings->IAccessibilitySettings_iface);
        for (i = 0; handlers && i < count; ++i)
        {
            ITypedEventHandler_AccessibilitySettings_IInspectable_Invoke(handlers[i], &settings->IAccessibilitySettings_iface, NULL);
            ITypedEventHandler_AccessibilitySettings_IInspectable_Release(handlers[i]);
        }
        free(handlers);
        IAccessibilitySettings_Release(&settings->IAccessibilitySettings_iface);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

static inline struct accessibilitysettings *impl_from_IAccessibilitySettings(IAccessibilitySettings *iface)
{
    return CONTAINING_RECORD(iface, struct accessibilitysettings, IAccessibilitySettings_iface);
}

static HRESULT WINAPI accessibilitysettings_QueryInterface(IAccessibilitySettings *iface,
                                                           REFIID iid, void **out)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &impl->weak_reference_source.IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject)
        || IsEqualGUID(iid, &IID_IAccessibilitySettings))
    {
        *out = &impl->IAccessibilitySettings_iface;
        IAccessibilitySettings_AddRef(&impl->IAccessibilitySettings_iface);
        return S_OK;
    }

    *out = NULL;
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI accessibilitysettings_AddRef(IAccessibilitySettings *iface)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    ULONG ref = weak_reference_strong_add_ref(&impl->weak_reference_source);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI accessibilitysettings_Release(IAccessibilitySettings *iface)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    ULONG ref = weak_reference_strong_release(&impl->weak_reference_source);

    TRACE("iface %p, ref %lu.\n", iface, ref);

    if (!ref)
    {
        struct accessibility_handler *entry, *next;
        if (impl->window) DestroyWindow(impl->window);
        for (entry = impl->handlers; entry; entry = next)
        { next = entry->next; ITypedEventHandler_AccessibilitySettings_IInspectable_Release(entry->handler); free(entry); }
        DeleteCriticalSection(&impl->lock);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI accessibilitysettings_GetIids(IAccessibilitySettings *iface, ULONG *iid_count,
                                                    IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT WINAPI accessibilitysettings_GetRuntimeClassName(IAccessibilitySettings *iface,
                                                                HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT WINAPI accessibilitysettings_GetTrustLevel(IAccessibilitySettings *iface,
                                                          TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT WINAPI accessibilitysettings_get_HighContrast(IAccessibilitySettings *iface,
                                                             boolean *value)
{
    HIGHCONTRASTW high_contrast = {.cbSize = sizeof(high_contrast)};

    TRACE("iface %p, value %p.\n", iface, value);

    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high_contrast), &high_contrast, 0))
        return E_FAIL;

    *value = !!(high_contrast.dwFlags & HCF_HIGHCONTRASTON);
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_get_HighContrastScheme(IAccessibilitySettings *iface,
                                                                   HSTRING *value)
{
    FIXME("iface %p, value %p stub!\n", iface, value);
    return E_NOTIMPL;
}

static HRESULT WINAPI accessibilitysettings_add_HighContrastChanged(IAccessibilitySettings *iface,
                                                                    ITypedEventHandler_AccessibilitySettings_IInspectable *handler,
                                                                    EventRegistrationToken *cookie)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    struct accessibility_handler *entry;
    WNDCLASSW cls = {0};
    HIGHCONTRASTW contrast = {.cbSize = sizeof(contrast)};
    static const WCHAR name[] = L"Wine.Uwp.AccessibilitySettings";
    if (!handler || !cookie) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    EnterCriticalSection(&impl->lock);
    if (!impl->window)
    {
        cls.lpfnWndProc = accessibility_proc; cls.hInstance = GetModuleHandleW(NULL); cls.lpszClassName = name;
        RegisterClassW(&cls);
        impl->window = CreateWindowExW(0, name, L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, cls.hInstance, impl);
        if (!impl->window) { HRESULT hr = HRESULT_FROM_WIN32(GetLastError()); LeaveCriticalSection(&impl->lock); free(entry); return hr; }
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)) impl->high_contrast = !!(contrast.dwFlags & HCF_HIGHCONTRASTON);
    }
    entry->handler = handler; ITypedEventHandler_AccessibilitySettings_IInspectable_AddRef(handler);
    entry->token = ++impl->next_token; cookie->value = entry->token;
    entry->next = impl->handlers; impl->handlers = entry;
    LeaveCriticalSection(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI accessibilitysettings_remove_HighContrastChanged(IAccessibilitySettings *iface,
                                                                       EventRegistrationToken cookie)
{
    struct accessibilitysettings *impl = impl_from_IAccessibilitySettings(iface);
    struct accessibility_handler **link, *entry;
    EnterCriticalSection(&impl->lock);
    for (link = &impl->handlers; (entry = *link); link = &entry->next)
        if (entry->token == cookie.value) { *link = entry->next; break; }
    LeaveCriticalSection(&impl->lock);
    if (entry) { ITypedEventHandler_AccessibilitySettings_IInspectable_Release(entry->handler); free(entry); }
    return S_OK;
}

static const struct IAccessibilitySettingsVtbl accessibilitysettings_vtbl =
{
    accessibilitysettings_QueryInterface,
    accessibilitysettings_AddRef,
    accessibilitysettings_Release,
    /* IInspectable methods */
    accessibilitysettings_GetIids,
    accessibilitysettings_GetRuntimeClassName,
    accessibilitysettings_GetTrustLevel,
    /* IAccessibilitySettings methods */
    accessibilitysettings_get_HighContrast,
    accessibilitysettings_get_HighContrastScheme,
    accessibilitysettings_add_HighContrastChanged,
    accessibilitysettings_remove_HighContrastChanged,
};

struct factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct factory, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
        || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI factory_Release(IActivationFactory *iface)
{
    struct factory *impl = impl_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    struct accessibilitysettings *impl;
    HRESULT hr;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        *instance = NULL;
        return E_OUTOFMEMORY;
    }

    impl->IAccessibilitySettings_iface.lpVtbl = &accessibilitysettings_vtbl;
    if (FAILED(hr = weak_reference_source_init(&impl->weak_reference_source, (IUnknown *)&impl->IAccessibilitySettings_iface)))
    { free(impl); *instance = NULL; return hr; }
    InitializeCriticalSection(&impl->lock);

    *instance = (IInspectable *)&impl->IAccessibilitySettings_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

static struct factory factory =
{
    {&factory_vtbl},
    1,
};

IActivationFactory *accessibilitysettings_factory = &factory.IActivationFactory_iface;
