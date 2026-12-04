/* Public StorageFile factory and async read. SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#include "initguid.h"
#include "roapi.h"
#include "appmodel.h"
#include "winstring.h"
#include "windows.storage.h"
#include "windows.storage.streams.h"
#include "../fileio.h"
#include "wine/test.h"
static DWORD WINAPI check_apartment_stream(void *arg)
{
    IInputStream *input = NULL;
    IRandomAccessStream *random = NULL;
    UINT64 size = 0;
    HRESULT hr = RoInitialize(RO_INIT_SINGLETHREADED);
    ok(SUCCEEDED(hr), "Worker apartment: %#lx\n", hr);
    hr = CoGetInterfaceAndReleaseStream(arg, &IID_IInputStream, (void **)&input);
    ok(hr == S_OK && input, "Unmarshal input in another apartment: %#lx\n", hr);
    if (input)
    {
        hr = IInputStream_QueryInterface(input, &IID_IRandomAccessStream, (void **)&random);
        ok(hr == S_OK && random, "Cross-apartment random access: %#lx\n", hr);
        if (random)
        {
            hr = IRandomAccessStream_get_Size(random, &size);
            ok(hr == S_OK && size, "Cross-apartment stream data: %#lx\n", hr);
            IRandomAccessStream_Release(random);
        }
        IInputStream_Release(input);
    }
    RoUninitialize();
    return 0;
}
static void wait_async(IUnknown *operation)
{
    IAsyncInfo *info = NULL;
    AsyncStatus status = Started;
    int i;
    IUnknown_QueryInterface(operation, &IID_IAsyncInfo, (void **)&info);
    ok(info != NULL, "Missing IAsyncInfo\n");
    if (!info) return;
    for (i = 0; i < 500 && status == Started; i++) { IAsyncInfo_get_Status(info, &status); if (status == Started) Sleep(10); }
    ok(status != Started, "Async operation timed out\n");
    IAsyncInfo_Release(info);
}
START_TEST(file)
{
    static const WCHAR class_name[] = L"Windows.Storage.StorageFile";
    IStorageFileStatics *statics = NULL;
    IAsyncOperation_StorageFile *operation;
    IAsyncOperation_IRandomAccessStream *open;
    IStorageFile *file;
    IRandomAccessStream *stream;
    WCHAR path[32768];
    HSTRING name;
    UINT64 size;
    HRESULT hr;
    RoInitialize(RO_INIT_MULTITHREADED);
    WindowsCreateString(class_name, ARRAY_SIZE(class_name) - 1, &name);
    hr = RoGetActivationFactory(name, &IID_IStorageFileStatics, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "StorageFile activation: %#lx\n", hr);
    if (FAILED(hr)) goto done;
    GetModuleFileNameW(NULL, path, ARRAY_SIZE(path));
    WindowsCreateString(path, wcslen(path), &name);
    hr = IStorageFileStatics_GetFileFromPathAsync(statics, name, &operation);
    WindowsDeleteString(name);
    ok(hr == S_OK, "GetFileFromPathAsync: %#lx\n", hr);
    if (FAILED(hr)) goto done;
    wait_async((IUnknown *)operation);
    hr = IAsyncOperation_StorageFile_GetResults(operation, &file);
    ok(hr == S_OK && file, "File result: %#lx\n", hr);
    IAsyncOperation_StorageFile_Release(operation);
    if (FAILED(hr)) goto done;
    hr = IStorageFile_OpenAsync(file, FileAccessMode_Read, &open);
    ok(hr == S_OK, "OpenAsync: %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        wait_async((IUnknown *)open);
        hr = IAsyncOperation_IRandomAccessStream_GetResults(open, &stream);
        ok(hr == S_OK && stream, "Stream result: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IRandomAccessStream_get_Size(stream, &size);
            ok(hr == S_OK && size > 0, "Stream size: %#lx, %I64u\n", hr, size);
            {
                IUnknown *agile = NULL;
                IInputStream *input = NULL;
                hr = IRandomAccessStream_QueryInterface(stream, &IID_IAgileObject, (void **)&agile);
                ok(hr == S_OK && agile, "File stream must survive apartment handoff: %#lx\n", hr);
                if (agile) IUnknown_Release(agile);
                hr = IRandomAccessStream_QueryInterface(stream, &IID_IInputStream, (void **)&input);
                ok(hr == S_OK && input, "File input interface: %#lx\n", hr);
                if (input)
                {
                    agile = NULL;
                    hr = IInputStream_QueryInterface(input, &IID_IAgileObject, (void **)&agile);
                    ok(hr == S_OK && agile, "Input identity must be agile: %#lx\n", hr);
                    if (agile) IUnknown_Release(agile);
                    {
                        IStream *marshaled = NULL;
                        HANDLE thread;
                        hr = CoMarshalInterThreadInterfaceInStream(&IID_IInputStream, (IUnknown *)input, &marshaled);
                        ok(hr == S_OK, "Marshal file input: %#lx\n", hr);
                        if (SUCCEEDED(hr))
                        {
                            thread = CreateThread(NULL, 0, check_apartment_stream, marshaled, 0, NULL);
                            ok(thread != NULL, "Create apartment worker\n");
                            if (thread)
                            {
                                ok(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0, "Apartment worker timed out\n");
                                CloseHandle(thread);
                            }
                            else IStream_Release(marshaled);
                        }
                    }
                    IInputStream_Release(input);
                }
            }
            IRandomAccessStream_Release(stream);
        }
        IAsyncOperation_IRandomAccessStream_Release(open);
    }
    {
        IRandomAccessStreamReference *reference = NULL;
        IAsyncOperation_IRandomAccessStreamWithContentType *read_operation;
        IRandomAccessStreamWithContentType *read_stream = NULL;
        hr = IStorageFile_QueryInterface(file, &IID_IRandomAccessStreamReference, (void **)&reference);
        ok(hr == S_OK && reference, "File stream reference: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IRandomAccessStreamReference_OpenReadAsync(reference, &read_operation);
            ok(hr == S_OK, "OpenReadAsync: %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                wait_async((IUnknown *)read_operation);
                hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults(read_operation, &read_stream);
                ok(hr == S_OK && read_stream, "OpenRead result: %#lx\n", hr);
                if (read_stream) IRandomAccessStreamWithContentType_Release(read_stream);
                IAsyncOperation_IRandomAccessStreamWithContentType_Release(read_operation);
            }
            IRandomAccessStreamReference_Release(reference);
        }
    }
    {
        static const WCHAR uri_class[] = L"Windows.Foundation.Uri";
        static const WCHAR app_uri[] = L"ms-appx:///storage-file-test.exe";
        IUriRuntimeClassFactory *uri_factory = NULL;
        IUriRuntimeClass *uri = NULL;
        IStorageFile *uri_file = NULL;
        UINT32 package_length = 0;
        if (GetCurrentPackagePath(&package_length, NULL) != ERROR_INSUFFICIENT_BUFFER)
        {
            win_skip("App URI requires the synthetic package fixture\n");
            goto no_package_uri;
        }
        WindowsCreateString(uri_class, ARRAY_SIZE(uri_class) - 1, &name);
        hr = RoGetActivationFactory(name, &IID_IUriRuntimeClassFactory, (void **)&uri_factory);
        WindowsDeleteString(name);
        ok(hr == S_OK, "Uri factory: %#lx\n", hr);
        if (SUCCEEDED(hr))
        {
            WindowsCreateString(app_uri, ARRAY_SIZE(app_uri) - 1, &name);
            hr = IUriRuntimeClassFactory_CreateUri(uri_factory, name, &uri);
            WindowsDeleteString(name);
            ok(hr == S_OK, "CreateUri: %#lx\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IStorageFileStatics_GetFileFromApplicationUriAsync(statics, uri, &operation);
                ok(hr == S_OK && operation, "App URI file: %#lx\n", hr);
                if (SUCCEEDED(hr))
                {
                    wait_async((IUnknown *)operation);
                    hr = IAsyncOperation_StorageFile_GetResults(operation, &uri_file);
                    ok(hr == S_OK && uri_file, "App URI result: %#lx\n", hr);
                    if (uri_file) IStorageFile_Release(uri_file);
                    IAsyncOperation_StorageFile_Release(operation);
                }
                IUriRuntimeClass_Release(uri);
            }
            {
                static const WCHAR *invalid[] = {L"ms-appx:///../outside", L"ms-appx:///%2e%2e/outside",
                    L"ms-appx://other-package/file", L"https://example.invalid/file", L"ms-appx:///file?query"};
                unsigned int i;
                for (i = 0; i < ARRAY_SIZE(invalid); i++)
                {
                    WindowsCreateString(invalid[i], wcslen(invalid[i]), &name);
                    hr = IUriRuntimeClassFactory_CreateUri(uri_factory, name, &uri);
                    WindowsDeleteString(name);
                    ok(hr == S_OK, "Create invalid app URI %u: %#lx\n", i, hr);
                    if (SUCCEEDED(hr))
                    {
                        operation = (void *)0xdeadbeef;
                        hr = IStorageFileStatics_GetFileFromApplicationUriAsync(statics, uri, &operation);
                        ok(hr == E_INVALIDARG && !operation, "Reject unsupported app URI %u: %#lx\n", i, hr);
                        IUriRuntimeClass_Release(uri);
                    }
                }
            }
            IUriRuntimeClassFactory_Release(uri_factory);
        }
    }
no_package_uri:
    IStorageFile_Release(file);
done:
    if (statics) IStorageFileStatics_Release(statics);
    RoUninitialize();
}
