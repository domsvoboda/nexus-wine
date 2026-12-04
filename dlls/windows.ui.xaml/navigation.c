/* Navigation event data delivered to a composed Page. */
#include "private.h"
#include <stdlib.h>
struct navigation_args { INavigationEventArgs iface; LONG ref; IInspectable *page, *parameter, *uri; TypeName type; };
static struct navigation_args *from_args(INavigationEventArgs *iface) { return CONTAINING_RECORD(iface, struct navigation_args, iface); }
static HRESULT WINAPI args_query(INavigationEventArgs *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_INavigationEventArgs)) return E_NOINTERFACE;
    *out = iface; INavigationEventArgs_AddRef(iface); return S_OK;
}
static ULONG WINAPI args_addref(INavigationEventArgs *iface) { return InterlockedIncrement(&from_args(iface)->ref); }
static ULONG WINAPI args_release(INavigationEventArgs *iface)
{
    struct navigation_args *args = from_args(iface); ULONG ref = InterlockedDecrement(&args->ref);
    if (!ref) { if (args->page) IInspectable_Release(args->page); if (args->parameter) IInspectable_Release(args->parameter); if (args->uri) IInspectable_Release(args->uri); WindowsDeleteString(args->type.Name); free(args); }
    return ref;
}
static HRESULT WINAPI args_iids(INavigationEventArgs *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI args_name(INavigationEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Navigation.NavigationEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI args_trust(INavigationEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI args_content(INavigationEventArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->page; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI args_parameter(INavigationEventArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->parameter; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI args_type(INavigationEventArgs *iface, TypeName *out) { if (!out) return E_POINTER; out->Kind = from_args(iface)->type.Kind; return WindowsDuplicateString(from_args(iface)->type.Name, &out->Name); }
static HRESULT WINAPI args_mode(INavigationEventArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI args_uri(INavigationEventArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->uri; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI args_set_uri(INavigationEventArgs *iface, IInspectable *uri) { struct navigation_args *args = from_args(iface); if (uri) IInspectable_AddRef(uri); if (args->uri) IInspectable_Release(args->uri); args->uri = uri; return S_OK; }
static const INavigationEventArgsVtbl args_vtbl = {args_query, args_addref, args_release, args_iids, args_name, args_trust,
    args_content, args_parameter, args_type, args_mode, args_uri, args_set_uri};
HRESULT xaml_page_navigated_to(IInspectable *page, TypeName type, IInspectable *parameter)
{
    IPageOverrides *overrides;
    struct navigation_args *args;
    HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(page, &IID_IPageOverrides, (void **)&overrides))) return hr == E_NOINTERFACE ? S_OK : hr;
    if (!(args = calloc(1, sizeof(*args)))) { IPageOverrides_Release(overrides); return E_OUTOFMEMORY; }
    args->iface.lpVtbl = &args_vtbl; args->ref = 1; args->page = page; IInspectable_AddRef(page);
    args->parameter = parameter; if (parameter) IInspectable_AddRef(parameter); args->type.Kind = type.Kind;
    if (SUCCEEDED(hr = WindowsDuplicateString(type.Name, &args->type.Name))) hr = IPageOverrides_OnNavigatedTo(overrides, &args->iface);
    INavigationEventArgs_Release(&args->iface); IPageOverrides_Release(overrides); return hr;
}
