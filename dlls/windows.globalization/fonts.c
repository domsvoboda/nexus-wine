/* Language font group, using Wine's system font as a fallback. */
#include "private.h"
#include "wingdi.h"
#define WIDL_using_Wine_Globalization
#include "fonts_private.h"
#include <stdlib.h>

struct font { ILanguageFont iface; LONG ref; };
static struct font *from_font(ILanguageFont *iface) { return CONTAINING_RECORD(iface, struct font, iface); }
static HRESULT WINAPI font_query(ILanguageFont *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_ILanguageFont)) return E_NOINTERFACE;
    *out = iface; ILanguageFont_AddRef(iface); return S_OK;
}
static ULONG WINAPI font_addref(ILanguageFont *iface) { return InterlockedIncrement(&from_font(iface)->ref); }
static ULONG WINAPI font_release(ILanguageFont *iface) { struct font *f = from_font(iface); ULONG ref = InterlockedDecrement(&f->ref); if (!ref) free(f); return ref; }
static HRESULT WINAPI font_iids(ILanguageFont *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI font_name(ILanguageFont *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Globalization.Fonts.LanguageFont"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI font_trust(ILanguageFont *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI font_family(ILanguageFont *iface, HSTRING *out)
{
    LOGFONTW font;
    if (!out) return E_POINTER;
    if (!GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(font), &font)) return E_FAIL;
    return WindowsCreateString(font.lfFaceName, wcslen(font.lfFaceName), out);
}
static HRESULT WINAPI font_weight(ILanguageFont *iface, __x_ABI_CWine_CGlobalization_CFontWeight *out) { if (!out) return E_POINTER; out->Weight = 400; return S_OK; }
static HRESULT WINAPI font_stretch(ILanguageFont *iface, INT32 *out) { if (!out) return E_POINTER; *out = 5; return S_OK; }
static HRESULT WINAPI font_style(ILanguageFont *iface, INT32 *out) { if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI font_scale(ILanguageFont *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = 100; return S_OK; }
static const ILanguageFontVtbl font_vtbl = {font_query, font_addref, font_release, font_iids, font_name, font_trust,
    font_family, font_weight, font_stretch, font_style, font_scale};
struct group { ILanguageFontGroup iface; LONG ref; HSTRING language; };
static struct group *from_group(ILanguageFontGroup *iface) { return CONTAINING_RECORD(iface, struct group, iface); }
static HRESULT WINAPI group_query(ILanguageFontGroup *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER; *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_ILanguageFontGroup)) return E_NOINTERFACE;
    *out = iface; ILanguageFontGroup_AddRef(iface); return S_OK;
}
static ULONG WINAPI group_addref(ILanguageFontGroup *iface) { return InterlockedIncrement(&from_group(iface)->ref); }
static ULONG WINAPI group_release(ILanguageFontGroup *iface) { struct group *g = from_group(iface); ULONG ref = InterlockedDecrement(&g->ref); if (!ref) { WindowsDeleteString(g->language); free(g); } return ref; }
static HRESULT WINAPI group_iids(ILanguageFontGroup *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI group_name(ILanguageFontGroup *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Globalization.Fonts.LanguageFontGroup"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI group_trust(ILanguageFontGroup *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI group_font(ILanguageFontGroup *iface, ILanguageFont **out)
{ struct font *font; if (!out) return E_POINTER; *out = NULL; if (!(font = calloc(1, sizeof(*font)))) return E_OUTOFMEMORY; font->iface.lpVtbl = &font_vtbl; font->ref = 1; *out = &font->iface; return S_OK; }
static const ILanguageFontGroupVtbl group_vtbl = {group_query, group_addref, group_release, group_iids, group_name, group_trust,
    group_font, group_font, group_font, group_font, group_font, group_font, group_font, group_font, group_font, group_font, group_font};
struct factory { IActivationFactory activation; ILanguageFontGroupFactory fonts; LONG ref; };
static struct factory *from_factory(IActivationFactory *iface) { return CONTAINING_RECORD(iface, struct factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct factory *factory = from_factory(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_ILanguageFontGroupFactory)) *out = &factory->fonts;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&from_factory(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&from_factory(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return group_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return group_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(fonts, ILanguageFontGroupFactory, struct factory, from_fonts, fonts, &impl->activation)
static HRESULT WINAPI fonts_create(ILanguageFontGroupFactory *iface, HSTRING language, ILanguageFontGroup **out)
{
    struct group *group;
    HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (!language) return E_INVALIDARG;
    if (!(group = calloc(1, sizeof(*group)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(language, &group->language))) { free(group); return hr; }
    group->iface.lpVtbl = &group_vtbl; group->ref = 1; *out = &group->iface; return S_OK;
}
static const ILanguageFontGroupFactoryVtbl fonts_vtbl = {fonts_QueryInterface, fonts_AddRef, fonts_Release,
    fonts_GetIids, fonts_GetRuntimeClassName, fonts_GetTrustLevel, fonts_create};
static struct factory factory = {{&activation_vtbl}, {&fonts_vtbl}, 1};
IActivationFactory *language_font_group_factory = &factory.activation;
