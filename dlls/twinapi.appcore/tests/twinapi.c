/*
 * Copyright 2023 Rémi Bernon for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>
#include <stddef.h>

#include "windef.h"
#include "winbase.h"
#include "appmodel.h"

#define COBJMACROS
#include "initguid.h"
#include "winstring.h"
#include "winternl.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Security_ExchangeActiveSyncProvisioning
#include "windows.security.exchangeactivesyncprovisioning.h"
#define WIDL_using_Windows_System_Profile
#include "windows.system.profile.h"
#define WIDL_using_Windows_System_UserProfile
#include "windows.system.userprofile.h"
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.ui.viewmanagement.h"

#include "wine/test.h"

#define check_interface( a, b, c ) check_interface_( __LINE__, a, b, c, FALSE )
static void check_interface_( unsigned int line, void *iface_ptr, REFIID iid, BOOL supported, BOOL is_broken )
{
    HRESULT hr, expected_hr, broken_hr;
    IUnknown *iface = iface_ptr;
    IUnknown *unk;

    expected_hr = supported ? S_OK : E_NOINTERFACE;
    broken_hr = supported ? E_NOINTERFACE : S_OK;
    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == expected_hr || broken( is_broken && hr == broken_hr ),
                         "got hr %#lx, expected %#lx.\n", hr, expected_hr );
    if (SUCCEEDED(hr)) IUnknown_Release( unk );
}

static void test_EasClientDeviceInformation(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_Security_ExchangeActiveSyncProvisioning_EasClientDeviceInformation;
    IEasClientDeviceInformation *client_device_information;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, (IInspectable **)&client_device_information );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( client_device_information, &IID_IUnknown, TRUE );
    check_interface( client_device_information, &IID_IInspectable, TRUE );
    check_interface( client_device_information, &IID_IAgileObject, FALSE );

    hr = IEasClientDeviceInformation_get_OperatingSystem( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_FriendlyName( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemManufacturer( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemProductName( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    hr = IEasClientDeviceInformation_get_SystemSku( client_device_information, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    WindowsDeleteString( str );

    ref = IEasClientDeviceInformation_Release( client_device_information );
    ok( ref == 0, "got ref %ld.\n", ref );

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_AnalyticsVersionInfo(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_System_Profile_AnalyticsInfo;
    IAnalyticsInfoStatics *analytics_info_statics;
    IAnalyticsVersionInfo *analytics_version_info;
    IActivationFactory *factory;
    HSTRING str, expect_str;
    DWORD revision, size;
    WCHAR buffer[32];
    UINT64 version;
    HRESULT hr;
    INT32 res;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAnalyticsInfoStatics, (void **)&analytics_info_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAnalyticsInfoStatics_get_VersionInfo( analytics_info_statics, &analytics_version_info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( analytics_version_info, &IID_IUnknown, TRUE );
    check_interface( analytics_version_info, &IID_IInspectable, TRUE );
    check_interface( analytics_version_info, &IID_IAgileObject, TRUE );

    hr = WindowsCreateString( L"Windows.Desktop", wcslen( L"Windows.Desktop" ), &expect_str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAnalyticsVersionInfo_get_DeviceFamily( analytics_version_info, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = WindowsCompareStringOrdinal( str, expect_str, &res );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( !res, "got unexpected string %s.\n", debugstr_hstring(str) );
    WindowsDeleteString( str );
    WindowsDeleteString( expect_str );

    size = sizeof(revision);
    if (RegGetValueW( HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows NT\\CurrentVersion", L"UBR",
                      RRF_RT_REG_DWORD, NULL, &revision, &size ))
        revision = 0;
    version = NtCurrentTeb()->Peb->OSMajorVersion & 0xffff;
    version = (version << 16) | (NtCurrentTeb()->Peb->OSMinorVersion & 0xffff);
    version = (version << 16) | (NtCurrentTeb()->Peb->OSBuildNumber & 0xffff);
    version = (version << 16) | revision;

    res = swprintf( buffer, ARRAY_SIZE(buffer), L"%I64u", version );
    hr = WindowsCreateString( buffer, res, &expect_str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IAnalyticsVersionInfo_get_DeviceFamilyVersion( analytics_version_info, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = WindowsCompareStringOrdinal( str, expect_str, &res );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( !res || broken(revision == 0) /* Win11 */, "got unexpected string %s.\n", debugstr_hstring(str) );
    WindowsDeleteString( str );
    WindowsDeleteString( expect_str );

    ref = IAnalyticsVersionInfo_Release( analytics_version_info );
    ok( ref == 0, "got ref %ld.\n", ref );

    ref = IAnalyticsInfoStatics_Release( analytics_info_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_AdvertisingManager(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_System_UserProfile_AdvertisingManager;
    IAdvertisingManagerStatics *advertising_manager_statics;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface_( __LINE__, factory, &IID_IAgileObject, TRUE, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAdvertisingManagerStatics, (void **)&advertising_manager_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAdvertisingManagerStatics_get_AdvertisingId( advertising_manager_statics, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    ref = IAdvertisingManagerStatics_Release( advertising_manager_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_ApplicationView(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_UI_ViewManagement_ApplicationView;
    IActivationFactory *factory;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, TRUE );
    check_interface( factory, &IID_IActivationFactory, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics, TRUE );
    check_interface( factory, &IID_IApplicationViewStatics2, TRUE );

    {
        IApplicationViewStatics3 *statics3 = NULL;
        WCHAR aumid[512];
        UINT32 length = ARRAY_SIZE(aumid);
        Size original, requested = {321, 543}, got;
        ApplicationViewWindowingMode mode;

        hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationViewStatics3, (void **)&statics3 );
        ok( hr == S_OK, "statics3 query returned %#lx.\n", hr );
        if (SUCCEEDED(hr) && !GetCurrentApplicationUserModelId( &length, aumid ))
        {
            hr = IApplicationViewStatics3_get_PreferredLaunchWindowingMode( statics3, &mode );
            ok( hr == S_OK, "get mode returned %#lx.\n", hr );
            hr = IApplicationViewStatics3_get_PreferredLaunchViewSize( statics3, &original );
            ok( hr == S_OK, "get size returned %#lx.\n", hr );
            hr = IApplicationViewStatics3_put_PreferredLaunchViewSize( statics3, requested );
            ok( hr == S_OK, "set size returned %#lx.\n", hr );
            hr = IApplicationViewStatics3_get_PreferredLaunchViewSize( statics3, &got );
            ok( hr == S_OK && got.Width == requested.Width && got.Height == requested.Height,
                "get size returned %#lx, %f x %f.\n", hr, got.Width, got.Height );
            hr = IApplicationViewStatics3_put_PreferredLaunchWindowingMode( statics3, ApplicationViewWindowingMode_PreferredLaunchViewSize );
            ok( hr == S_OK, "set mode returned %#lx.\n", hr );
            {
                ApplicationViewWindowingMode got_mode;
                hr = IApplicationViewStatics3_get_PreferredLaunchWindowingMode( statics3, &got_mode );
                ok( hr == S_OK && got_mode == ApplicationViewWindowingMode_PreferredLaunchViewSize,
                    "get mode returned %#lx, %u.\n", hr, got_mode );
            }
            hr = IApplicationViewStatics3_put_PreferredLaunchViewSize( statics3, original );
            ok( hr == S_OK, "restore size returned %#lx.\n", hr );
            hr = IApplicationViewStatics3_put_PreferredLaunchWindowingMode( statics3, ApplicationViewWindowingMode_FullScreen );
            ok( hr == S_OK, "set fullscreen launch mode returned %#lx.\n", hr );
            {
                ApplicationViewWindowingMode got_mode;
                hr = IApplicationViewStatics3_get_PreferredLaunchWindowingMode( statics3, &got_mode );
                ok( hr == S_OK && got_mode == ApplicationViewWindowingMode_FullScreen,
                    "get fullscreen launch mode returned %#lx, %u.\n", hr, got_mode );
            }
            hr = IApplicationViewStatics3_put_PreferredLaunchWindowingMode( statics3, mode );
            ok( hr == S_OK, "restore mode returned %#lx.\n", hr );
        }
        /* Desktop test processes can lack package identity on Wine as well as Windows. */
        else if (SUCCEEDED(hr)) skip( "Launch preferences require package identity.\n" );
        if (statics3) IApplicationViewStatics3_Release( statics3 );
    }

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_ApplicationViewScaling(void)
{
    const WCHAR *name = RuntimeClass_Windows_UI_ViewManagement_ApplicationViewScaling;
    IApplicationViewScalingStatics *statics = NULL;
    IActivationFactory *factory = NULL;
    boolean disabled = TRUE, success = FALSE;
    HSTRING str;
    HRESULT hr;

    WindowsCreateString( name, wcslen(name), &str );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK, "ApplicationViewScaling activation failed: %#lx.\n", hr );
    if (FAILED(hr)) return;
    hr = IActivationFactory_QueryInterface( factory, &IID_IApplicationViewScalingStatics, (void **)&statics );
    ok( hr == S_OK, "Scaling statics unavailable: %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IApplicationViewScalingStatics_get_DisableLayoutScaling( statics, &disabled );
        ok( hr == S_OK && !disabled, "Unexpected initial scaling state: %#lx, %u.\n", hr, disabled );
        hr = IApplicationViewScalingStatics_TrySetDisableLayoutScaling( statics, TRUE, &success );
        ok( hr == S_OK && success, "Disabling scaling failed: %#lx, %u.\n", hr, success );
        hr = IApplicationViewScalingStatics_get_DisableLayoutScaling( statics, &disabled );
        ok( hr == S_OK && disabled, "Scaling state not retained: %#lx, %u.\n", hr, disabled );
        hr = IApplicationViewScalingStatics_TrySetDisableLayoutScaling( statics, FALSE, &success );
        ok( hr == S_OK && success, "Restoring scaling failed: %#lx, %u.\n", hr, success );
        hr = IApplicationViewScalingStatics_get_DisableLayoutScaling( statics, NULL );
        ok( hr == E_POINTER, "NULL getter output: %#lx.\n", hr );
        hr = IApplicationViewScalingStatics_TrySetDisableLayoutScaling( statics, TRUE, NULL );
        ok( hr == E_POINTER, "NULL setter output: %#lx.\n", hr );
        IApplicationViewScalingStatics_Release( statics );
    }
    IActivationFactory_Release( factory );
}

static void test_ApplicationViewFullScreen(void)
{
    HRESULT (WINAPI *create_window)(IInspectable **);
    void (WINAPI *detach_window)(IInspectable *);
    IApplicationViewStatics2 *statics;
    IApplicationView *view;
    IApplicationView3 *view3;
    IInspectable *window;
    HMODULE module;
    HSTRING name;
    boolean legacy, modern;
    HRESULT hr;

    module = LoadLibraryW( L"windows.ui.dll" );
    create_window = (void *)GetProcAddress(module, "__wine_create_core_window");
    detach_window = (void *)GetProcAddress(module, "__wine_detach_core_window");
    if (!create_window || !detach_window) { win_skip("Wine CoreWindow test helpers unavailable.\n"); FreeLibrary(module); return; }
    hr = create_window(&window);
    ok(hr == S_OK, "Create CoreWindow: %#lx.\n", hr);
    if (FAILED(hr)) { FreeLibrary(module); return; }
    WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_ApplicationView,
        wcslen(RuntimeClass_Windows_UI_ViewManagement_ApplicationView), &name);
    hr = RoGetActivationFactory(name, &IID_IApplicationViewStatics2, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "ApplicationView statics: %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IApplicationViewStatics2_GetForCurrentView(statics, &view);
        ok(hr == S_OK, "Current ApplicationView: %#lx.\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = IApplicationView_get_IsFullScreen(view, &legacy);
            ok(hr == S_OK, "Legacy fullscreen query: %#lx.\n", hr);
            hr = IApplicationView_QueryInterface(view, &IID_IApplicationView3, (void **)&view3);
            ok(hr == S_OK, "Modern ApplicationView: %#lx.\n", hr);
            if (SUCCEEDED(hr))
            {
                hr = IApplicationView3_get_IsFullScreenMode(view3, &modern);
                ok(hr == S_OK && legacy == modern, "Fullscreen queries differ: %#lx, %u/%u.\n", hr, legacy, modern);
                IApplicationView3_Release(view3);
            }
            hr = IApplicationView_get_IsFullScreen(view, NULL);
            ok(hr == E_POINTER, "NULL fullscreen output: %#lx.\n", hr);
            IApplicationView_Release(view);
        }
        IApplicationViewStatics2_Release(statics);
    }
    detach_window(window);
    IInspectable_Release(window);
    FreeLibrary(module);
}

START_TEST(twinapi)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_EasClientDeviceInformation();
    test_AnalyticsVersionInfo();
    test_AdvertisingManager();
    test_ApplicationView();
    test_ApplicationViewScaling();
    test_ApplicationViewFullScreen();

    RoUninitialize();
}
