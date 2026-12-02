/* Locale-aware decimal formatting for Windows.Globalization. */
#include "private.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

int WINAPI GetNumberFormatEx(const WCHAR *locale, DWORD flags, const WCHAR *value,
        const NUMBERFMTW *format, WCHAR *output, int size);

struct decimal_formatter
{
    INumberFormatter iface;
    INumberFormatter2 formatter2;
    INumberFormatterOptions options;
    LONG ref;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], region[16];
    INT32 integer_digits, fraction_digits;
    boolean grouped, decimal_always;
};
static struct decimal_formatter *from_formatter(INumberFormatter *iface) { return CONTAINING_RECORD(iface, struct decimal_formatter, iface); }
static HRESULT WINAPI formatter_query(INumberFormatter *iface, REFIID iid, void **out)
{
    struct decimal_formatter *f = from_formatter(iface);
    if (!out) return E_POINTER; *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_INumberFormatter)) *out = iface;
    else if (IsEqualGUID(iid, &IID_INumberFormatter2)) *out = &f->formatter2;
    else if (IsEqualGUID(iid, &IID_INumberFormatterOptions)) *out = &f->options;
    else return E_NOINTERFACE;
    INumberFormatter_AddRef(iface); return S_OK;
}
static ULONG WINAPI formatter_addref(INumberFormatter *iface) { return InterlockedIncrement(&from_formatter(iface)->ref); }
static ULONG WINAPI formatter_release(INumberFormatter *iface) { struct decimal_formatter *f = from_formatter(iface); ULONG ref = InterlockedDecrement(&f->ref); if (!ref) free(f); return ref; }
static HRESULT WINAPI formatter_iids(INumberFormatter *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI formatter_name(INumberFormatter *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Globalization.NumberFormatting.DecimalFormatter"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI formatter_trust(INumberFormatter *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT format_number(struct decimal_formatter *f, const WCHAR *number, HSTRING *out)
{
    WCHAR decimal[16], grouping[16], group_pattern[16]; WCHAR *result; NUMBERFMTW fmt; HRESULT hr; int length; unsigned int group = 0, primary = 0, secondary = 0;
    if (!out) return E_POINTER; *out = NULL;
    if (!GetLocaleInfoEx(f->locale, LOCALE_SDECIMAL, decimal, ARRAY_SIZE(decimal)) || !GetLocaleInfoEx(f->locale, LOCALE_STHOUSAND, grouping, ARRAY_SIZE(grouping))) return HRESULT_FROM_WIN32(GetLastError());
    if (f->grouped && GetLocaleInfoEx(f->locale, LOCALE_SGROUPING, group_pattern, ARRAY_SIZE(group_pattern)))
    { swscanf(group_pattern, L"%u;%u", &primary, &secondary); group = secondary ? primary * 10 + secondary : primary; }
    fmt.NumDigits = f->fraction_digits; fmt.LeadingZero = f->integer_digits > 0; fmt.Grouping = group;
    fmt.lpDecimalSep = decimal; fmt.lpThousandSep = grouping; fmt.NegativeOrder = 1;
    length = GetNumberFormatEx(f->locale, 0, number, &fmt, NULL, 0);
    if (!length) return HRESULT_FROM_WIN32(GetLastError());
    if (!(result = malloc((length + ARRAY_SIZE(decimal)) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    if (!GetNumberFormatEx(f->locale, 0, number, &fmt, result, length)) { free(result); return HRESULT_FROM_WIN32(GetLastError()); }
    if (f->decimal_always && !f->fraction_digits) wcscat(result, decimal);
    length = wcslen(result); hr = WindowsCreateString(result, length, out); free(result); return hr;
}
static HRESULT WINAPI formatter_int(INumberFormatter *iface, INT64 value, HSTRING *out) { WCHAR text[64]; swprintf(text, ARRAY_SIZE(text), L"%I64d", value); return format_number(from_formatter(iface), text, out); }
static HRESULT WINAPI formatter_uint(INumberFormatter *iface, UINT64 value, HSTRING *out) { WCHAR text[64]; swprintf(text, ARRAY_SIZE(text), L"%I64u", value); return format_number(from_formatter(iface), text, out); }
static HRESULT WINAPI formatter_double(INumberFormatter *iface, DOUBLE value, HSTRING *out) { WCHAR text[400]; if (!isfinite(value)) return E_NOTIMPL; swprintf(text, ARRAY_SIZE(text), L"%.15f", value); return format_number(from_formatter(iface), text, out); }
static const INumberFormatterVtbl formatter_vtbl = {formatter_query, formatter_addref, formatter_release, formatter_iids, formatter_name, formatter_trust, formatter_int, formatter_uint, formatter_double};
DEFINE_IINSPECTABLE_(formatter2, INumberFormatter2, struct decimal_formatter, from_formatter2, formatter2, &impl->iface)
static HRESULT WINAPI formatter2_int(INumberFormatter2 *iface, INT64 value, HSTRING *out) { return formatter_int(&from_formatter2(iface)->iface, value, out); }
static HRESULT WINAPI formatter2_uint(INumberFormatter2 *iface, UINT64 value, HSTRING *out) { return formatter_uint(&from_formatter2(iface)->iface, value, out); }
static HRESULT WINAPI formatter2_double(INumberFormatter2 *iface, DOUBLE value, HSTRING *out) { return formatter_double(&from_formatter2(iface)->iface, value, out); }
static const INumberFormatter2Vtbl formatter2_vtbl = {formatter2_QueryInterface, formatter2_AddRef, formatter2_Release, formatter2_GetIids, formatter2_GetRuntimeClassName, formatter2_GetTrustLevel, formatter2_int, formatter2_uint, formatter2_double};
DEFINE_IINSPECTABLE_(options, INumberFormatterOptions, struct decimal_formatter, from_options, options, &impl->iface)
static HRESULT WINAPI options_languages(INumberFormatterOptions *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI options_region(INumberFormatterOptions *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsCreateString(from_options(iface)->region, wcslen(from_options(iface)->region), out); }
#define INT_OPTION(name,field) static HRESULT WINAPI options_get_##name(INumberFormatterOptions *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_options(iface)->field; return S_OK; } static HRESULT WINAPI options_set_##name(INumberFormatterOptions *iface, INT32 value) { if (value < 0 || value > 15) return E_INVALIDARG; from_options(iface)->field = value; return S_OK; }
INT_OPTION(integer, integer_digits)
INT_OPTION(fraction, fraction_digits)
#undef INT_OPTION
#define BOOL_OPTION(name,field) static HRESULT WINAPI options_get_##name(INumberFormatterOptions *iface, boolean *out) { if (!out) return E_POINTER; *out = from_options(iface)->field; return S_OK; } static HRESULT WINAPI options_set_##name(INumberFormatterOptions *iface, boolean value) { from_options(iface)->field = !!value; return S_OK; }
BOOL_OPTION(grouped, grouped)
BOOL_OPTION(decimal, decimal_always)
#undef BOOL_OPTION
static HRESULT WINAPI options_get_numerals(INumberFormatterOptions *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsCreateString(L"Latn", 4, out); }
static HRESULT WINAPI options_set_numerals(INumberFormatterOptions *iface, HSTRING value) { return wcscmp(WindowsGetStringRawBuffer(value, NULL), L"Latn") ? E_NOTIMPL : S_OK; }
static HRESULT WINAPI options_language(INumberFormatterOptions *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsCreateString(from_options(iface)->locale, wcslen(from_options(iface)->locale), out); }
static const INumberFormatterOptionsVtbl options_vtbl = {options_QueryInterface, options_AddRef, options_Release, options_GetIids, options_GetRuntimeClassName, options_GetTrustLevel, options_languages, options_region, options_get_integer, options_set_integer, options_get_fraction, options_set_fraction, options_get_grouped, options_set_grouped, options_get_decimal, options_set_decimal, options_get_numerals, options_set_numerals, options_language, options_region};
static HRESULT create_formatter(IInspectable *languages, HSTRING region, INumberFormatter **out)
{
    struct decimal_formatter *f; IIterable_HSTRING *iterable = NULL; IIterator_HSTRING *iterator = NULL; HSTRING first = NULL; boolean has = FALSE; const WCHAR *name, *country; HRESULT hr = S_OK;
    if (!out) return E_POINTER; *out = NULL;
    if (!(f = calloc(1, sizeof(*f)))) return E_OUTOFMEMORY;
    f->iface.lpVtbl = &formatter_vtbl; f->formatter2.lpVtbl = &formatter2_vtbl; f->options.lpVtbl = &options_vtbl; f->ref = 1; f->integer_digits = 1;
    if (languages) { hr = IInspectable_QueryInterface(languages, &IID_IIterable_HSTRING, (void **)&iterable); if (SUCCEEDED(hr)) hr = IIterable_HSTRING_First(iterable, &iterator); if (SUCCEEDED(hr)) hr = IIterator_HSTRING_get_HasCurrent(iterator, &has); if (SUCCEEDED(hr) && has) hr = IIterator_HSTRING_get_Current(iterator, &first); }
    if (FAILED(hr)) goto done;
    name = first ? WindowsGetStringRawBuffer(first, NULL) : NULL;
    if (name && *name) { if (!ResolveLocaleName(name, f->locale, ARRAY_SIZE(f->locale))) { hr = E_INVALIDARG; goto done; } }
    else if (!GetUserDefaultLocaleName(f->locale, ARRAY_SIZE(f->locale))) { hr = HRESULT_FROM_WIN32(GetLastError()); goto done; }
    country = region ? WindowsGetStringRawBuffer(region, NULL) : NULL;
    if (country && *country && wcscmp(country, L"ZZ")) { if (wcslen(country) >= ARRAY_SIZE(f->region)) { hr = E_INVALIDARG; goto done; } wcscpy(f->region, country); }
    else if (!GetLocaleInfoEx(f->locale, LOCALE_SISO3166CTRYNAME, f->region, ARRAY_SIZE(f->region))) wcscpy(f->region, L"ZZ");
    *out = &f->iface;
done:
    if (first) WindowsDeleteString(first); if (iterator) IIterator_HSTRING_Release(iterator); if (iterable) IIterable_HSTRING_Release(iterable); if (FAILED(hr)) free(f); return hr;
}
struct factory { IActivationFactory activation; IDecimalFormatterFactory decimal; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_IDecimalFormatterFactory)) *out = &factory.decimal; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return formatter_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return formatter_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return formatter_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return create_formatter(NULL, NULL, (INumberFormatter **)out); }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(decimal_factory, IDecimalFormatterFactory, struct factory, from_decimal_factory, decimal, &impl->activation)
static HRESULT WINAPI decimal_factory_create(IDecimalFormatterFactory *iface, IInspectable *languages, HSTRING region, INumberFormatter **out) { return create_formatter(languages, region, out); }
static const IDecimalFormatterFactoryVtbl decimal_factory_vtbl = {decimal_factory_QueryInterface, decimal_factory_AddRef, decimal_factory_Release, decimal_factory_GetIids, decimal_factory_GetRuntimeClassName, decimal_factory_GetTrustLevel, decimal_factory_create};
static struct factory factory = {{&factory_vtbl}, {&decimal_factory_vtbl}};
IActivationFactory *decimal_formatter_factory = &factory.activation;
