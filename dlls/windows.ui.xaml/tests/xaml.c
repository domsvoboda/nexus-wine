/*
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#define COBJMACROS
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "roapi.h"
#include "weakreference.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI
#include "windows.ui.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"

#include "wine/test.h"

#define check_interface( obj, iid, is_broken ) check_interface_( __LINE__, obj, iid, is_broken )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL is_broken )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK || broken( is_broken && hr == E_NOINTERFACE ), "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
        IUnknown_Release( unk );
}

static void test_ColorHelper(void)
{
    static const WCHAR *color_helper_statics_name = L"Windows.UI.ColorHelper";
    IColorHelperStatics *color_helper_statics = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    Color color;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( color_helper_statics_name, wcslen( color_helper_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( color_helper_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, FALSE );
    check_interface( factory, &IID_IInspectable, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE /* Missing on Windows older than 1809v2 */ );

    hr = IActivationFactory_QueryInterface( factory, &IID_IColorHelperStatics, (void **)&color_helper_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    memset( &color, 0, sizeof( color ) );
    hr = IColorHelperStatics_FromArgb( color_helper_statics, 255, 255, 255, 255, NULL );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    hr = IColorHelperStatics_FromArgb( color_helper_statics, 255, 255, 255, 255, &color );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( color.A == 255 && color.R == 255 && color.G == 255 && color.B == 255,
        "got color.A = %u, color.R = %u, color.G = %u, color.B = %u,\n", color.A, color.R, color.G, color.B );

    IColorHelperStatics_Release( color_helper_statics );
    IActivationFactory_Release( factory );
}

static void test_property_metadata(void)
{
    IPropertyMetadataStatics *statics = NULL;
    IPropertyMetadataFactory *factory = NULL;
    IPropertyMetadata *metadata = NULL;
    IInspectable *value = (void *)0xdeadbeef;
    HSTRING name;
    HRESULT hr;

    hr = WindowsCreateString(L"Windows.UI.Xaml.PropertyMetadata", 32, &name);
    ok(hr == S_OK, "WindowsCreateString returned %#lx\n", hr);
    hr = RoGetActivationFactory(name, &IID_IPropertyMetadataStatics, (void **)&statics);
    WindowsDeleteString(name);
    ok(hr == S_OK, "PropertyMetadata activation returned %#lx\n", hr);
    if (FAILED(hr)) return;
    hr = IPropertyMetadataStatics_CreateWithDefaultValue(statics, NULL, &metadata);
    ok(hr == S_OK, "CreateWithDefaultValue returned %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyMetadata_get_DefaultValue(metadata, &value);
        ok(hr == S_OK && !value, "DefaultValue returned %#lx, %p\n", hr, value);
        IPropertyMetadata_Release(metadata);
    }
    IPropertyMetadataStatics_Release(statics);
    hr = WindowsCreateString(L"Windows.UI.Xaml.PropertyMetadata", 32, &name);
    ok(hr == S_OK, "WindowsCreateString returned %#lx\n", hr);
    hr = RoGetActivationFactory(name, &IID_IPropertyMetadataFactory, (void **)&factory);
    WindowsDeleteString(name);
    ok(hr == S_OK, "PropertyMetadata factory returned %#lx\n", hr);
    if (SUCCEEDED(hr))
    {
        metadata = NULL;
        hr = IPropertyMetadataFactory_CreateInstanceWithDefaultValueAndCallback(factory, NULL, NULL, NULL, NULL, &metadata);
        ok(hr == S_OK, "CreateInstanceWithDefaultValueAndCallback returned %#lx\n", hr);
        if (metadata) IPropertyMetadata_Release(metadata);
        IPropertyMetadataFactory_Release(factory);
    }
}

static void test_dependency_property(void)
{
    IDependencyPropertyStatics *statics = NULL;
    IDependencyProperty *property = NULL;
    IPropertyMetadata *metadata = NULL;
    __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName type = {0}, owner = {0};
    HSTRING class_name, property_name;
    HRESULT hr;

    WindowsCreateString(L"Windows.UI.Xaml.DependencyProperty", 34, &class_name);
    hr = RoGetActivationFactory(class_name, &IID_IDependencyPropertyStatics, (void **)&statics);
    WindowsDeleteString(class_name);
    ok(hr == S_OK, "DependencyProperty activation returned %#lx\n", hr);
    if (FAILED(hr)) return;
    WindowsCreateString(L"Value", 5, &property_name);
    WindowsCreateString(L"Int32", 5, &type.Name);
    WindowsCreateString(L"Example.Owner", 13, &owner.Name);
    hr = IDependencyPropertyStatics_Register(statics, property_name, type, owner, NULL, &property);
    ok(hr == S_OK && property, "Register returned %#lx, %p\n", hr, property);
    if (property)
    {
        hr = IDependencyProperty_GetMetadata(property, owner, &metadata);
        ok(hr == S_OK && metadata, "GetMetadata returned %#lx, %p\n", hr, metadata);
        if (metadata) IPropertyMetadata_Release(metadata);
        IDependencyProperty_Release(property);
    }
    WindowsDeleteString(owner.Name);
    WindowsDeleteString(type.Name);
    WindowsDeleteString(property_name);
    IDependencyPropertyStatics_Release(statics);
}

static void test_weak_reference(const WCHAR *class_name)
{
    IWeakReferenceSource *source = NULL;
    IWeakReference *weak = NULL;
    IInspectable *button = NULL, *resolved = NULL;
    IUnknown *identity = NULL, *resolved_identity = NULL;
    HSTRING name;
    HRESULT hr;

    WindowsCreateString(class_name, wcslen(class_name), &name);
    hr = RoActivateInstance(name, &button);
    WindowsDeleteString(name);
    if (FAILED(hr)) { win_skip("%s activation returned %#lx.\n", wine_dbgstr_w(class_name), hr); return; }
    hr = IInspectable_QueryInterface(button, &IID_IWeakReferenceSource, (void **)&source);
    ok(hr == S_OK, "IWeakReferenceSource returned %#lx.\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = IWeakReferenceSource_GetWeakReference(source, &weak);
        ok(hr == S_OK && weak, "GetWeakReference returned %#lx, %p.\n", hr, weak);
        IWeakReferenceSource_Release(source);
    }
    if (weak)
    {
        hr = IWeakReference_Resolve(weak, &IID_IInspectable, &resolved);
        ok(hr == S_OK && resolved, "Resolve returned %#lx, %p.\n", hr, resolved);
        if (resolved)
        {
            IInspectable_QueryInterface(button, &IID_IUnknown, (void **)&identity);
            IInspectable_QueryInterface(resolved, &IID_IUnknown, (void **)&resolved_identity);
            ok(identity == resolved_identity, "Resolved object has a different identity.\n");
            if (identity) IUnknown_Release(identity);
            if (resolved_identity) IUnknown_Release(resolved_identity);
            IInspectable_Release(resolved);
        }
    }
    IInspectable_Release(button);
    if (weak)
    {
        resolved = (void *)0xdeadbeef;
        hr = IWeakReference_Resolve(weak, &IID_IInspectable, &resolved);
        ok(hr == S_OK && !resolved, "Resolve after release returned %#lx, %p.\n", hr, resolved);
        if (SUCCEEDED(hr) && resolved) IInspectable_Release(resolved);
        IWeakReference_Release(weak);
    }
}

/* IItemsControl is not yet declared by the public Wine XAML headers. */
static void test_items_control(void)
{
    static const IID iid_items = {0xf4a91dd8,0xd979,0x4381,{0x86,0x52,0xbd,0xa0,0x34,0x2a,0x76,0x5e}};
    struct items_vtbl
    {
        IInspectableVtbl inspectable;
        void *get_source, *put_source;
        HRESULT (WINAPI *get_items)(IInspectable *, IInspectable **);
    };
    IInspectable *object, *items, *first = NULL, *second = NULL, *item = NULL, *child = NULL;
    IVector_IInspectable *vector;
    HSTRING name;
    UINT32 size = 0;
    HRESULT hr;

    hr = WindowsCreateString( L"Windows.UI.Xaml.Controls.ItemsControl", 37, &name );
    ok( hr == S_OK, "WindowsCreateString returned %#lx.\n", hr );
    if (FAILED(hr)) return;
    hr = RoActivateInstance( name, &object );
    WindowsDeleteString( name );
    ok( hr == S_OK, "RoActivateInstance returned %#lx.\n", hr );
    if (FAILED(hr)) return;
    hr = IInspectable_QueryInterface( object, &iid_items, (void **)&items );
    ok( hr == S_OK, "IItemsControl query returned %#lx.\n", hr );
    if (FAILED(hr)) { IInspectable_Release( object ); return; }
    hr = ((const struct items_vtbl *)items->lpVtbl)->get_items( items, &first );
    ok( hr == S_OK && first, "Items returned %#lx, %p.\n", hr, first );
    if (FAILED(hr) || !first) goto done;
    hr = ((const struct items_vtbl *)items->lpVtbl)->get_items( items, &second );
    ok( hr == S_OK && first == second, "Items identity changed: %#lx, %p, %p.\n", hr, first, second );
    if (SUCCEEDED(hr) && second) IInspectable_Release( second );
    hr = IInspectable_QueryInterface( first, &IID_IVector_IInspectable, (void **)&vector );
    ok( hr == S_OK, "IVector query returned %#lx.\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IVector_IInspectable_get_Size( vector, &size );
        ok( hr == S_OK && !size, "initial size returned %#lx, %u.\n", hr, size );
        hr = WindowsCreateString( L"Windows.UI.Xaml.Controls.TextBlock", 34, &name );
        if (SUCCEEDED(hr))
        {
            hr = RoActivateInstance( name, &child );
            WindowsDeleteString( name );
        }
        ok( hr == S_OK && child, "TextBlock activation returned %#lx, %p.\n", hr, child );
        hr = child ? IVector_IInspectable_Append( vector, child ) : E_FAIL;
        ok( hr == S_OK, "Append returned %#lx.\n", hr );
        hr = IVector_IInspectable_get_Size( vector, &size );
        ok( hr == S_OK && size == 1, "size after append returned %#lx, %u.\n", hr, size );
        hr = IVector_IInspectable_GetAt( vector, 0, &item );
        ok( hr == S_OK && item, "GetAt returned %#lx, %p.\n", hr, item );
        if (SUCCEEDED(hr) && item) IInspectable_Release( item );
        hr = IVector_IInspectable_Clear( vector );
        ok( hr == S_OK, "Clear returned %#lx.\n", hr );
        if (child) IInspectable_Release( child );
        IInspectable_Release( first );
        IInspectable_Release( items );
        IInspectable_Release( object );
        hr = IVector_IInspectable_get_Size( vector, &size );
        ok( hr == S_OK && !size, "detached vector size returned %#lx, %u.\n", hr, size );
        IVector_IInspectable_Release( vector );
        return;
    }
    IInspectable_Release( first );
done:
    IInspectable_Release( items );
    IInspectable_Release( object );
}

START_TEST(xaml)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_items_control();
    test_ColorHelper();
    test_property_metadata();
    test_dependency_property();
    test_weak_reference(L"Windows.UI.Xaml.Controls.Button");
    test_weak_reference(L"Windows.UI.Xaml.Controls.ContentControl");
    test_weak_reference(L"Windows.UI.Xaml.Controls.Page");
    test_weak_reference(L"Windows.UI.Xaml.Controls.Grid");
    test_weak_reference(L"Windows.UI.Xaml.Controls.Image");

    RoUninitialize();
}
