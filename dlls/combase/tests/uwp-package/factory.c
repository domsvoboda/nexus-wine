#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>

static HRESULT WINAPI query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) ||
        IsEqualIID(iid, &IID_IActivationFactory)) { *out = iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI iids(IActivationFactory *iface, ULONG *count, IID **ids)
{ *count = 0; *ids = NULL; return S_OK; }
static HRESULT WINAPI name(IActivationFactory *iface, HSTRING *name) { *name = NULL; return E_NOTIMPL; }
static HRESULT WINAPI trust(IActivationFactory *iface, TrustLevel *level) { *level = BaseTrust; return S_OK; }
static HRESULT WINAPI activate(IActivationFactory *iface, IInspectable **object) { *object = NULL; return E_NOTIMPL; }
static IActivationFactoryVtbl vtable = {query,ref,ref,iids,name,trust,activate};
static IActivationFactory factory = {&vtable};
__declspec(dllexport) HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **out)
{
    const WCHAR *name = WindowsGetStringRawBuffer(classid, NULL);
    if (lstrcmpW(name, L"NexusWine.PackageActivation.Probe") && lstrcmpW(name, L"NexusWine.Framework.Probe"))
        return CLASS_E_CLASSNOTAVAILABLE;
    *out = &factory;
    return S_OK;
}
