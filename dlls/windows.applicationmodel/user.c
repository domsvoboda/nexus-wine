/* Current user associated with launch activation. */
#define WIDL_using_Windows_System
#include "private.h"
#include "sddl.h"

static HRESULT WINAPI user_query(IUser *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IUser)) return E_NOINTERFACE;
    *out = iface; IUser_AddRef(iface); return S_OK;
}
static ULONG WINAPI user_addref(IUser *iface) { return 2; }
static ULONG WINAPI user_release(IUser *iface) { return 1; }
static HRESULT WINAPI user_iids(IUser *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI user_name(IUser *iface, HSTRING *name)
{ static const WCHAR str[] = L"Windows.System.User"; if (!name) return E_POINTER; return WindowsCreateString(str, ARRAY_SIZE(str)-1, name); }
static HRESULT WINAPI user_trust(IUser *iface, TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI user_id(IUser *iface, HSTRING *out)
{
    TOKEN_USER *user = NULL;
    WCHAR *sid = NULL;
    HANDLE token;
    DWORD size = 0;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return HRESULT_FROM_WIN32(GetLastError());
    GetTokenInformation(token, TokenUser, NULL, 0, &size);
    if (!(user = malloc(size))) { CloseHandle(token); return E_OUTOFMEMORY; }
    if (!GetTokenInformation(token, TokenUser, user, size, &size) || !ConvertSidToStringSidW(user->User.Sid, &sid))
        hr = HRESULT_FROM_WIN32(GetLastError());
    else hr = WindowsCreateString(sid, wcslen(sid), out);
    LocalFree(sid);
    free(user);
    CloseHandle(token);
    return hr;
}
static HRESULT WINAPI user_auth(IUser *iface, UserAuthenticationStatus *out)
{ if (!out) return E_POINTER; *out = UserAuthenticationStatus_LocallyAuthenticated; return S_OK; }
static HRESULT WINAPI user_type(IUser *iface, UserType *out)
{ if (!out) return E_POINTER; *out = UserType_LocalUser; return S_OK; }
static HRESULT WINAPI user_property(IUser *iface, HSTRING name, __FIAsyncOperation_1_IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI user_properties(IUser *iface, IVectorView_HSTRING *names,
                                      __FIAsyncOperation_1_Windows__CFoundation__CCollections__CIPropertySet **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI user_picture(IUser *iface, UserPictureSize size,
                                   __FIAsyncOperation_1_Windows__CStorage__CStreams__CIRandomAccessStreamReference **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static const IUserVtbl user_vtbl = {user_query, user_addref, user_release, user_iids, user_name, user_trust,
    user_id, user_auth, user_type, user_property, user_properties, user_picture};
static IUser current_user = {&user_vtbl};
IUser *application_current_user(void) { return &current_user; }

struct user_factory
{
    IActivationFactory activation;
    IUserStatics statics;
    LONG ref;
};
static struct user_factory *factory_from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct user_factory, activation); }
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    struct user_factory *factory = factory_from_activation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory->activation;
    else if (IsEqualGUID(iid, &IID_IUserStatics)) *out = &factory->statics;
    else return E_NOINTERFACE;
    IActivationFactory_AddRef(iface); return S_OK;
}
static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&factory_from_activation(iface)->ref); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { return InterlockedDecrement(&factory_from_activation(iface)->ref); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{ return user_name(&current_user, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{ return user_trust(&current_user, level); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (out) *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl = {factory_query, factory_addref, factory_release,
    factory_iids, factory_name, factory_trust, factory_activate};
DEFINE_IINSPECTABLE_(statics, IUserStatics, struct user_factory, factory_from_statics, statics, &impl->activation)
HRESULT user_watcher_create(IInspectable **out);
static HRESULT WINAPI statics_watcher(IUserStatics *iface, IInspectable **out)
{ return user_watcher_create(out); }
HRESULT user_vector_create(IUser *, IVectorView_User **);
HRESULT user_list_completed(IVectorView_User *, IAsyncOperation_IVectorView_User **);
static HRESULT find_users(BOOL include_current, IAsyncOperation_IVectorView_User **out)
{
    IVectorView_User *view;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    hr = user_vector_create(include_current ? application_current_user() : NULL,&view);
    if (SUCCEEDED(hr))
    {
        hr = user_list_completed(view,out);
        IVectorView_User_Release(view);
    }
    return hr;
}
static HRESULT WINAPI statics_find(IUserStatics *iface, IAsyncOperation_IVectorView_User **out)
{ return find_users(TRUE,out); }
static HRESULT WINAPI statics_find_type(IUserStatics *iface, UserType type, IAsyncOperation_IVectorView_User **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (type < UserType_LocalUser || type > UserType_SystemManaged) return E_INVALIDARG;
    return find_users(type == UserType_LocalUser,out);
}
static HRESULT WINAPI statics_find_type_status(IUserStatics *iface, UserType type, UserAuthenticationStatus status,
        IAsyncOperation_IVectorView_User **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (type < UserType_LocalUser || type > UserType_SystemManaged ||
        status < UserAuthenticationStatus_Unauthenticated || status > UserAuthenticationStatus_RemotelyAuthenticated)
        return E_INVALIDARG;
    return find_users(type == UserType_LocalUser && status == UserAuthenticationStatus_LocallyAuthenticated,out);
}
static HRESULT WINAPI statics_from_id(IUserStatics *iface, HSTRING id, IUser **out)
{
    HSTRING current;
    INT32 comparison;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (FAILED(hr = user_id(&current_user, &current))) return hr;
    hr = WindowsCompareStringOrdinal(id, current, &comparison);
    WindowsDeleteString(current);
    if (SUCCEEDED(hr) && !comparison) { *out = &current_user; IUser_AddRef(*out); }
    return hr;
}
static const IUserStaticsVtbl statics_vtbl = {statics_QueryInterface, statics_AddRef, statics_Release,
    statics_GetIids, statics_GetRuntimeClassName, statics_GetTrustLevel,
    statics_watcher, statics_find, statics_find_type, statics_find_type_status, statics_from_id};
static struct user_factory factory = {{&activation_vtbl}, {&statics_vtbl}, 1};
IActivationFactory *user_factory = &factory.activation;
