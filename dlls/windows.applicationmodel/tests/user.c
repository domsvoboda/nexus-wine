/* Current-session Windows.System.User enumeration. */
#define COBJMACROS
#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#include "windows.system.h"
#include "wine/test.h"

static void check_users(IAsyncOperation_IVectorView_User *operation, IUserStatics *statics, UINT32 expected)
{
    IVectorView_User *view;
    IIterable_User *iterable;
    IIterator_User *iterator;
    IUser *user, *same;
    IAsyncInfo *info;
    AsyncStatus status;
    HSTRING id;
    UINT32 count, index;
    UserType type;
    UserAuthenticationStatus authentication;
    boolean found;
    HRESULT hr;
    hr=IAsyncOperation_IVectorView_User_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info);
    ok(hr==S_OK,"Missing IAsyncInfo %#lx.\n",hr);
    if (FAILED(hr)) return;
    hr=IAsyncInfo_get_Status(info,&status);
    ok(hr==S_OK && status==Completed,"Wrong status %#lx/%u.\n",hr,status);
    hr=IAsyncOperation_IVectorView_User_GetResults(operation,&view);
    ok(hr==S_OK,"GetResults failed %#lx.\n",hr);
    if (SUCCEEDED(hr))
    {
        hr=IVectorView_User_get_Size(view,&count);
        ok(hr==S_OK && count==expected,"Unexpected user count %u.\n",count);
        hr=IVectorView_User_QueryInterface(view,&IID_IIterable_User,(void **)&iterable);
        ok(hr==S_OK,"Missing typed iterable %#lx.\n",hr);
        if (SUCCEEDED(hr))
        {
            hr=IIterable_User_First(iterable,&iterator);ok(hr==S_OK,"First failed %#lx.\n",hr);
            if (SUCCEEDED(hr))
            {
                IIterator_User_get_HasCurrent(iterator,&found);ok(found==!!expected,"Wrong iterator state.\n");
                IIterator_User_MoveNext(iterator,&found);ok(!found,"Iterator did not finish.\n");
                IIterator_User_Release(iterator);
            }
            IIterable_User_Release(iterable);
        }
        if (expected)
        {
            hr=IVectorView_User_GetAt(view,0,&user);ok(hr==S_OK,"GetAt failed %#lx.\n",hr);
            if (SUCCEEDED(hr))
            {
                IUser_get_Type(user,&type);ok(type==UserType_LocalUser,"Wrong user type %u.\n",type);
                IUser_get_AuthenticationStatus(user,&authentication);
                ok(authentication==UserAuthenticationStatus_LocallyAuthenticated,"Wrong local authentication %u.\n",authentication);
                hr=IUser_get_NonRoamableId(user,&id);ok(hr==S_OK && !WindowsIsStringEmpty(id),"Missing local identity.\n");
                if (SUCCEEDED(hr))
                {
                    hr=IUserStatics_GetFromId(statics,id,&same);ok(hr==S_OK && same==user,"Identity lookup differs.\n");
                    if (same) IUser_Release(same);WindowsDeleteString(id);
                }
                hr=IVectorView_User_IndexOf(view,user,&index,&found);
                ok(hr==S_OK && found && !index,"IndexOf failed.\n");
                IUser_Release(user);
            }
        }
        hr=IVectorView_User_GetAt(view,expected,&user);ok(hr==E_BOUNDS,"Out of bounds returned %#lx.\n",hr);
        IVectorView_User_Release(view);
    }
    IAsyncInfo_Close(info);IAsyncInfo_Release(info);
}
struct watcher_callback { IUnknown iface; LONG ref; UINT added, completed; };
static HRESULT WINAPI callback_query(IUnknown *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out=iface; IUnknown_AddRef(iface); return S_OK; }
static ULONG WINAPI callback_addref(IUnknown *iface)
{ return InterlockedIncrement(&CONTAINING_RECORD(iface,struct watcher_callback,iface)->ref); }
static ULONG WINAPI callback_release(IUnknown *iface)
{ return InterlockedDecrement(&CONTAINING_RECORD(iface,struct watcher_callback,iface)->ref); }
static HRESULT WINAPI callback_invoke(IUnknown *iface,IUserWatcher *sender,IInspectable *args)
{
    struct watcher_callback *callback=CONTAINING_RECORD(iface,struct watcher_callback,iface);
    IUserChangedEventArgs *changed;
    IUser *user;
    UserWatcherStatus status;
    HRESULT hr=IUserWatcher_get_Status(sender,&status);
    ok(hr==S_OK,"Callback status failed %#lx.\n",hr);
    if (args)
    {
        callback->added++;
        ok(status==UserWatcherStatus_Started,"Added status %u.\n",status);
        hr=IInspectable_QueryInterface(args,&IID_IUserChangedEventArgs,(void **)&changed);
        ok(hr==S_OK,"Missing user event args %#lx.\n",hr);
        if (SUCCEEDED(hr))
        {
            hr=IUserChangedEventArgs_get_User(changed,&user);
            ok(hr==S_OK && user,"Missing enumerated user %#lx.\n",hr);
            if (user) IUser_Release(user);
            IUserChangedEventArgs_Release(changed);
        }
    }
    else
    { callback->completed++; ok(status==UserWatcherStatus_EnumerationCompleted,"Completed status %u.\n",status); }
    return S_OK;
}
static const struct { IUnknownVtbl base; HRESULT (WINAPI *invoke)(IUnknown *,IUserWatcher *,IInspectable *); }
    callback_vtbl={{callback_query,callback_addref,callback_release},callback_invoke};
static void check_watcher(IInspectable *inspectable)
{
    struct watcher_callback callback={{&callback_vtbl.base},1};
    IUserWatcher *watcher;
    UserWatcherStatus status;
    EventRegistrationToken added,completed;
    HRESULT hr=IInspectable_QueryInterface(inspectable,&IID_IUserWatcher,(void **)&watcher);
    ok(hr==S_OK,"Missing IUserWatcher %#lx.\n",hr);
    if (FAILED(hr)) return;
    hr=IUserWatcher_get_Status(watcher,&status);ok(hr==S_OK && status==UserWatcherStatus_Created,"Initial status %#lx/%u.\n",hr,status);
    hr=IUserWatcher_add_Added(watcher,&callback.iface,&added);ok(hr==S_OK,"Add handler %#lx.\n",hr);
    hr=IUserWatcher_add_EnumerationCompleted(watcher,&callback.iface,&completed);ok(hr==S_OK,"Completed handler %#lx.\n",hr);
    hr=IUserWatcher_Start(watcher);ok(hr==S_OK,"Start failed %#lx.\n",hr);
    ok(callback.added==1 && callback.completed==1,"Wrong event counts %u/%u.\n",callback.added,callback.completed);
    hr=IUserWatcher_Start(watcher);ok(hr==E_ILLEGAL_METHOD_CALL,"Duplicate start %#lx.\n",hr);
    hr=IUserWatcher_Stop(watcher);ok(hr==S_OK,"Stop failed %#lx.\n",hr);
    hr=IUserWatcher_get_Status(watcher,&status);ok(hr==S_OK && status==UserWatcherStatus_Stopped,"Stopped status %#lx/%u.\n",hr,status);
    IUserWatcher_remove_Added(watcher,added);IUserWatcher_remove_EnumerationCompleted(watcher,completed);
    ok(callback.ref==1,"Handler references leaked: %ld.\n",callback.ref);
    hr=IUserWatcher_Start(watcher);ok(hr==S_OK,"Restart failed %#lx.\n",hr);
    ok(callback.added==1 && callback.completed==1,"Removed handlers invoked.\n");
    IUserWatcher_Stop(watcher);IUserWatcher_Release(watcher);
}

static void check_picker(void)
{
    IUserPickerStatics *statics = NULL;
    HSTRING name;
    boolean supported = TRUE;
    HRESULT hr;
    WindowsCreateString(L"Windows.System.UserPicker",25,&name);
    hr=RoGetActivationFactory(name,&IID_IUserPickerStatics,(void **)&statics);
    WindowsDeleteString(name);
    ok(hr==S_OK,"UserPicker capability activation failed %#lx.\n",hr);
    if (FAILED(hr)) return;
    hr=IUserPickerStatics_IsSupported(statics,&supported);
    ok(hr==S_OK && !supported,"Single-user desktop incorrectly advertises a multi-user picker: %#lx/%u.\n",hr,supported);
    hr=IUserPickerStatics_IsSupported(statics,NULL);
    ok(hr==E_POINTER,"NULL capability output %#lx.\n",hr);
    IUserPickerStatics_Release(statics);
}

START_TEST(user)
{
    IUserStatics *statics;
    IAsyncOperation_IVectorView_User *operation;
    IInspectable *watcher = NULL;
    HSTRING name;
    HRESULT hr;
    RoInitialize(RO_INIT_MULTITHREADED);
    check_picker();
    WindowsCreateString(L"Windows.System.User",19,&name);
    hr=RoGetActivationFactory(name,&IID_IUserStatics,(void **)&statics);
    WindowsDeleteString(name);ok(hr==S_OK,"Activation failed %#lx.\n",hr);
    if (FAILED(hr)) { RoUninitialize();return; }
    hr=IUserStatics_CreateWatcher(statics,&watcher);
    ok(hr==S_OK && watcher,"CreateWatcher failed %#lx.\n",hr);
    if (watcher) { check_watcher(watcher); IInspectable_Release(watcher); }
    hr=IUserStatics_FindAllAsync(statics,&operation);ok(hr==S_OK,"FindAllAsync failed %#lx.\n",hr);
    if (SUCCEEDED(hr)) { check_users(operation,statics,1);IAsyncOperation_IVectorView_User_Release(operation); }
    hr=IUserStatics_FindAllAsyncByType(statics,UserType_RemoteUser,&operation);
    ok(hr==S_OK,"Remote filter failed %#lx.\n",hr);
    if (SUCCEEDED(hr)) { check_users(operation,statics,0);IAsyncOperation_IVectorView_User_Release(operation); }
    hr=IUserStatics_FindAllAsyncByTypeAndStatus(statics,UserType_LocalUser,UserAuthenticationStatus_Unauthenticated,&operation);
    ok(hr==S_OK,"Authentication filter failed %#lx.\n",hr);
    if (SUCCEEDED(hr)) { check_users(operation,statics,0);IAsyncOperation_IVectorView_User_Release(operation); }
    IUserStatics_Release(statics);RoUninitialize();
}
