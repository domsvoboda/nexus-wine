/* Public StorageFile factory over the shared async file reader.
 * SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"
#include <wchar.h>
#include <stdlib.h>
#include "appmodel.h"
#include "shlwapi.h"
WINE_DEFAULT_DEBUG_CHANNEL(storage);
HRESULT WINAPI __wine_storage_file_from_path_async(HSTRING, IAsyncOperation_StorageFile **);

struct storage_file_factory { IActivationFactory activation; IStorageFileStatics statics; };
static struct storage_file_factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable)
        || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_IStorageFileStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.Storage.StorageFile";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl =
{factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(IStorageFileStatics *iface, REFIID iid, void **out)
{ return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(IStorageFileStatics *iface) { return 2; }
static HRESULT WINAPI statics_iids(IStorageFileStatics *iface, ULONG *count, IID **out)
{ return factory_iids(&factory.activation, count, out); }
static HRESULT WINAPI statics_name(IStorageFileStatics *iface, HSTRING *out)
{ return factory_name(&factory.activation, out); }
static HRESULT WINAPI statics_trust(IStorageFileStatics *iface, TrustLevel *out)
{ return factory_trust(&factory.activation, out); }
static HRESULT WINAPI statics_path(IStorageFileStatics *iface, HSTRING path, IAsyncOperation_StorageFile **out)
{
    UINT32 length;
    const WCHAR *name = WindowsGetStringRawBuffer(path, &length);
    if (!out) return E_POINTER;
    *out = NULL;
    if (length < 3 || wcslen(name) != length || name[1] != ':' || (name[2] != '\\' && name[2] != '/')) return E_INVALIDARG;
    TRACE("StorageFile.GetFileFromPathAsync %s\n", debugstr_hstring(path));
    return __wine_storage_file_from_path_async(path, out);
}
static HRESULT WINAPI statics_uri(IStorageFileStatics *iface, IUriRuntimeClass *uri, IAsyncOperation_StorageFile **out)
{
    HSTRING uri_path = NULL, path = NULL;
    WCHAR *decoded = NULL, *root = NULL, *full = NULL, *relative, *cursor, *end;
    const WCHAR *text;
    UINT32 root_length = 0, length;
    DWORD size;
    LONG error;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;
    if (FAILED(hr = IUriRuntimeClass_get_RawUri(uri, &uri_path))) goto done;
    text = WindowsGetStringRawBuffer(uri_path, &length);
    /* An empty authority identifies the current package. Other packages,
     * network schemes and query/fragment data are outside this path contract. */
    if (length <= 11 || length > 32767 || wcslen(text) != length ||
        _wcsnicmp(text, L"ms-appx:///", 11) || wcspbrk(text, L"?#") || wcsstr(text, L"%00"))
    { hr = E_INVALIDARG; goto done; }
    text += 11;
    length -= 11;
    if (!(decoded = wcsdup(text))) { hr = E_OUTOFMEMORY; goto done; }
    size = length + 1;
    if (FAILED(hr = UrlUnescapeW(decoded, NULL, &size, URL_UNESCAPE_INPLACE | URL_UNESCAPE_AS_UTF8))) goto done;
    relative = decoded;
    while (*relative == '/' || *relative == '\\') relative++;
    if (!*relative || wcschr(relative, ':')) { hr = E_INVALIDARG; goto done; }
    for (cursor = relative; *cursor; cursor = *end ? end + 1 : end)
    {
        end = cursor;
        while (*end && *end != '/' && *end != '\\') end++;
        if (end == cursor || (end - cursor == 1 && *cursor == '.') ||
            (end - cursor == 2 && cursor[0] == '.' && cursor[1] == '.'))
        { hr = E_INVALIDARG; goto done; }
    }
    error = GetCurrentPackagePath(&root_length, NULL);
    if (error != ERROR_INSUFFICIENT_BUFFER || !root_length || root_length > 32768)
    { hr = HRESULT_FROM_WIN32(error ? error : ERROR_INVALID_DATA); goto done; }
    if (!(root = malloc(root_length * sizeof(*root)))) { hr = E_OUTOFMEMORY; goto done; }
    if ((error = GetCurrentPackagePath(&root_length, root))) { hr = HRESULT_FROM_WIN32(error); goto done; }
    length = wcslen(root) + wcslen(relative) + 1;
    if (length > 32767) { hr = E_INVALIDARG; goto done; }
    if (!(full = malloc((length + 1) * sizeof(*full)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(full, root); wcscat(full, L"\\"); wcscat(full, relative);
    for (cursor = full; *cursor; cursor++) if (*cursor == '/') *cursor = '\\';
    hr = WindowsCreateString(full, wcslen(full), &path);
    if (SUCCEEDED(hr))
    {
        TRACE("StorageFile.GetFileFromApplicationUriAsync %s\n", debugstr_hstring(path));
        hr = __wine_storage_file_from_path_async(path, out);
    }
done:
    WindowsDeleteString(uri_path); WindowsDeleteString(path);
    free(decoded); free(root); free(full);
    return hr;
}
static HRESULT WINAPI statics_create(IStorageFileStatics *iface, HSTRING name, IStreamedFileDataRequestedHandler *callback,
    IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_replace(IStorageFileStatics *iface, IStorageFile *file, IStreamedFileDataRequestedHandler *callback,
    IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_create_uri(IStorageFileStatics *iface, HSTRING name, IUriRuntimeClass *uri,
    IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_replace_uri(IStorageFileStatics *iface, IStorageFile *file, IUriRuntimeClass *uri,
    IRandomAccessStreamReference *thumbnail, IAsyncOperation_StorageFile **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IStorageFileStaticsVtbl statics_vtbl =
{statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust,
 statics_path, statics_uri, statics_create, statics_replace, statics_create_uri, statics_replace_uri};
static struct storage_file_factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *storage_file_factory = &factory.activation;
