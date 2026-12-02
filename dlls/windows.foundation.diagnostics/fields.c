/* LoggingFields storage for diagnostic channels. */
#include <stdlib.h>
#include <stdarg.h>
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "activation.h"
#include "wine/debug.h"
static const GUID fields_iid = {0xd7f6b7af,0x762d,0x4579,{0x83,0xbd,0x52,0xc2,0x3b,0xc3,0x33,0xbc}};
enum field_kind { FIELD_INT32, FIELD_UINT16, FIELD_INT64, FIELD_STRING, FIELD_BOOLEAN, FIELD_DOUBLE, FIELD_STRUCT, FIELD_EMPTY };
union field_value { INT64 integer; double real; };
struct field { struct field *next, *parent; HSTRING name, text; union field_value value; enum field_kind kind; };
struct fields { IInspectable iface; LONG ref; SRWLOCK lock; struct field *head, *current; };
static struct fields *from_fields(IInspectable *iface) { return CONTAINING_RECORD(iface, struct fields, iface); }
static HRESULT WINAPI fields_query(IInspectable *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &fields_iid)) return E_NOINTERFACE; *out = iface; IInspectable_AddRef(iface); return S_OK; }
static ULONG WINAPI fields_addref(IInspectable *iface) { return InterlockedIncrement(&from_fields(iface)->ref); }
static void clear_fields(struct fields *f) { struct field *field, *next; for (field = f->head; field; field = next) { next = field->next; WindowsDeleteString(field->name); WindowsDeleteString(field->text); free(field); } f->head = f->current = NULL; }
static ULONG WINAPI fields_release(IInspectable *iface) { struct fields *f = from_fields(iface); ULONG ref = InterlockedDecrement(&f->ref); if (!ref) { clear_fields(f); free(f); } return ref; }
static HRESULT WINAPI fields_iids(IInspectable *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI fields_name(IInspectable *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.Foundation.Diagnostics.LoggingFields"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI fields_trust(IInspectable *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI fields_clear(IInspectable *iface) { struct fields *f = from_fields(iface); AcquireSRWLockExclusive(&f->lock); clear_fields(f); ReleaseSRWLockExclusive(&f->lock); return S_OK; }
static HRESULT WINAPI unimplemented(IInspectable *iface) { return E_NOTIMPL; }
static HRESULT WINAPI fields_begin_struct(IInspectable *iface, HSTRING name)
{
    struct fields *f = from_fields(iface);
    struct field *field;
    HRESULT hr;

    if (!name || !WindowsGetStringLen(name)) return E_INVALIDARG;
    if (!(field = calloc(1, sizeof(*field)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(name, &field->name)))
    {
        free(field);
        return hr;
    }
    field->kind = FIELD_STRUCT;
    AcquireSRWLockExclusive(&f->lock);
    field->parent = f->current;
    field->next = f->head;
    f->head = f->current = field;
    ReleaseSRWLockExclusive(&f->lock);
    return S_OK;
}

static HRESULT WINAPI fields_end_struct(IInspectable *iface)
{
    struct fields *f = from_fields(iface);
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&f->lock);
    if (f->current) f->current = f->current->parent;
    else hr = E_ILLEGAL_METHOD_CALL;
    ReleaseSRWLockExclusive(&f->lock);
    return hr;
}
static HRESULT add_field(IInspectable *iface, HSTRING name, HSTRING text, union field_value value, enum field_kind kind)
{
    struct fields *f = from_fields(iface); struct field *field; HRESULT hr;
    if (!name || !WindowsGetStringLen(name)) return E_INVALIDARG;
    if (!(field = calloc(1, sizeof(*field)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(name, &field->name))) { free(field); return hr; }
    if (kind == FIELD_STRING && FAILED(hr = WindowsDuplicateString(text, &field->text))) { WindowsDeleteString(field->name); free(field); return hr; }
    field->value = value; field->kind = kind;
    AcquireSRWLockExclusive(&f->lock); field->parent = f->current; field->next = f->head; f->head = field; ReleaseSRWLockExclusive(&f->lock); return S_OK;
}
static HRESULT WINAPI fields_add_empty(IInspectable *iface, HSTRING name)
{
    return add_field(iface, name, NULL, (union field_value){0}, FIELD_EMPTY);
}
static HRESULT WINAPI fields_add_uint16(IInspectable *iface, HSTRING name, UINT16 value) { return add_field(iface, name, NULL, (union field_value){.integer = value}, FIELD_UINT16); }
static HRESULT WINAPI fields_add_int32(IInspectable *iface, HSTRING name, INT32 value) { return add_field(iface, name, NULL, (union field_value){.integer = value}, FIELD_INT32); }
static HRESULT WINAPI fields_add_int64(IInspectable *iface, HSTRING name, INT64 value) { return add_field(iface, name, NULL, (union field_value){.integer = value}, FIELD_INT64); }
static HRESULT WINAPI fields_add_string(IInspectable *iface, HSTRING name, HSTRING value) { return add_field(iface, name, value, (union field_value){0}, FIELD_STRING); }
static HRESULT WINAPI fields_add_boolean(IInspectable *iface, HSTRING name, boolean value)
{
    return add_field(iface, name, NULL, (union field_value){.integer = !!value}, FIELD_BOOLEAN);
}
static HRESULT WINAPI fields_add_double(IInspectable *iface, HSTRING name, double value)
{
    return add_field(iface, name, NULL, (union field_value){.real = value}, FIELD_DOUBLE);
}
static const struct { IInspectableVtbl inspectable; void *methods[115]; } fields_vtbl = {
    {fields_query, fields_addref, fields_release, fields_iids, fields_name, fields_trust},
    {[0] = (void *)fields_clear, [1] = (void *)fields_begin_struct, [2] = (void *)unimplemented,
     [3] = (void *)fields_end_struct, [4] = (void *)fields_add_empty, [5 ... 18] = (void *)unimplemented,
     [19] = (void *)fields_add_uint16, [20 ... 24] = (void *)unimplemented, [25] = (void *)fields_add_int32,
     [26 ... 36] = (void *)unimplemented, [37] = (void *)fields_add_int64,
     [38 ... 54] = (void *)unimplemented, [55] = (void *)fields_add_double,
     [56 ... 66] = (void *)unimplemented, [67] = (void *)fields_add_boolean, [68 ... 72] = (void *)unimplemented,
     [73] = (void *)fields_add_string, [74 ... 114] = (void *)unimplemented}
};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory) && !IsEqualGUID(iid, &IID_IAgileObject)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return fields_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return fields_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return fields_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { struct fields *f; if (!out) return E_POINTER; *out = NULL; if (!(f = calloc(1, sizeof(*f)))) return E_OUTOFMEMORY; f->iface.lpVtbl = &fields_vtbl.inspectable; f->ref = 1; InitializeSRWLock(&f->lock); *out = &f->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
HRESULT logging_fields_factory(HSTRING name, IActivationFactory **out) { if (wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Windows.Foundation.Diagnostics.LoggingFields")) return CLASS_E_CLASSNOTAVAILABLE; *out = &factory; return S_OK; }
