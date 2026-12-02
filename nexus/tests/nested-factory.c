/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <windows.h>
#include <activation.h>

__declspec(dllimport) int nested_marker(void);

static HRESULT WINAPI query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = iface;
    return S_OK;
}
static ULONG WINAPI ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI ids(IActivationFactory *iface, ULONG *n, IID **out) { return E_NOTIMPL; }
static HRESULT WINAPI name(IActivationFactory *iface, HSTRING *out) { return E_NOTIMPL; }
static HRESULT WINAPI trust(IActivationFactory *iface, TrustLevel *out) { return E_NOTIMPL; }
static HRESULT WINAPI activate(IActivationFactory *iface, IInspectable **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}
static IActivationFactoryVtbl vtbl = {query, ref, ref, ids, name, trust, activate};
static IActivationFactory factory = {&vtbl};

__declspec(dllexport) HRESULT WINAPI DllGetActivationFactory(HSTRING name, void **out)
{
    if (!out) return E_POINTER;
    *out = &factory;
    return nested_marker() == 1234 ? S_OK : E_FAIL;
}
