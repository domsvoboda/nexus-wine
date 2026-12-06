/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Locale-aware WinRT date/time formatting. Templates use Windows NLS patterns;
 * explicit WinRT patterns retain their literal ordering. */
#include "private.h"
#include "winnls.h"
#include "timezoneapi.h"
#include <wchar.h>

WINE_DEFAULT_DEBUG_CHANNEL(locale);
#define PATTERN_CAPACITY 2048

struct datetime_formatter
{
    IDateTimeFormatter IDateTimeFormatter_iface;
    IDateTimeFormatter2 IDateTimeFormatter2_iface;
    LONG ref;
    WCHAR locale[LOCALE_NAME_MAX_LENGTH], region[16];
    WCHAR pattern[PATTERN_CAPACITY];
    HSTRING template;
    IVectorView_HSTRING *languages;
    BOOL clock24;
    YearFormat year;
    MonthFormat month;
    DayOfWeekFormat weekday;
    DayFormat day;
    HourFormat hour;
    MinuteFormat minute;
    SecondFormat second;
};
static struct datetime_formatter *from_formatter(IDateTimeFormatter *iface)
{ return CONTAINING_RECORD(iface, struct datetime_formatter, IDateTimeFormatter_iface); }
static HRESULT string_value(const WCHAR *value, HSTRING *out)
{ if (!out) return E_POINTER; *out = NULL; return WindowsCreateString(value, wcslen(value), out); }
static HRESULT append(WCHAR *out, SIZE_T capacity, const WCHAR *text)
{
    SIZE_T used = wcslen(out), count = wcslen(text);
    if (count >= capacity - used) return E_INVALIDARG;
    memcpy(out + used, text, (count + 1) * sizeof(WCHAR));
    return S_OK;
}
static HRESULT append_literal(WCHAR *out, WCHAR c)
{
    WCHAR value[2] = {c, 0};
    return append(out, PATTERN_CAPACITY, c == '{' ? L"{openbrace}" : c == '}' ? L"{closebrace}" : value);
}
static HRESULT nls_pattern(const WCHAR *source, WCHAR *out, BOOL time)
{
    BOOL quoted = FALSE;
    HRESULT hr = S_OK;
    while (*source && SUCCEEDED(hr))
    {
        WCHAR c = *source++;
        unsigned count = 1;
        const WCHAR *token = NULL;
        if (c == '\'')
        {
            if (*source == '\'') { ++source; hr = append_literal(out, c); }
            else quoted = !quoted;
            continue;
        }
        if (quoted) { hr = append_literal(out, c); continue; }
        while (*source == c) { ++count; ++source; }
        if (!time)
        {
            if (c == 'd') token = count == 1 ? L"{day.integer}" : count == 2 ? L"{day.integer(2)}" : count == 3 ? L"{dayofweek.abbreviated}" : L"{dayofweek.full}";
            if (c == 'M') token = count == 1 ? L"{month.integer}" : count == 2 ? L"{month.integer(2)}" : count == 3 ? L"{month.abbreviated}" : L"{month.full}";
            if (c == 'y') token = count <= 2 ? L"{year.abbreviated}" : L"{year.full}";
            if (c == 'g') token = L"{era.abbreviated}";
        }
        else
        {
            if (c == 'H' || c == 'h') token = count == 1 ? L"{hour.integer}" : L"{hour.integer(2)}";
            if (c == 'm') token = count == 1 ? L"{minute.integer}" : L"{minute.integer(2)}";
            if (c == 's') token = count == 1 ? L"{second.integer}" : L"{second.integer(2)}";
            if (c == 't') token = count == 1 ? L"{period.abbreviated(1)}" : L"{period.abbreviated(2)}";
        }
        if (token) hr = append(out, PATTERN_CAPACITY, token);
        else while (count-- && SUCCEEDED(hr)) hr = append_literal(out, c);
    }
    return quoted ? E_INVALIDARG : hr;
}
/* Translate a public pattern token to one NLS field. The same parser validates
 * construction and renders values, so unsupported fields never succeed empty. */
static HRESULT pattern_field(struct datetime_formatter *f, const WCHAR *token, const WCHAR **nls, BOOL *time)
{
    *time = FALSE; *nls = NULL;
    if (!wcscmp(token,L"year.full")) { *nls=L"yyyy"; f->year=YearFormat_Full; }
    else if (!wcscmp(token,L"year.abbreviated") || !wcscmp(token,L"year.abbreviated(2)")) { *nls=L"yy"; f->year=YearFormat_Abbreviated; }
    else if (!wcscmp(token,L"month.full")) { *nls=L"MMMM"; f->month=MonthFormat_Full; }
    else if (!wcscmp(token,L"month.abbreviated")) { *nls=L"MMM"; f->month=MonthFormat_Abbreviated; }
    else if (!wcscmp(token,L"month.integer") || !wcscmp(token,L"month.integer(1)")) { *nls=L"M"; f->month=MonthFormat_Numeric; }
    else if (!wcscmp(token,L"month.integer(2)")) { *nls=L"MM"; f->month=MonthFormat_Numeric; }
    else if (!wcscmp(token,L"day.integer") || !wcscmp(token,L"day.integer(1)")) { *nls=L"d"; f->day=DayFormat_Default; }
    else if (!wcscmp(token,L"day.integer(2)")) { *nls=L"dd"; f->day=DayFormat_Default; }
    else if (!wcscmp(token,L"dayofweek.full")) { *nls=L"dddd"; f->weekday=DayOfWeekFormat_Full; }
    else if (!wcscmp(token,L"dayofweek.abbreviated")) { *nls=L"ddd"; f->weekday=DayOfWeekFormat_Abbreviated; }
    else if (!wcscmp(token,L"era.abbreviated") || !wcscmp(token,L"era.full")) *nls=L"gg";
    else if (!wcscmp(token,L"hour.integer") || !wcscmp(token,L"hour.integer(1)")) { *time=TRUE; *nls=f->clock24?L"H":L"h"; f->hour=HourFormat_Default; }
    else if (!wcscmp(token,L"hour.integer(2)")) { *time=TRUE; *nls=f->clock24?L"HH":L"hh"; f->hour=HourFormat_Default; }
    else if (!wcscmp(token,L"minute.integer") || !wcscmp(token,L"minute.integer(1)")) { *time=TRUE; *nls=L"m"; f->minute=MinuteFormat_Default; }
    else if (!wcscmp(token,L"minute.integer(2)")) { *time=TRUE; *nls=L"mm"; f->minute=MinuteFormat_Default; }
    else if (!wcscmp(token,L"second.integer") || !wcscmp(token,L"second.integer(1)")) { *time=TRUE; *nls=L"s"; f->second=SecondFormat_Default; }
    else if (!wcscmp(token,L"second.integer(2)")) { *time=TRUE; *nls=L"ss"; f->second=SecondFormat_Default; }
    else if (!wcscmp(token,L"period.abbreviated") || !wcscmp(token,L"period.abbreviated(2)")) { *time=TRUE; *nls=L"tt"; }
    else if (!wcscmp(token,L"period.abbreviated(1)")) { *time=TRUE; *nls=L"t"; }
    else return E_INVALIDARG;
    return S_OK;
}
static HRESULT render_pattern(struct datetime_formatter *f, const SYSTEMTIME *st, HSTRING *out)
{
    WCHAR result[4096] = L"", token[96], value[256];
    const WCHAR *p=f->pattern, *end, *nls;
    BOOL time;
    HRESULT hr=S_OK;
    while (*p && SUCCEEDED(hr))
    {
        if (*p != '{')
        {
            if (*p == '}') return E_INVALIDARG;
            value[0]=*p++; value[1]=0;
        }
        else
        {
            if (!(end=wcschr(++p,'}')) || end==p || end-p>=ARRAY_SIZE(token)) return E_INVALIDARG;
            memcpy(token,p,(end-p)*sizeof(WCHAR)); token[end-p]=0; p=end+1;
            if (!wcscmp(token,L"openbrace")) wcscpy(value,L"{");
            else if (!wcscmp(token,L"closebrace")) wcscpy(value,L"}");
            else
            {
                if (FAILED(hr=pattern_field(f,token,&nls,&time))) return hr;
                if (st)
                {
                    int count=time ? GetTimeFormatEx(f->locale,0,st,nls,value,ARRAY_SIZE(value))
                                   : GetDateFormatEx(f->locale,0,st,nls,value,ARRAY_SIZE(value),NULL);
                    if (!count) return HRESULT_FROM_WIN32(GetLastError());
                }
                else *value=0;
            }
        }
        hr=append(result,ARRAY_SIZE(result),value);
    }
    return FAILED(hr) || !out ? hr : string_value(result,out);
}
static HRESULT create_pattern(struct datetime_formatter *f, HSTRING format)
{
    const WCHAR *text=WindowsGetStringRawBuffer(format,NULL);
    WCHAR copy[256], date[256]=L"", time[256]=L"", time_pattern[PATTERN_CAPACITY]=L"", *word, *next, *period;
    HRESULT hr=S_OK;
    if (!text || !*text || wcslen(text)!=WindowsGetStringLen(format)) return E_INVALIDARG;
    if (wcschr(text,'{'))
    {
        if (wcslen(text)>=ARRAY_SIZE(f->pattern)) return E_INVALIDARG;
        wcscpy(f->pattern,text);
        return render_pattern(f,NULL,NULL);
    }
    if (wcslen(text)>=ARRAY_SIZE(copy)) return E_INVALIDARG;
    wcscpy(copy,text);
    for (word=wcstok(copy,L" ",&next); word; word=wcstok(NULL,L" ",&next))
    {
        if (!wcscmp(word,L"shortdate") || !wcscmp(word,L"longdate"))
        {
            if (*date) return E_INVALIDARG;
            if (!GetLocaleInfoEx(f->locale,!wcscmp(word,L"shortdate")?LOCALE_SSHORTDATE:LOCALE_SLONGDATE,date,ARRAY_SIZE(date))) return HRESULT_FROM_WIN32(GetLastError());
        }
        else if (!wcscmp(word,L"shorttime") || !wcscmp(word,L"longtime"))
        {
            if (*time) return E_INVALIDARG;
            if (!GetLocaleInfoEx(f->locale,!wcscmp(word,L"shorttime")?LOCALE_SSHORTTIME:LOCALE_STIMEFORMAT,time,ARRAY_SIZE(time))) return HRESULT_FROM_WIN32(GetLastError());
        }
        else if (!wcscmp(word,L"year") || !wcscmp(word,L"month") || !wcscmp(word,L"day") ||
                 !wcscmp(word,L"dayofweek") || !wcscmp(word,L"hour") || !wcscmp(word,L"minute") ||
                 !wcscmp(word,L"second") || !wcsncmp(word,L"year.",5) || !wcsncmp(word,L"month.",6) ||
                 !wcsncmp(word,L"dayofweek.",10)) return E_NOTIMPL;
        else return E_INVALIDARG;
    }
    if (*date) hr=nls_pattern(date,f->pattern,FALSE);
    if (*time && SUCCEEDED(hr))
    {
        if (*f->pattern) hr=append(f->pattern,ARRAY_SIZE(f->pattern),L" ");
        if (SUCCEEDED(hr)) hr=nls_pattern(time,time_pattern,TRUE);
        if (SUCCEEDED(hr))
        {
            /* A context clock override also changes the locale's period field.
             * Preserve explicit patterns, but adapt generated shorthand patterns. */
            period=wcsstr(time_pattern,L"{period.");
            if (f->clock24 && period)
            {
                WCHAR *end=wcschr(period,'}')+1;
                if (period>time_pattern && period[-1]==' ') --period;
                else if (*end==' ') ++end;
                memmove(period,end,(wcslen(end)+1)*sizeof(WCHAR));
            }
            else if (!f->clock24 && !period)
                hr=append(time_pattern,ARRAY_SIZE(time_pattern),L" {period.abbreviated(2)}");
            if (SUCCEEDED(hr)) hr=append(f->pattern,ARRAY_SIZE(f->pattern),time_pattern);
        }
    }
    if (!*f->pattern) return E_INVALIDARG;
    return FAILED(hr) ? hr : render_pattern(f,NULL,NULL);
}
static HRESULT WINAPI formatter_query(IDateTimeFormatter *iface, REFIID iid, void **out)
{
    struct datetime_formatter *f=from_formatter(iface);
    if (!out) return E_POINTER; *out=NULL;
    if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IAgileObject) || IsEqualGUID(iid,&IID_IDateTimeFormatter)) *out=iface;
    else if (IsEqualGUID(iid,&IID_IDateTimeFormatter2)) *out=&f->IDateTimeFormatter2_iface;
    else return E_NOINTERFACE;
    IInspectable_AddRef((IInspectable*)*out); return S_OK;
}
static ULONG WINAPI formatter_addref(IDateTimeFormatter *iface)
{ return InterlockedIncrement(&from_formatter(iface)->ref); }
static ULONG WINAPI formatter_release(IDateTimeFormatter *iface)
{
    struct datetime_formatter *f=from_formatter(iface);
    ULONG ref=InterlockedDecrement(&f->ref);
    if (!ref) { WindowsDeleteString(f->template); if (f->languages) IVectorView_HSTRING_Release(f->languages); free(f); }
    return ref;
}
static HRESULT WINAPI formatter_iids(IDateTimeFormatter *iface, ULONG *count, IID **out)
{
    if (!count || !out) return E_POINTER; *count=0; *out=CoTaskMemAlloc(2*sizeof(IID));
    if (!*out) return E_OUTOFMEMORY;
    (*out)[0]=IID_IDateTimeFormatter; (*out)[1]=IID_IDateTimeFormatter2; *count=2; return S_OK;
}
static HRESULT WINAPI formatter_name(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(L"Windows.Globalization.DateTimeFormatting.DateTimeFormatter",out); }
static HRESULT WINAPI formatter_trust(IDateTimeFormatter *iface,TrustLevel *out)
{ if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI formatter_languages(IDateTimeFormatter *iface,IVectorView_HSTRING **out)
{ if (!out) return E_POINTER; *out=from_formatter(iface)->languages; IVectorView_HSTRING_AddRef(*out); return S_OK; }
static HRESULT WINAPI formatter_region(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(from_formatter(iface)->region,out); }
static HRESULT WINAPI formatter_calendar(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(L"GregorianCalendar",out); }
static HRESULT WINAPI formatter_clock(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(from_formatter(iface)->clock24?L"24HourClock":L"12HourClock",out); }
static HRESULT WINAPI formatter_numerals(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(L"Latn",out); }
static HRESULT WINAPI formatter_set_numerals(IDateTimeFormatter *iface,HSTRING value)
{ return !wcscmp(WindowsGetStringRawBuffer(value,NULL),L"Latn") ? S_OK : E_NOTIMPL; }
static HRESULT WINAPI formatter_patterns(IDateTimeFormatter *iface,IVectorView_HSTRING **out)
{
    HSTRING value; HRESULT hr;
    if (!out) return E_POINTER; *out=NULL;
    if (FAILED(hr=string_value(from_formatter(iface)->pattern,&value))) return hr;
    hr=hstring_vector_create(&value,1,out); if (FAILED(hr)) WindowsDeleteString(value); return hr;
}
static HRESULT WINAPI formatter_template(IDateTimeFormatter *iface,HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(from_formatter(iface)->template,out); }
static HRESULT format_value(struct datetime_formatter *f, DateTime value, const WCHAR *zone, HSTRING *out)
{
    FILETIME ft; SYSTEMTIME utc, st; DYNAMIC_TIME_ZONE_INFORMATION info;
    TIME_ZONE_INFORMATION annual;
    DWORD i, status;
    if (!out) return E_POINTER; *out=NULL;
    if (value.UniversalTime<0) return E_INVALIDARG;
    ft.dwLowDateTime=(DWORD)value.UniversalTime; ft.dwHighDateTime=(DWORD)((ULONGLONG)value.UniversalTime>>32);
    if (!FileTimeToSystemTime(&ft,&utc)) return E_INVALIDARG;
    if (!zone)
    {
        if (GetDynamicTimeZoneInformation(&info) == TIME_ZONE_ID_INVALID ||
            !GetTimeZoneInformationForYear(utc.wYear,&info,&annual) ||
            !SystemTimeToTzSpecificLocalTime(&annual,&utc,&st)) return HRESULT_FROM_WIN32(GetLastError());
    }
    else if (!wcscmp(zone,L"UTC")) st=utc;
    else
    {
        for (i=0; (status=EnumDynamicTimeZoneInformation(i,&info))==ERROR_SUCCESS; ++i)
            if (!wcscmp(zone,info.TimeZoneKeyName)) break;
        if (status!=ERROR_SUCCESS) return E_INVALIDARG;
        if (!GetTimeZoneInformationForYear(utc.wYear,&info,&annual) || !SystemTimeToTzSpecificLocalTime(&annual,&utc,&st)) return HRESULT_FROM_WIN32(GetLastError());
    }
    /* Validation also extracts include fields at construction. Render against a
     * private copy so agile formatting never mutates the shared formatter. */
    { struct datetime_formatter copy=*f; return render_pattern(&copy,&st,out); }
}
static HRESULT WINAPI formatter_format(IDateTimeFormatter *iface,DateTime value,HSTRING *out)
{ return format_value(from_formatter(iface),value,NULL,out); }
#define INCLUDE_FIELD(name,type,field) static HRESULT WINAPI formatter_##name(IDateTimeFormatter *iface,type *out) { if (!out) return E_POINTER; *out=from_formatter(iface)->field; return S_OK; }
INCLUDE_FIELD(year,YearFormat,year)
INCLUDE_FIELD(month,MonthFormat,month)
INCLUDE_FIELD(weekday,DayOfWeekFormat,weekday)
INCLUDE_FIELD(day,DayFormat,day)
INCLUDE_FIELD(hour,HourFormat,hour)
INCLUDE_FIELD(minute,MinuteFormat,minute)
INCLUDE_FIELD(second,SecondFormat,second)
static HRESULT WINAPI formatter_language(IDateTimeFormatter *iface,HSTRING *out)
{ return string_value(from_formatter(iface)->locale,out); }
static const IDateTimeFormatterVtbl formatter_vtbl={formatter_query,formatter_addref,formatter_release,formatter_iids,formatter_name,formatter_trust,formatter_languages,formatter_region,formatter_calendar,formatter_clock,formatter_numerals,formatter_set_numerals,formatter_patterns,formatter_template,formatter_format,formatter_year,formatter_month,formatter_weekday,formatter_day,formatter_hour,formatter_minute,formatter_second,formatter_language,formatter_region};
DEFINE_IINSPECTABLE(formatter2,IDateTimeFormatter2,struct datetime_formatter,IDateTimeFormatter_iface)
static HRESULT WINAPI formatter2_format(IDateTimeFormatter2 *iface,DateTime value,HSTRING zone,HSTRING *out)
{ if (WindowsIsStringEmpty(zone)) { if(out)*out=NULL; return E_INVALIDARG; } return format_value(impl_from_IDateTimeFormatter2(iface),value,WindowsGetStringRawBuffer(zone,NULL),out); }
static const IDateTimeFormatter2Vtbl formatter2_vtbl={formatter2_QueryInterface,formatter2_AddRef,formatter2_Release,formatter2_GetIids,formatter2_GetRuntimeClassName,formatter2_GetTrustLevel,formatter2_format};
static HRESULT formatter_create(HSTRING format,IIterable_HSTRING *languages,HSTRING region,HSTRING calendar,HSTRING clock,IDateTimeFormatter **out)
{
    struct datetime_formatter *f; IIterator_HSTRING *iterator=NULL;
    HSTRING *values=NULL, language=NULL; UINT32 count=0,capacity=0; boolean has=FALSE;
    HRESULT hr=S_OK; WCHAR hour[4]; const WCHAR *text;
    if (!out) return E_POINTER; *out=NULL;
    TRACE("template %s, languages %p.\n", debugstr_hstring(format), languages);
    if (!(f=calloc(1,sizeof(*f)))) return E_OUTOFMEMORY;
    f->IDateTimeFormatter_iface.lpVtbl=&formatter_vtbl; f->IDateTimeFormatter2_iface.lpVtbl=&formatter2_vtbl; f->ref=1;
    if (languages)
    {
        hr=IIterable_HSTRING_First(languages,&iterator);
        if (SUCCEEDED(hr)) hr=IIterator_HSTRING_get_HasCurrent(iterator,&has);
        if (SUCCEEDED(hr) && !has) hr=E_INVALIDARG;
        while (SUCCEEDED(hr) && has)
        {
            hr=IIterator_HSTRING_get_Current(iterator,&language);
            if (FAILED(hr)) break;
            text=WindowsGetStringRawBuffer(language,NULL);
            if (WindowsIsStringEmpty(language) || wcslen(text)!=WindowsGetStringLen(language)) hr=E_INVALIDARG;
            if (SUCCEEDED(hr) && !count && !ResolveLocaleName(text,f->locale,ARRAY_SIZE(f->locale))) hr=E_INVALIDARG;
            if (SUCCEEDED(hr) && count==capacity)
            {
                HSTRING *next; UINT32 size=capacity?capacity*2:4;
                if (size<capacity || !(next=realloc(values,size*sizeof(*values)))) hr=E_OUTOFMEMORY;
                else { values=next; capacity=size; }
            }
            if (SUCCEEDED(hr)) { values[count++]=language; language=NULL; hr=IIterator_HSTRING_MoveNext(iterator,&has); }
        }
    }
    else
    {
        if (!GetUserDefaultLocaleName(f->locale,ARRAY_SIZE(f->locale))) hr=HRESULT_FROM_WIN32(GetLastError());
        if (SUCCEEDED(hr) && !(values=malloc(sizeof(*values)))) hr=E_OUTOFMEMORY;
        if (SUCCEEDED(hr)) { hr=string_value(f->locale,values); if (SUCCEEDED(hr)) count=1; }
    }
    if (SUCCEEDED(hr)) { hr=hstring_vector_create(values,count,&f->languages); if (SUCCEEDED(hr)) count=0; }
    WindowsDeleteString(language); if (iterator) IIterator_HSTRING_Release(iterator);
    while (count) WindowsDeleteString(values[--count]); free(values);
    if (FAILED(hr)) goto done;
    if (!GetLocaleInfoEx(f->locale,LOCALE_SISO3166CTRYNAME,f->region,ARRAY_SIZE(f->region))) { hr=HRESULT_FROM_WIN32(GetLastError()); goto done; }
    if (!WindowsIsStringEmpty(region) && wcscmp(WindowsGetStringRawBuffer(region,NULL),f->region)) { hr=E_NOTIMPL; goto done; }
    if (!WindowsIsStringEmpty(calendar) && wcscmp(WindowsGetStringRawBuffer(calendar,NULL),L"GregorianCalendar")) { hr=E_NOTIMPL; goto done; }
    if (!GetLocaleInfoEx(f->locale,LOCALE_ITIME,hour,ARRAY_SIZE(hour))) { hr=HRESULT_FROM_WIN32(GetLastError()); goto done; }
    f->clock24=hour[0]=='1';
    if (!WindowsIsStringEmpty(clock))
    {
        text=WindowsGetStringRawBuffer(clock,NULL);
        if (!wcscmp(text,L"24HourClock")) f->clock24=TRUE;
        else if (!wcscmp(text,L"12HourClock")) f->clock24=FALSE;
        else { hr=E_INVALIDARG; goto done; }
    }
    hr=WindowsDuplicateString(format,&f->template);
    if (SUCCEEDED(hr)) hr=create_pattern(f,format);
    if (SUCCEEDED(hr)) *out=&f->IDateTimeFormatter_iface;
done:
    if (FAILED(hr)) formatter_release(&f->IDateTimeFormatter_iface);
    return hr;
}
struct datetime_factory { IActivationFactory IActivationFactory_iface; IDateTimeFormatterFactory IDateTimeFormatterFactory_iface; IDateTimeFormatterStatics IDateTimeFormatterStatics_iface; };
static struct datetime_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface,REFIID iid,void **out)
{
    if (!out) return E_POINTER; *out=NULL;
    if (IsEqualGUID(iid,&IID_IUnknown)||IsEqualGUID(iid,&IID_IInspectable)||IsEqualGUID(iid,&IID_IActivationFactory)||IsEqualGUID(iid,&IID_IAgileObject)) *out=iface;
    else if (IsEqualGUID(iid,&IID_IDateTimeFormatterFactory)) *out=&factory.IDateTimeFormatterFactory_iface;
    else if (IsEqualGUID(iid,&IID_IDateTimeFormatterStatics)) *out=&factory.IDateTimeFormatterStatics_iface;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return 2; }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return 1; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface,ULONG *count,IID **out)
{
    if (!count||!out) return E_POINTER; *count=0; *out=CoTaskMemAlloc(2*sizeof(IID)); if (!*out)return E_OUTOFMEMORY;
    (*out)[0]=IID_IDateTimeFormatterFactory; (*out)[1]=IID_IDateTimeFormatterStatics; *count=2; return S_OK;
}
static HRESULT WINAPI factory_activate(IActivationFactory *iface,IInspectable **out)
{ if (!out)return E_POINTER; *out=NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface,HSTRING *out) { return formatter_name(NULL,out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface,TrustLevel *out) { return formatter_trust(NULL,out); }
static const IActivationFactoryVtbl factory_vtbl={factory_query,factory_addref,factory_release,factory_iids,factory_name,factory_trust,factory_activate};
DEFINE_IINSPECTABLE(formatter_factory,IDateTimeFormatterFactory,struct datetime_factory,IActivationFactory_iface)
static HRESULT WINAPI factory_create(IDateTimeFormatterFactory *iface,HSTRING format,IDateTimeFormatter **out)
{ return formatter_create(format,NULL,NULL,NULL,NULL,out); }
static HRESULT WINAPI factory_create_languages(IDateTimeFormatterFactory *iface,HSTRING format,IIterable_HSTRING *languages,IDateTimeFormatter **out)
{ if (!languages) { if(out)*out=NULL; return E_INVALIDARG; } return formatter_create(format,languages,NULL,NULL,NULL,out); }
static HRESULT WINAPI factory_create_context(IDateTimeFormatterFactory *iface,HSTRING format,IIterable_HSTRING *languages,HSTRING region,HSTRING calendar,HSTRING clock,IDateTimeFormatter **out)
{ if (!languages) { if(out)*out=NULL; return E_INVALIDARG; } return formatter_create(format,languages,region,calendar,clock,out); }
static HRESULT WINAPI factory_create_date(IDateTimeFormatterFactory *iface,YearFormat year,MonthFormat month,DayFormat day,DayOfWeekFormat weekday,IDateTimeFormatter **out)
{ if (!out)return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_create_time(IDateTimeFormatterFactory *iface,HourFormat hour,MinuteFormat minute,SecondFormat second,IDateTimeFormatter **out)
{ if (!out)return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_create_datetime_languages(IDateTimeFormatterFactory *iface,YearFormat year,MonthFormat month,DayFormat day,DayOfWeekFormat weekday,HourFormat hour,MinuteFormat minute,SecondFormat second,IIterable_HSTRING *languages,IDateTimeFormatter **out)
{ if (!out)return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_create_datetime_context(IDateTimeFormatterFactory *iface,YearFormat year,MonthFormat month,DayFormat day,DayOfWeekFormat weekday,HourFormat hour,MinuteFormat minute,SecondFormat second,IIterable_HSTRING *languages,HSTRING region,HSTRING calendar,HSTRING clock,IDateTimeFormatter **out)
{ if (!out)return E_POINTER; *out=NULL; return E_NOTIMPL; }
static const IDateTimeFormatterFactoryVtbl factory_create_vtbl={formatter_factory_QueryInterface,formatter_factory_AddRef,formatter_factory_Release,formatter_factory_GetIids,formatter_factory_GetRuntimeClassName,formatter_factory_GetTrustLevel,factory_create,factory_create_languages,factory_create_context,factory_create_date,factory_create_time,factory_create_datetime_languages,factory_create_datetime_context};
DEFINE_IINSPECTABLE(formatter_statics,IDateTimeFormatterStatics,struct datetime_factory,IActivationFactory_iface)
static HRESULT static_create(const WCHAR *text,IDateTimeFormatter **out)
{ HSTRING value; HRESULT hr=string_value(text,&value); if(SUCCEEDED(hr)) {hr=formatter_create(value,NULL,NULL,NULL,NULL,out);WindowsDeleteString(value);} return hr; }
static HRESULT WINAPI statics_longdate(IDateTimeFormatterStatics *iface,IDateTimeFormatter **out) { return static_create(L"longdate",out); }
static HRESULT WINAPI statics_longtime(IDateTimeFormatterStatics *iface,IDateTimeFormatter **out) { return static_create(L"longtime",out); }
static HRESULT WINAPI statics_shortdate(IDateTimeFormatterStatics *iface,IDateTimeFormatter **out) { return static_create(L"shortdate",out); }
static HRESULT WINAPI statics_shorttime(IDateTimeFormatterStatics *iface,IDateTimeFormatter **out) { return static_create(L"shorttime",out); }
static const IDateTimeFormatterStaticsVtbl statics_vtbl={formatter_statics_QueryInterface,formatter_statics_AddRef,formatter_statics_Release,formatter_statics_GetIids,formatter_statics_GetRuntimeClassName,formatter_statics_GetTrustLevel,statics_longdate,statics_longtime,statics_shortdate,statics_shorttime};
static struct datetime_factory factory={{&factory_vtbl},{&factory_create_vtbl},{&statics_vtbl}};
IActivationFactory *datetime_formatter_factory=&factory.IActivationFactory_iface;
