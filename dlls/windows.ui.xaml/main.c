/* WinRT Windows.UI.Xaml Implementation
 *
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

#include "initguid.h"
#include "private.h"
#include "weakref.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_UI_ColorHelper ))
        IActivationFactory_QueryInterface( color_helper_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Interop.NotifyCollectionChangedEventArgs" ))
        IActivationFactory_QueryInterface( xaml_collection_changed_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Shapes.Rectangle" ))
        IActivationFactory_QueryInterface( xaml_rectangle_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.FrameworkElement" ))
        IActivationFactory_QueryInterface( xaml_framework_statics_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.UIElement" ))
        IActivationFactory_QueryInterface( xaml_ui_element_statics_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Application" ))
        IActivationFactory_QueryInterface( xaml_application_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Panel" ))
        IActivationFactory_QueryInterface( xaml_panel_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.StackPanel" ))
        IActivationFactory_QueryInterface( xaml_stack_panel_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.TextBlock" ))
        IActivationFactory_QueryInterface( xaml_text_block_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ListView" ))
        IActivationFactory_QueryInterface( xaml_list_view_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ItemsControl" ))
        IActivationFactory_QueryInterface( xaml_items_control_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ItemsPanelTemplate" ))
        IActivationFactory_QueryInterface( xaml_items_panel_template_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ScrollViewer" ))
        IActivationFactory_QueryInterface( xaml_scroll_viewer_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.FontIcon" ))
        IActivationFactory_QueryInterface( xaml_font_icon_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Button" ))
        IActivationFactory_QueryInterface( xaml_button_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.HyperlinkButton" ))
        IActivationFactory_QueryInterface( xaml_hyperlink_button_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Window" ))
        IActivationFactory_QueryInterface( xaml_window_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.VisualStateManager" ))
        IActivationFactory_QueryInterface( xaml_visual_state_manager_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.DependencyProperty" ))
        IActivationFactory_QueryInterface( xaml_dependency_property_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Automation.Peers.FrameworkElementAutomationPeer" ))
        IActivationFactory_QueryInterface( xaml_automation_peer_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Automation.AutomationProperties" ))
        IActivationFactory_QueryInterface( xaml_automation_properties_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Pivot" ))
        IActivationFactory_QueryInterface( xaml_pivot_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.PivotItem" ))
        IActivationFactory_QueryInterface( xaml_pivot_item_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Primitives.ButtonBase" ))
        IActivationFactory_QueryInterface( xaml_button_base_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.PropertyPath" ))
        IActivationFactory_QueryInterface( xaml_property_path_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ToolTip" ))
        IActivationFactory_QueryInterface( xaml_tool_tip_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Data.RelativeSource" ))
        IActivationFactory_QueryInterface( xaml_relative_source_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Data.Binding" ))
        IActivationFactory_QueryInterface( xaml_binding_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.SymbolIcon" ))
        IActivationFactory_QueryInterface( xaml_symbol_icon_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.MenuFlyout" ))
        IActivationFactory_QueryInterface( xaml_menu_flyout_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.MenuFlyoutItem" ))
        IActivationFactory_QueryInterface( xaml_menu_flyout_item_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Flyout" ))
        IActivationFactory_QueryInterface( xaml_flyout_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Primitives.Popup" ))
        IActivationFactory_QueryInterface( xaml_popup_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Input.KeyboardAccelerator" ))
        IActivationFactory_QueryInterface( xaml_keyboard_accelerator_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.CompositeTransform" ))
        IActivationFactory_QueryInterface( xaml_composite_transform_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.ScaleTransform" ))
        IActivationFactory_QueryInterface( xaml_scale_transform_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.GradientStop" ))
        IActivationFactory_QueryInterface( xaml_gradient_stop_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.LinearGradientBrush" ))
        IActivationFactory_QueryInterface( xaml_linear_gradient_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.SolidColorBrush" ))
        IActivationFactory_QueryInterface( xaml_solid_color_brush_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.AcrylicBrush" ))
        IActivationFactory_QueryInterface( xaml_acrylic_brush_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.RevealBorderBrush" ))
        IActivationFactory_QueryInterface( xaml_reveal_border_brush_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.RevealBackgroundBrush" ))
        IActivationFactory_QueryInterface( xaml_reveal_background_brush_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.XamlCompositionBrushBase" ))
        IActivationFactory_QueryInterface( xaml_composition_brush_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.StateTriggerBase" ))
        IActivationFactory_QueryInterface( xaml_state_trigger_base_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.FontFamily" ))
        IActivationFactory_QueryInterface( xaml_font_family_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( buffer, L"Windows.UI.Xaml.ResourceDictionary" ))
        IActivationFactory_QueryInterface( xaml_resource_dictionary_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Style" ))
        IActivationFactory_QueryInterface( xaml_style_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.DataTemplateSelector" ))
        IActivationFactory_QueryInterface( xaml_template_selector_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ContentPresenter" ))
        IActivationFactory_QueryInterface( xaml_content_presenter_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ControlTemplate" ))
        IActivationFactory_QueryInterface( xaml_control_template_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.DataTemplate" ))
        IActivationFactory_QueryInterface( xaml_data_template_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Markup.XamlBindingHelper" ))
        IActivationFactory_QueryInterface( xaml_binding_helper_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Markup.MarkupExtension" ))
        IActivationFactory_QueryInterface( xaml_markup_extension_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Canvas" ))
        IActivationFactory_QueryInterface( xaml_canvas_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.MediaElement" ))
        IActivationFactory_QueryInterface( xaml_media_element_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.CompositionTarget" ))
        IActivationFactory_QueryInterface( xaml_composition_target_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.DispatcherTimer" ))
        IActivationFactory_QueryInterface( xaml_dispatcher_timer_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.SwapChainPanel" ))
        IActivationFactory_QueryInterface( xaml_swap_chain_panel_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Grid" ))
        IActivationFactory_QueryInterface( xaml_grid_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Border" ))
        IActivationFactory_QueryInterface( xaml_border_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Image" ))
        IActivationFactory_QueryInterface( xaml_image_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ColumnDefinition" ))
        IActivationFactory_QueryInterface( xaml_column_definition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.RowDefinition" ))
        IActivationFactory_QueryInterface( xaml_row_definition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.ExponentialEase" ))
        IActivationFactory_QueryInterface( xaml_exponential_ease_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame" ))
        IActivationFactory_QueryInterface( xaml_double_keyframe_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames" ))
        IActivationFactory_QueryInterface( xaml_keyframe_animation_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.Storyboard" ))
        IActivationFactory_QueryInterface( xaml_storyboard_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition" ))
        IActivationFactory_QueryInterface( xaml_entrance_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.TransitionCollection" ))
        IActivationFactory_QueryInterface( xaml_transition_collection_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.RepositionThemeTransition" ))
        IActivationFactory_QueryInterface( xaml_reposition_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.AddDeleteThemeTransition" ))
        IActivationFactory_QueryInterface( xaml_add_delete_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.BrushTransition" ))
        IActivationFactory_QueryInterface( xaml_brush_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Setter" ))
        IActivationFactory_QueryInterface( xaml_setter_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.ContentThemeTransition" ))
        IActivationFactory_QueryInterface( xaml_content_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Media.Animation.ReorderThemeTransition" ))
        IActivationFactory_QueryInterface( xaml_reorder_transition_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.DependencyObject" ))
        IActivationFactory_QueryInterface( xaml_dependency_object_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.PropertyMetadata" ))
        IActivationFactory_QueryInterface( xaml_property_metadata_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.SizeHelper" ))
        IActivationFactory_QueryInterface( xaml_size_helper_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Frame" ))
        IActivationFactory_QueryInterface( xaml_frame_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Page" ))
        IActivationFactory_QueryInterface( xaml_page_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.UserControl" ))
        IActivationFactory_QueryInterface( xaml_user_control_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.Control" ))
        IActivationFactory_QueryInterface( xaml_base_control_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Controls.ContentControl" ))
        IActivationFactory_QueryInterface( xaml_content_control_factory, &IID_IActivationFactory, (void **)factory );

    else if (!wcscmp( buffer, L"Windows.UI.Xaml.Data.PropertyChangedEventArgs" ))
        IActivationFactory_QueryInterface( xaml_property_changed_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
