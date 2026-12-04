/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "private.h"

HRESULT save_runtime_open(struct save_runtime *out)
{
    int32_t (__cdecl *get_api)(uint32_t,NexusLegacyGameSaveApiV1 *);
    WCHAR path[MAX_PATH], actual[MAX_PATH];
    HMODULE pinned;
    UINT length;
    HRESULT hr;
    memset(out,0,sizeof(*out));
    length=GetSystemDirectoryW(path,ARRAY_SIZE(path));
    if(!length || length+ARRAY_SIZE(L"\\xgameruntime.dll")>ARRAY_SIZE(path)) return E_NOTIMPL;
    wcscat(path,L"\\xgameruntime.dll");
    out->module=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!out->module) return HRESULT_FROM_WIN32(GetLastError());
    length=GetModuleFileNameW(out->module,actual,ARRAY_SIZE(actual));
    if(!length || length>=ARRAY_SIZE(actual) || wcsicmp(actual,path)) {hr=E_ACCESSDENIED;goto failed;}
    get_api=(void *)GetProcAddress(out->module,"NexusGetLegacyGameSaveApi");
    if(!get_api) {hr=E_NOTIMPL;goto failed;}
    out->api.size=sizeof(out->api);out->api.version=1;
    hr=get_api(1,&out->api);
    if(FAILED(hr)) goto failed;
    if(out->api.size!=sizeof(out->api) || out->api.version!=1 || !out->api.open || !out->api.close ||
       !out->api.quota || !out->api.containers || !out->api.delete_container || !out->api.container ||
       !out->api.close_container || !out->api.blobs || !out->api.read || !out->api.update || !out->api.write ||
       !out->api.remove || !out->api.submit || !out->api.close_update || !out->api.free_buffer || !out->api.changed || !out->api.read_many)
    {hr=E_UNEXPECTED;goto failed;}
    /* The runtime's libxml2 registers thread-local destructors that can run
     * after the last WinRT save object releases its module reference. */
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            (const WCHAR *)get_api, &pinned))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto failed;
    }
    return S_OK;
failed:
    save_runtime_close(out);return hr;
}
void save_runtime_close(struct save_runtime *runtime)
{if(runtime->module) FreeLibrary(runtime->module);memset(runtime,0,sizeof(*runtime));}
