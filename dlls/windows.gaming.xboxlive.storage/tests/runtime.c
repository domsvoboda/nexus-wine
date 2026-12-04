/* Private legacy save ABI validation; never requests real account tickets. */
#define COBJMACROS
#include "windows.h"
#include "wine/test.h"
#include "../nexus_legacy_gamesave.h"

START_TEST(runtime)
{
    NexusLegacyGameSaveApiV1 api = {sizeof(api),1};
    int32_t (__cdecl *get_api)(uint32_t,NexusLegacyGameSaveApiV1 *);
    void *provider = (void *)0xdeadbeef, *data = (void *)0xdeadbeef;
    HMODULE module;
    uint32_t size = 123;
    int64_t quota = 123;
    HRESULT hr;
    module=LoadLibraryExW(L"xgameruntime.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!module) {win_skip("Nexus runtime is not installed.\n");return;}
    get_api=(void *)GetProcAddress(module,"NexusGetLegacyGameSaveApi");
    ok(!!get_api,"Legacy save ABI is missing.\n");
    if(!get_api) {FreeLibrary(module);return;}
    hr=get_api(1,NULL); ok(hr==E_POINTER,"NULL API output returned %#lx.\n",hr);
    hr=get_api(2,&api); ok(hr==E_INVALIDARG,"Unknown version returned %#lx.\n",hr);
    hr=get_api(1,&api); ok(hr==S_OK,"Negotiating legacy save API failed %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        ok(api.size==sizeof(api) && api.version==1,"Wrong API layout.\n");
        hr=api.open("not-a-guid",&provider);
        ok(hr==E_INVALIDARG && !provider,"Invalid SCID opened a provider: %#lx.\n",hr);
        hr=api.open("cf540100-ba15-40c8-a416-b6172159fa69",NULL);
        ok(hr==E_POINTER,"NULL provider output returned %#lx.\n",hr);
        hr=api.open("cf540100-ba15-40c8-a416-b6172159fa69",&provider);
        ok(hr==HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE) && !provider,
            "Unpackaged caller did not fail before account/network work: %#lx.\n",hr);
        hr=api.quota(NULL,&quota);
        ok(hr==E_INVALIDARG && !quota,"Invalid provider quota returned %#lx.\n",hr);
        hr=api.read(NULL,"blob",&data,&size);
        ok(hr==E_INVALIDARG && !data && !size,"Invalid read returned %#lx.\n",hr);
        api.close(NULL); api.close_container(NULL); api.close_update(NULL); api.free_buffer(NULL);
    }
    FreeLibrary(module);
}
