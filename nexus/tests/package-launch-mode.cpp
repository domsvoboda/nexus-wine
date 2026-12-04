/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Native regression for a validated installer's process-scoped APPX mode.
 * Run from a generated layout containing this executable and AppxManifest.xml.
 */
#include <windows.h>
#include <inspectable.h>
#include <roapi.h>
#include <appmodel.h>
#include <winstring.h>
#include <bcrypt.h>
#include <cstdio>
#include <vector>
#include <string>
struct Package : IInspectable { virtual HRESULT STDMETHODCALLTYPE Id(IUnknown**)=0; };
struct Package2 : IInspectable {
 virtual HRESULT STDMETHODCALLTYPE Display(HSTRING*)=0;
 virtual HRESULT STDMETHODCALLTYPE Publisher(HSTRING*)=0;
 virtual HRESULT STDMETHODCALLTYPE Description(HSTRING*)=0;
 virtual HRESULT STDMETHODCALLTYPE Logo(IUnknown**)=0;
 virtual HRESULT STDMETHODCALLTYPE Resource(unsigned char*)=0;
 virtual HRESULT STDMETHODCALLTYPE Bundle(unsigned char*)=0;
 virtual HRESULT STDMETHODCALLTYPE Development(unsigned char*)=0;
};
struct Package4 : IInspectable { virtual HRESULT STDMETHODCALLTYPE Signature(int*)=0; };
struct Statics : IInspectable { virtual HRESULT STDMETHODCALLTYPE Current(Package**)=0; };
static const GUID statics_iid={0x4e534bdf,0x2960,0x4878,{0x97,0xa4,0x96,0x24,0xde,0xb7,0x2f,0x2d}};
static const GUID package2_iid={0xa6612fb6,0x7688,0x4ace,{0x95,0xfb,0x35,0x95,0x38,0xe7,0xaa,0x01}};
static const GUID package4_iid={0x65aed1ae,0xb95b,0x450c,{0x88,0x2b,0x62,0x55,0x18,0x7f,0x39,0x7e}};
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s hr=%08lx\n",__LINE__,#c,(unsigned long)hr); return 1; } } while(0)
int main() {
 HRESULT hr=RoInitialize(RO_INIT_MULTITHREADED); CHECK(SUCCEEDED(hr));
 HSTRING cls; const WCHAR name[]=L"Windows.ApplicationModel.Package";
 hr=WindowsCreateString(name,ARRAYSIZE(name)-1,&cls); CHECK(hr==S_OK);
 Statics *statics=nullptr; Package *p=nullptr; Package2 *p2=nullptr;
 hr=RoGetActivationFactory(cls,statics_iid,(void**)&statics);WindowsDeleteString(cls);CHECK(hr==S_OK);
 hr=statics->Current(&p);CHECK(hr==S_OK);statics->Release();
 hr=p->QueryInterface(package2_iid,(void**)&p2);CHECK(hr==S_OK);
 WCHAR root[32768],full[260],digest[65];UINT32 n=ARRAYSIZE(root);
 CHECK(GetCurrentPackagePath(&n,root)==ERROR_SUCCESS);n=ARRAYSIZE(full);CHECK(GetCurrentPackageFullName(&n,full)==ERROR_SUCCESS);
 std::wstring path=std::wstring(root)+L"\\AppxManifest.xml";
 HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);CHECK(f!=INVALID_HANDLE_VALUE);
 DWORD len=GetFileSize(f,nullptr),got;std::vector<unsigned char> bytes(len);CHECK(ReadFile(f,bytes.data(),len,&got,nullptr)&&got==len);CloseHandle(f);
 BCRYPT_ALG_HANDLE a;unsigned char hash[32];CHECK(!BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,nullptr,0));CHECK(!BCryptHash(a,nullptr,0,bytes.data(),len,hash,32));BCryptCloseAlgorithmProvider(a,0);
 for(unsigned i=0;i<32;i++)swprintf(digest+2*i,3,L"%02x",hash[i]);
 unsigned char flag=99;SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE",nullptr);
 hr=p2->Development(&flag);CHECK(hr==E_NOTIMPL&&flag==0);
 CHECK(p2->Development(nullptr)==E_INVALIDARG);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE",L"normal");
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_PACKAGE",full);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_ROOT",root);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MANIFEST_SHA256",digest);
 hr=p2->Development(&flag);CHECK(hr==S_OK&&flag==0);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE",L"development");hr=p2->Development(&flag);CHECK(hr==S_OK&&flag==1);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE",L"invalid");hr=p2->Development(&flag);CHECK(FAILED(hr)&&flag==0);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MODE",L"normal");
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_PACKAGE",L"Unrelated.Package");hr=p2->Development(&flag);CHECK(FAILED(hr)&&flag==0);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_PACKAGE",full);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_ROOT",L"Z:\\unrelated");hr=p2->Development(&flag);CHECK(FAILED(hr)&&flag==0);
 SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_ROOT",root);
 digest[0]=digest[0]==L'0'?L'1':L'0';SetEnvironmentVariableW(L"WINE_APPX_LAUNCH_MANIFEST_SHA256",digest);hr=p2->Development(&flag);CHECK(FAILED(hr)&&flag==0);
 Package4 *p4=nullptr;hr=p->QueryInterface(package4_iid,(void**)&p4);CHECK(hr==S_OK);int signature=99;
 hr=p4->Signature(&signature);CHECK(hr==E_NOTIMPL);p4->Release();
 p2->Release();p->Release();RoUninitialize();puts("PASS manifest-bound installation mode; signature origin remains unsupported");return 0;
}
