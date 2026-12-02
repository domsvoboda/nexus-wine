/* Title Callable UI privilege checks through authenticated WAM claims.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define COBJMACROS
#define WIDL_using_Windows_System
#include <stdarg.h>
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "roapi.h"
#include "winstring.h"
#include "windows.system.h"
#include "gamingtcui.h"
#include "gamingtcui_private.h"

static HRESULT current_local_user(IInspectable *user)
{
    IUser *typed=NULL,*current=NULL;
    IUserStatics *statics=NULL;
    HSTRING id=NULL,name=NULL;
    HRESULT hr;
    if (!user) return S_OK;
    if (FAILED(hr=IInspectable_QueryInterface(user,&IID_IUser,(void **)&typed))) return hr;
    hr=IUser_get_NonRoamableId(typed,&id);
    if (SUCCEEDED(hr)) hr=WindowsCreateString(L"Windows.System.User",19,&name);
    if (SUCCEEDED(hr)) hr=RoGetActivationFactory(name,&IID_IUserStatics,(void **)&statics);
    if (SUCCEEDED(hr)) hr=IUserStatics_GetFromId(statics,id,&current);
    if (SUCCEEDED(hr) && !current) hr=E_ACCESSDENIED;
    if (current) IUser_Release(current);
    if (statics) IUserStatics_Release(statics);
    WindowsDeleteString(id);WindowsDeleteString(name);IUser_Release(typed);
    return hr;
}
HRESULT WINAPI CheckGamingPrivilegeSilentlyForUser(IInspectable *user,UINT32 privilege,HSTRING scope,HSTRING policy,BOOL *granted)
{
    HRESULT (WINAPI *check)(UINT32,HSTRING,HSTRING,BOOL *);
    const WCHAR name[]=L"Windows.Security.Authentication.Web.Core.WebAuthenticationCoreManager";
    IActivationFactory *factory=NULL;
    HMODULE module=NULL;
    HSTRING class_name=NULL;
    HRESULT hr,apartment;
    if (!granted) return E_POINTER;
    *granted=FALSE;
    if (!privilege || privilege>255) return E_INVALIDARG;
    apartment=RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(apartment) && apartment!=RPC_E_CHANGED_MODE) return apartment;
    hr=current_local_user(user);
    if (SUCCEEDED(hr)) hr=WindowsCreateString(name,ARRAY_SIZE(name)-1,&class_name);
    if (SUCCEEDED(hr)) hr=RoGetActivationFactory(class_name,&IID_IActivationFactory,(void **)&factory);
    if (SUCCEEDED(hr))
    {
        /* Resolve the helper from the registered provider module. This also
         * supports a source-built prefix-local overlay without a global hook. */
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(const WCHAR *)factory->lpVtbl,&module))
            hr=HRESULT_FROM_WIN32(GetLastError());
        else if (!(check=(void *)GetProcAddress(module,"__wine_check_gaming_privilege"))) hr=E_NOTIMPL;
        else hr=check(privilege,scope,policy,granted);
    }
    if (FAILED(hr)) *granted=FALSE;
    if (module) FreeLibrary(module);
    if (factory) IActivationFactory_Release(factory);
    WindowsDeleteString(class_name);
    if (SUCCEEDED(apartment)) RoUninitialize();
    return hr;
}
HRESULT WINAPI CheckGamingPrivilegeSilently(UINT32 privilege,HSTRING scope,HSTRING policy,BOOL *granted)
{ return CheckGamingPrivilegeSilentlyForUser(NULL,privilege,scope,policy,granted); }

HRESULT WINAPI CheckGamingPrivilegeWithUIForUser(IInspectable *user, UINT32 privilege,
        HSTRING scope, HSTRING policy, HSTRING message, GameUICompletionRoutine completion, void *context)
{
    BOOL granted = FALSE;
    HRESULT hr;
    if (!completion) return E_INVALIDARG;
    hr = CheckGamingPrivilegeSilentlyForUser(user, privilege, scope, policy, &granted);
    if (FAILED(hr)) return hr;
    /* An existing authenticated grant needs no resolution UI. Do not claim
     * that a denied privilege was resolved while that UI is unavailable. */
    if (!granted) return E_NOTIMPL;
    return queue_game_ui_completion(completion, context, S_OK);
}
HRESULT WINAPI CheckGamingPrivilegeWithUI(UINT32 privilege, HSTRING scope, HSTRING policy,
        HSTRING message, GameUICompletionRoutine completion, void *context)
{
    return CheckGamingPrivilegeWithUIForUser(NULL, privilege, scope, policy, message, completion, context);
}
