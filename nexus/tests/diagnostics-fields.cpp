/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Account-free tests of the public LoggingFields structured-field ABI.
 */
#include <initguid.h>
#include <windows.h>
#include <activation.h>
#include <roapi.h>
#include <winstring.h>
#include <cstdio>
#include <cwchar>

struct Fields : IInspectable
{
    virtual HRESULT STDMETHODCALLTYPE Clear() = 0;
    virtual HRESULT STDMETHODCALLTYPE BeginStruct(HSTRING) = 0;
    virtual HRESULT STDMETHODCALLTYPE BeginStructWithTags(HSTRING, INT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE EndStruct() = 0;
    virtual HRESULT STDMETHODCALLTYPE AddEmpty(HSTRING) = 0;
};

static const GUID fields_iid = {0xd7f6b7af,0x762d,0x4579,{0x83,0xbd,0x52,0xc2,0x3b,0xc3,0x33,0xbc}};
static unsigned int checks, failures;
#define CHECK(expr) do { ++checks; if (!(expr)) { ++failures; printf("FAIL line %u\n", __LINE__); } } while (0)

int main()
{
    const WCHAR *class_name = L"Windows.Foundation.Diagnostics.LoggingFields";
    IInspectable *object = nullptr;
    Fields *fields = nullptr;
    HSTRING runtime = nullptr, name = nullptr;

    CHECK(RoInitialize(RO_INIT_MULTITHREADED) == S_OK);
    CHECK(WindowsCreateString(class_name, wcslen(class_name), &runtime) == S_OK);
    CHECK(WindowsCreateString(L"Nested", 6, &name) == S_OK);
    CHECK(RoActivateInstance(runtime, &object) == S_OK && object);
    if (!object) return 1;
    CHECK(object->QueryInterface(fields_iid, (void **)&fields) == S_OK && fields);
    object->Release();
    if (!fields) return 1;

    /* ILoggingFields.AddUInt16, slot 19 after IInspectable in the SDK ABI. */
    typedef HRESULT (STDMETHODCALLTYPE *AddUInt16)(Fields *, HSTRING, UINT16);
    AddUInt16 add_uint16 = reinterpret_cast<AddUInt16>((*reinterpret_cast<void ***>(fields))[6 + 19]);
    typedef HRESULT (STDMETHODCALLTYPE *AddInt64)(Fields *, HSTRING, INT64);
    AddInt64 add_int64 = reinterpret_cast<AddInt64>((*reinterpret_cast<void ***>(fields))[6 + 37]);
    /* Empty PropertySet values are emitted by the Xbox SDK as AddEmpty. */
    CHECK(fields->AddEmpty(name) == S_OK);
    CHECK(fields->AddEmpty(nullptr) == E_INVALIDARG);
    CHECK(fields->BeginStruct(name) == S_OK);
    CHECK(fields->AddEmpty(name) == S_OK);
    CHECK(add_uint16(fields, name, 65535) == S_OK);
    CHECK(add_int64(fields, name, -1) == S_OK);
    CHECK(add_int64(fields, name, 0x7fffffffffffffffLL) == S_OK);
    CHECK(fields->BeginStruct(name) == S_OK);
    CHECK(fields->EndStruct() == S_OK);
    CHECK(fields->EndStruct() == S_OK);
    CHECK(fields->BeginStruct(name) == S_OK);
    CHECK(fields->Clear() == S_OK);
    CHECK(fields->BeginStruct(name) == S_OK);
    CHECK(fields->EndStruct() == S_OK);
    CHECK(fields->Clear() == S_OK);
    CHECK(fields->AddEmpty(name) == S_OK);
    CHECK(fields->Clear() == S_OK);
    CHECK(fields->Release() == 0);

    WindowsDeleteString(name);
    WindowsDeleteString(runtime);
    RoUninitialize();
    printf("CHECKS %u FAILURES %u\n", checks, failures);
    return failures ? 1 : 0;
}
