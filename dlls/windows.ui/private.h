/* WinRT Windows.UI Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#ifndef __WINE_WINDOWS_UI_PRIVATE_H
#define __WINE_WINDOWS_UI_PRIVATE_H

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"

#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Devices_Input
#include "windows.ui.h"
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.ui.viewmanagement.h"

#include "windows.ui.core.h"
#include "windows.ui.input.h"
#define WIDL_using_Windows_Graphics_Display
#include "windows.graphics.display.h"
#include "windows.devices.input.h"

extern IActivationFactory *core_window_factory;
extern IActivationFactory *core_cursor_factory;
extern IActivationFactory *pointer_visualization_factory;
extern IActivationFactory *display_information_factory;
extern IActivationFactory *mouse_device_factory;
extern IActivationFactory *system_navigation_factory;
HRESULT core_window_get_system_navigation( ISystemNavigationManager **out );
HRESULT system_navigation_create( ISystemNavigationManager **out );
BOOL system_navigation_back( ISystemNavigationManager *manager );
HRESULT core_window_get_mouse_device( IMouseDevice **out );
HRESULT mouse_device_create( HWND hwnd, IMouseDevice **out );
void mouse_device_input( IMouseDevice *device, LPARAM lparam );
HRESULT core_window_get_display_information( IDisplayInformation **out );
HRESULT display_information_create( HWND hwnd, IDisplayInformation **out );
void display_information_notify( IDisplayInformation *display, UINT message );
HRESULT core_window_get_pointer_visualization( IPointerVisualizationSettings **out );
HRESULT pointer_visualization_create( IPointerVisualizationSettings **out );
HRESULT core_cursor_create( CoreCursorType type, UINT32 id, ICoreCursor **out );
extern IActivationFactory *colors_factory;
extern IActivationFactory *accessibilitysettings_factory;
extern IActivationFactory *uisettings_factory;
extern IActivationFactory *uiviewsettings_factory;
extern IActivationFactory *inputpane_factory;
extern IActivationFactory *keyboard_capabilities_factory;
extern IActivationFactory *mouse_capabilities_factory;
extern IActivationFactory *touch_capabilities_factory;

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

#endif
