/* ResourceContext activation and locale behavior. */
#define COBJMACROS
#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "initguid.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Wine_Resources
#include "../resources_private.h"
#include "wine/test.h"

START_TEST(context)
{
    static const WCHAR class_name[] = L"Windows.ApplicationModel.Resources.Core.ResourceContext";
    IResourceContextStatics2 *statics = NULL;
    IResourceContext *context = NULL;
    IObservableMap_HSTRING_HSTRING *qualifiers = NULL;
    IMap_HSTRING_HSTRING *map = NULL;
    IVectorView_HSTRING *languages = NULL;
    WCHAR expected[LOCALE_NAME_MAX_LENGTH];
    HSTRING name, key, value;
    UINT32 size;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED);
    ok(hr == S_OK, "RoInitialize returned %#lx\n", hr);
    WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name);
    hr = RoGetActivationFactory(name, &IID_IResourceContextStatics2, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "ResourceContext activation returned %#lx\n", hr);
    if (FAILED(hr)) goto done;
    hr = IResourceContextStatics2_GetForCurrentView(statics, &context);
    ok(hr == S_OK && context, "GetForCurrentView returned %#lx, %p\n", hr, context);
    if (FAILED(hr)) goto done;
    hr = IResourceContext_get_Languages(context, &languages);
    ok(hr == S_OK && languages, "Languages returned %#lx, %p\n", hr, languages);
    if (SUCCEEDED(hr))
    {
        hr = IVectorView_HSTRING_get_Size(languages, &size);
        ok(hr == S_OK && size, "Languages size returned %#lx, %u\n", hr, size);
        IVectorView_HSTRING_Release(languages);
    }
    hr = IResourceContext_get_QualifierValues(context, &qualifiers);
    ok(hr == S_OK && qualifiers, "QualifierValues returned %#lx, %p\n", hr, qualifiers);
    if (FAILED(hr)) goto done;
    hr = IObservableMap_HSTRING_HSTRING_QueryInterface(qualifiers, &IID_IMap_HSTRING_HSTRING, (void **)&map);
    ok(hr == S_OK, "QueryInterface(IMap) returned %#lx\n", hr);
    if (FAILED(hr)) goto done;
    WindowsCreateString(L"Language", 8, &key);
    hr = IMap_HSTRING_HSTRING_Lookup(map, key, &value);
    ok(hr == S_OK, "Language lookup returned %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        GetUserDefaultLocaleName(expected, ARRAY_SIZE(expected));
        ok(!wcscmp(WindowsGetStringRawBuffer(value, NULL), expected), "unexpected language %s\n",
           wine_dbgstr_hstring(value));
        WindowsDeleteString(value);
    }
    WindowsDeleteString(key);
done:
    if (map) IMap_HSTRING_HSTRING_Release(map);
    if (qualifiers) IObservableMap_HSTRING_HSTRING_Release(qualifiers);
    if (context) IResourceContext_Release(context);
    if (statics) IResourceContextStatics2_Release(statics);
    RoUninitialize();
}
