/* Windows.UI.Xaml.Media.FontFamily */
#include "private.h"
#include "appmodel.h"
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct font_family { IFontFamily iface; LONG ref; HSTRING source, face; WCHAR *font_path; BOOL font_loaded; };
static struct font_family *from_family(IFontFamily *iface) { return CONTAINING_RECORD(iface, struct font_family, iface); }
static HRESULT WINAPI family_query(IFontFamily *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IFontFamily)) return E_NOINTERFACE; *out = iface; IFontFamily_AddRef(iface); return S_OK; }
static ULONG WINAPI family_addref(IFontFamily *iface) { return InterlockedIncrement(&from_family(iface)->ref); }
static ULONG WINAPI family_release(IFontFamily *iface) { struct font_family *family = from_family(iface); ULONG ref = InterlockedDecrement(&family->ref); if (!ref) { if (family->font_loaded) RemoveFontResourceExW(family->font_path, FR_PRIVATE, NULL); free(family->font_path); WindowsDeleteString(family->face); WindowsDeleteString(family->source); free(family); } return ref; }
static HRESULT WINAPI family_iids(IFontFamily *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI family_name(IFontFamily *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.FontFamily"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI family_trust(IFontFamily *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI family_source(IFontFamily *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_family(iface)->source, out); }
static const IFontFamilyVtbl family_vtbl = {family_query, family_addref, family_release, family_iids, family_name, family_trust, family_source};
static HRESULT load_package_font(struct font_family *family, const WCHAR *source)
{
    const WCHAR *hash, *p, *component;
    WCHAR *path, *root;
    UINT32 root_len = 0;
    SIZE_T relative_len, root_chars, i;
    HRESULT hr;
    if (_wcsnicmp(source, L"ms-appx:///", 11)) return S_FALSE;
    hash = wcschr(source + 11, '#');
    if (!hash || hash == source + 11 || !hash[1]) return E_INVALIDARG;
    for (p = component = source + 11; p <= hash; ++p)
    {
        if (p == hash || *p == '/' || *p == '\\')
        {
            if (p == component || (p - component == 1 && *component == '.') ||
                (p - component == 2 && component[0] == '.' && component[1] == '.')) return E_INVALIDARG;
            component = p + 1;
        }
        else if (*p == ':' || *p == '?' || *p == '*') return E_INVALIDARG;
    }
    if (GetCurrentPackagePath(&root_len, NULL) != ERROR_INSUFFICIENT_BUFFER || !root_len) return E_FAIL;
    if (!(root = malloc(root_len * sizeof(*root)))) return E_OUTOFMEMORY;
    if (GetCurrentPackagePath(&root_len, root)) { free(root); return E_FAIL; }
    root_chars = wcslen(root); relative_len = hash - (source + 11);
    if (!(path = malloc((root_chars + relative_len + 2) * sizeof(*path)))) { free(root); return E_OUTOFMEMORY; }
    memcpy(path, root, root_chars * sizeof(*path)); path[root_chars] = '\\';
    for (i = 0; i < relative_len; ++i) path[root_chars + 1 + i] = source[11 + i] == '/' ? '\\' : source[11 + i];
    path[root_chars + 1 + relative_len] = 0;
    free(root);
    if (!(family->font_loaded = AddFontResourceExW(path, FR_PRIVATE, NULL) != 0))
    { WARN("could not load package font %s\n", debugstr_w(path)); free(path); return E_FAIL; }
    family->font_path = path;
    hr = WindowsCreateString(hash + 1, wcslen(hash + 1), &family->face);
    TRACE("loaded package font %s as %s, result %#lx\n", debugstr_w(path), debugstr_w(hash + 1), hr);
    return hr;
}
HRESULT xaml_font_family_get_face(IFontFamily *iface, HSTRING *out)
{
    if (!out) return E_POINTER;
    if (!iface) { *out = NULL; return E_INVALIDARG; }
    if (iface->lpVtbl != &family_vtbl) return IFontFamily_get_Source(iface, out);
    return WindowsDuplicateString(from_family(iface)->face ? from_family(iface)->face : from_family(iface)->source, out);
}
HRESULT xaml_create_font_family(HSTRING name, IInspectable **out)
{
    struct font_family *family;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (WindowsIsStringEmpty(name)) return E_INVALIDARG;
    if (!(family = calloc(1, sizeof(*family)))) return E_OUTOFMEMORY;
    family->iface.lpVtbl = &family_vtbl; family->ref = 1;
    if (FAILED(hr = WindowsDuplicateString(name, &family->source))) { free(family); return hr; }
    hr = load_package_font(family, WindowsGetStringRawBuffer(name, NULL));
    if (FAILED(hr)) TRACE("package font unavailable, hr %#lx\n", hr);
    *out = (IInspectable *)&family->iface; return S_OK;
}
HRESULT xaml_create_xaml_font_family(HSTRING name, IInspectable **out)
{
    const WCHAR *face;
    HSTRING mapped = NULL;
    HRESULT hr;
    if (wcscmp(WindowsGetStringRawBuffer(name, NULL), L"XamlAutoFontFamily")) return xaml_create_font_family(name, out);
    switch (PRIMARYLANGID(GetThreadUILanguage()))
    {
    case LANG_JAPANESE: face = L"Yu Gothic UI"; break;
    case LANG_KOREAN: face = L"Malgun Gothic"; break;
    default: face = L"Segoe UI"; break;
    }
    if (FAILED(hr = WindowsCreateString(face, wcslen(face), &mapped))) return hr;
    hr = xaml_create_font_family(mapped, out);
    WindowsDeleteString(mapped);
    return hr;
}
struct font_factory { IActivationFactory activation; IFontFamilyFactory named; };
static struct font_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IFontFamilyFactory)) *out = &factory.named; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return family_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return family_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return family_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(named, IFontFamilyFactory, struct font_factory, from_factory, named, &impl->activation)
static HRESULT WINAPI factory_create(IFontFamilyFactory *iface, HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out)
{
    if (!inner || !out) return E_POINTER;
    *inner = NULL; *out = NULL;
    if (outer) return E_NOTIMPL;
    return xaml_create_font_family(name, (IInspectable **)out);
}
static const IFontFamilyFactoryVtbl named_vtbl = {named_QueryInterface, named_AddRef, named_Release, named_GetIids, named_GetRuntimeClassName, named_GetTrustLevel, factory_create};
static struct font_factory factory = {{&factory_vtbl}, {&named_vtbl}};
IActivationFactory *xaml_font_family_factory = &factory.activation;
