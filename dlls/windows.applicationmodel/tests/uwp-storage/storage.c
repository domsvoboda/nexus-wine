/* Focused package storage and FileIO integration check. */
#define COBJMACROS
#include <stdio.h>
#include <string.h>
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "initguid.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#include "windows.applicationmodel.h"
#include "windows.storage.h"
#include "windows.storage.streams.h"
#include "fileio.h"
#include "robuffer.h"

static int failures;
#define CHECK(condition, message) do { if (!(condition)) { puts("FAIL: " message); ++failures; } } while (0)
static HRESULT wait_async(IUnknown *operation)
{
    IAsyncInfo *info;
    AsyncStatus status = Started;
    HRESULT hr;
    unsigned int i;
    if (FAILED(hr = IUnknown_QueryInterface(operation, &IID_IAsyncInfo, (void **)&info))) return hr;
    for (i = 0; i < 500 && status == Started; ++i)
    {
        if (FAILED(hr = IAsyncInfo_get_Status(info, &status))) break;
        if (status == Started) Sleep(10);
    }
    if (SUCCEEDED(hr) && status == Error) IAsyncInfo_get_ErrorCode(info, &hr);
    else if (SUCCEEDED(hr) && status != Completed) hr = E_FAIL;
    IAsyncInfo_Release(info);
    return hr;
}
int main(void)
{
    static const BYTE expected[] = {'a','s','s','e','t',0,'b','y','t','e','s',255};
    IAsyncOperation_StorageFile *file_op;
    IAsyncOperation_IBuffer *buffer_op;
    IPackageStatics *package_statics;
    IFileIOStatics *fileio;
    IBufferByteAccess *access;
    IStorageFolder *folder;
    IStorageFile *file;
    IPackage *package;
    IBuffer *buffer;
    HSTRING name;
    BYTE *data;
    UINT32 length;
    HRESULT hr;

    hr = RoInitialize(RO_INIT_MULTITHREADED); CHECK(SUCCEEDED(hr), "RoInitialize");
    WindowsCreateString(L"Windows.ApplicationModel.Package", 32, &name);
    hr = RoGetActivationFactory(name, &IID_IPackageStatics, (void **)&package_statics);
    WindowsDeleteString(name); CHECK(SUCCEEDED(hr), "Package factory"); if (FAILED(hr)) return 1;
    hr = IPackageStatics_get_Current(package_statics, &package); CHECK(SUCCEEDED(hr), "Package.Current");
    if (FAILED(hr)) return 1;
    hr = IPackage_get_InstalledLocation(package, &folder); CHECK(SUCCEEDED(hr), "InstalledLocation");
    if (FAILED(hr)) return 1;
    WindowsCreateString(L"nested\\data.bin", 15, &name);
    hr = IStorageFolder_GetFileAsync(folder, name, &file_op); WindowsDeleteString(name);
    CHECK(SUCCEEDED(hr), "GetFileAsync"); if (FAILED(hr)) return 1;
    hr = wait_async((IUnknown *)file_op); CHECK(SUCCEEDED(hr), "GetFileAsync completion");
    if (FAILED(hr)) return 1;
    hr = IAsyncOperation_StorageFile_GetResults(file_op, &file); CHECK(SUCCEEDED(hr), "GetFileAsync result");
    IAsyncOperation_StorageFile_Release(file_op); if (FAILED(hr)) return 1;
    WindowsCreateString(L"Windows.Storage.FileIO", 22, &name);
    hr = RoGetActivationFactory(name, &IID_IFileIOStatics, (void **)&fileio);
    WindowsDeleteString(name); CHECK(SUCCEEDED(hr), "FileIO factory"); if (FAILED(hr)) return 1;
    hr = IFileIOStatics_ReadBufferAsync(fileio, file, &buffer_op); CHECK(SUCCEEDED(hr), "ReadBufferAsync");
    if (FAILED(hr)) return 1;
    hr = wait_async((IUnknown *)buffer_op); CHECK(SUCCEEDED(hr), "ReadBufferAsync completion");
    if (FAILED(hr)) return 1;
    hr = IAsyncOperation_IBuffer_GetResults(buffer_op, &buffer); CHECK(SUCCEEDED(hr), "ReadBufferAsync result");
    IAsyncOperation_IBuffer_Release(buffer_op); if (FAILED(hr)) return 1;
    hr = IBuffer_get_Length(buffer, &length); CHECK(SUCCEEDED(hr) && length == sizeof(expected), "Buffer length");
    hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access); CHECK(SUCCEEDED(hr), "Buffer byte access");
    if (SUCCEEDED(hr))
    {
        hr = IBufferByteAccess_Buffer(access, &data);
        CHECK(SUCCEEDED(hr) && length == sizeof(expected) && !memcmp(data, expected, sizeof(expected)), "Buffer contents");
        IBufferByteAccess_Release(access);
    }
    IBuffer_Release(buffer); IFileIOStatics_Release(fileio); IStorageFile_Release(file);
    WindowsCreateString(L"missing.bin", 11, &name);
    hr = IStorageFolder_GetFileAsync(folder, name, &file_op); WindowsDeleteString(name);
    CHECK(SUCCEEDED(hr), "Missing file operation");
    if (SUCCEEDED(hr)) { hr = wait_async((IUnknown *)file_op); CHECK(hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), "Missing file error"); IAsyncOperation_StorageFile_Release(file_op); }
    WindowsCreateString(L"..\\outside.bin", 14, &name);
    file_op = (void *)0xdeadbeef;
    hr = IStorageFolder_GetFileAsync(folder, name, &file_op); WindowsDeleteString(name);
    CHECK(hr == E_INVALIDARG && !file_op, "Parent traversal rejected");
    {
        static const WCHAR embedded[] = {'n','e','s','t','e','d',0,'x'};
        WindowsCreateString(embedded, sizeof(embedded) / sizeof(embedded[0]), &name);
        file_op = (void *)0xdeadbeef;
        hr = IStorageFolder_GetFileAsync(folder, name, &file_op); WindowsDeleteString(name);
        CHECK(hr == E_INVALIDARG && !file_op, "Embedded null rejected");
    }
    IStorageFolder_Release(folder); IPackage_Release(package); IPackageStatics_Release(package_statics); RoUninitialize();
    if (!failures) puts("Package storage: all checks passed");
    return failures ? 1 : 0;
}
