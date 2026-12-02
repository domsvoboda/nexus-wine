/* Standard WinRT calendar identifiers. */
#include "private.h"
struct factory { IActivationFactory activation; ICalendarIdentifiersStatics statics; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = iface; else if (IsEqualGUID(iid, &IID_ICalendarIdentifiersStatics)) *out = &factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { static const WCHAR value[] = L"Windows.Globalization.CalendarIdentifiers"; if (!out) return E_POINTER; return WindowsCreateString(value, ARRAY_SIZE(value)-1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, ICalendarIdentifiersStatics, struct factory, from_statics, statics, &impl->activation)
#define IDENTIFIER(method,value) static HRESULT WINAPI method(ICalendarIdentifiersStatics *iface, HSTRING *out) { static const WCHAR name[] = L##value; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
IDENTIFIER(gregorian,"GregorianCalendar")
IDENTIFIER(hebrew,"HebrewCalendar")
IDENTIFIER(hijri,"HijriCalendar")
IDENTIFIER(japanese,"JapaneseCalendar")
IDENTIFIER(julian,"JulianCalendar")
IDENTIFIER(korean,"KoreanCalendar")
IDENTIFIER(taiwan,"TaiwanCalendar")
IDENTIFIER(thai,"ThaiCalendar")
IDENTIFIER(umalqura,"UmAlQuraCalendar")
#undef IDENTIFIER
static const ICalendarIdentifiersStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel, gregorian, hebrew, hijri, japanese, julian, korean, taiwan, thai, umalqura};
static struct factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *calendar_identifiers_factory = &factory.activation;
