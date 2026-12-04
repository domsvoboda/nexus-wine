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

#ifndef __WINE_WINDOWS_UI_XAML_PRIVATE_H
#define __WINE_WINDOWS_UI_XAML_PRIVATE_H

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "winuser.h"
#include "wingdi.h"

#include "activation.h"
#include "roapi.h"
#include "weakreference.h"

#include "wine/debug.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI
#include "windows.ui.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Activation
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_UI_Core
#include "windows.applicationmodel.core.h"
#define WIDL_using_Wine_Xaml
#define WIDL_using_Windows_UI_Xaml_Interop
#include "xaml_private.h"

extern IActivationFactory *xaml_automation_properties_factory;
extern IActivationFactory *xaml_automation_peer_factory;
extern IActivationFactory *xaml_keyboard_accelerator_factory;
extern IActivationFactory *xaml_popup_factory;
extern IActivationFactory *xaml_flyout_factory, *xaml_menu_flyout_factory, *xaml_menu_flyout_item_factory;
extern IActivationFactory *xaml_symbol_icon_factory;
extern IActivationFactory *xaml_font_icon_factory;
HRESULT xaml_create_symbol_icon(INT32 symbol, IInspectable **out);
extern IActivationFactory *xaml_pivot_factory, *xaml_pivot_item_factory;
HRESULT xaml_pivot_get_children(IInspectable *object, IInspectable **out);
extern IActivationFactory *xaml_binding_factory;
extern IActivationFactory *xaml_relative_source_factory;
extern IActivationFactory *xaml_tool_tip_factory;
extern IActivationFactory *xaml_property_path_factory;
HRESULT xaml_create_property_path(HSTRING value, IInspectable **out);
HRESULT xaml_flyout_set_automation(IFlyout *iface, BOOL id, HSTRING value);
extern IActivationFactory *xaml_entrance_transition_factory;
extern IActivationFactory *xaml_storyboard_factory;
extern IActivationFactory *xaml_keyframe_animation_factory;
extern IActivationFactory *xaml_double_keyframe_factory;
extern IActivationFactory *xaml_exponential_ease_factory;
HRESULT xaml_keyframe_animation_set_target(IInspectable *object, BOOL property, HSTRING value);
HRESULT xaml_popup_set_overlay_mode(IPopup *iface, INT32 value);
extern IActivationFactory *xaml_property_metadata_factory;
extern IActivationFactory *xaml_visual_state_manager_factory;
extern IActivationFactory *xaml_border_factory;
extern IActivationFactory *xaml_size_helper_factory;
extern IActivationFactory *xaml_frame_factory;
extern IActivationFactory *xaml_page_factory;
extern IActivationFactory *xaml_solid_color_brush_factory;
extern IActivationFactory *xaml_acrylic_brush_factory;
extern IActivationFactory *xaml_reveal_border_brush_factory, *xaml_reveal_background_brush_factory;
extern IActivationFactory *xaml_composition_brush_factory;
extern IActivationFactory *xaml_state_trigger_base_factory;
HRESULT xaml_state_trigger_attach(IInspectable *object, IInspectable *grid);
HRESULT xaml_state_trigger_is_active(IInspectable *object, boolean *active);
extern IActivationFactory *xaml_font_family_factory;
HRESULT xaml_create_font_family(HSTRING name, IInspectable **out);
HRESULT xaml_create_xaml_font_family(HSTRING name, IInspectable **out);
HRESULT xaml_font_family_get_face(IFontFamily *family, HSTRING *out);
HRESULT xaml_item_vector_create(IInspectable **out);
void xaml_item_vector_set_changed(IInspectable *iface, void (*changed)(void *), void *context);
HRESULT xaml_resource_vector_create(IResourceDictionaryVector **out);
HRESULT xaml_visual_vector_create(UINT32 kind, IInspectable **out);
HRESULT xaml_set_metadata_property(HSTRING owner, HSTRING name, IInspectable *target, IInspectable *value);
HRESULT xaml_create_scoped_resource_dictionary(const BYTE *data, UINT32 size, UINT32 scope, IInspectable **out);
HRESULT xaml_xbf_type_name(const BYTE *data, UINT32 size, UINT16 id, HSTRING *out);
HRESULT xaml_create_named_visual_object(HSTRING name, BOOL group, IInspectable **out);
HRESULT xaml_visual_group_add_state(IInspectable *group, IInspectable *state);
struct xaml_group_change;
HRESULT xaml_visual_group_begin_change(IInspectable *group, HSTRING name, IInspectable *control, struct xaml_group_change **change);
HRESULT xaml_visual_group_complete_change(struct xaml_group_change *change);
void xaml_visual_group_cancel_change(struct xaml_group_change *change);
extern IActivationFactory *xaml_style_factory;
extern IActivationFactory *xaml_template_selector_factory;
extern IActivationFactory *xaml_user_control_factory;
extern IActivationFactory *xaml_content_control_factory;
extern IActivationFactory *xaml_base_control_factory;
extern IActivationFactory *xaml_image_factory;
HRESULT xaml_image_set_uri(IInspectable *object, HSTRING uri);
HRESULT xaml_deferred_create(IInspectable **out);
HRESULT xaml_deferred_set(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, HSTRING name);
HRESULT xaml_deferred_realize(IInspectable *object, IInspectable **out);
BOOL xaml_deferred_is_unconfigured(IInspectable *object);
extern IActivationFactory *xaml_data_template_factory;
extern IActivationFactory *xaml_binding_helper_factory;
extern IActivationFactory *xaml_control_template_factory;
extern IActivationFactory *xaml_content_presenter_factory;
extern IActivationFactory *xaml_gradient_stop_factory, *xaml_linear_gradient_factory, *xaml_scale_transform_factory, *xaml_composite_transform_factory;
HRESULT xaml_content_presenter_bind(IInspectable *target, IInspectable *owner, HSTRING target_name, HSTRING source_name);
HRESULT xaml_control_template_set_xbf(IControlTemplate *iface, const BYTE *data, UINT32 size, UINT32 section, BOOL needs_resources);
HRESULT xaml_control_template_instantiate(IControlTemplate *iface, IInspectable *owner, IInspectable **out);
extern IActivationFactory *xaml_markup_extension_factory;
HRESULT xaml_data_template_set_xbf(IDataTemplate *iface, IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, BOOL needs_resources);
HRESULT xaml_create_solid_color_brush(__x_ABI_CWine_CXaml_CXamlColor color, IInspectable **out);
HRESULT xaml_box_thickness(__x_ABI_CWine_CXaml_CXamlThickness value, IInspectable **out);
HRESULT xaml_box_corner_radius(__x_ABI_CWine_CXaml_CXamlCornerRadius value, IInspectable **out);
HRESULT xaml_box_grid_length(__x_ABI_CWine_CXaml_CXamlGridLength value, IInspectable **out);
HRESULT xaml_box_visibility(INT32 value, IInspectable **out);
HRESULT xaml_box_audio_category(INT32 value, IInspectable **out);
HRESULT xaml_box_audio_device(INT32 value, IInspectable **out);
HRESULT xaml_box_stereo_packing(INT32 value, IInspectable **out);
HRESULT xaml_box_stereo_render(INT32 value, IInspectable **out);
HRESULT xaml_box_stretch(INT32 value, IInspectable **out);
HRESULT xaml_box_media_state(INT32 value, IInspectable **out);
HRESULT xaml_box_duration(__x_ABI_CWine_CXaml_CXamlDuration value, IInspectable **out);
HRESULT xaml_box_symbol(INT32 value, IInspectable **out);
HRESULT xaml_box_color(__x_ABI_CWine_CXaml_CXamlColor value, IInspectable **out);
extern IActivationFactory *xaml_dependency_object_factory;
extern IActivationFactory *xaml_property_changed_factory;
extern IActivationFactory *xaml_dependency_property_factory;
const WCHAR *xaml_dependency_property_name(void *object);
HRESULT xaml_dependency_property_names(IInspectable *object, HSTRING *owner, HSTRING *name);
HRESULT xaml_setter_collection_create(IInspectable **out);
extern IActivationFactory *xaml_setter_factory;
HRESULT xaml_create_resource_dictionary(BOOL application, IInspectable **out);
extern IActivationFactory *xaml_resource_dictionary_factory;
HRESULT xaml_load_xbf(IInspectable *component, const BYTE *data, UINT32 size, HSTRING base_uri);
HRESULT xaml_load_xbf_section(IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, IInspectable **out);
HRESULT xaml_load_xbf_deferred(IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, IInspectable **out);
HRESULT xaml_load_xbf_resource(IInspectable *component, IInspectable *scope, const BYTE *data, UINT32 size, UINT32 offset, UINT32 end, IInspectable **out);
HRESULT xaml_resource_dictionary_defer(IInspectable *object, IInspectable *component, const BYTE *data,
        UINT32 size, HSTRING key, UINT32 offset, UINT32 end);
HRESULT xaml_create_compositor(IInspectable **out);
HRESULT xaml_style_add_setter(IStyle *style, HSTRING owner, HSTRING name, IInspectable *value, BOOL resource, BOOL theme);
HRESULT xaml_style_add_deferred(IStyle *style, HSTRING owner, HSTRING name, const BYTE *data, UINT32 size, UINT32 section, UINT32 offset, UINT32 end);
typedef HRESULT (*xaml_style_visitor)(void *context, HSTRING owner, HSTRING name, IInspectable *value, UINT32 kind);
HRESULT xaml_style_visit(IStyle *style, xaml_style_visitor visitor, void *context);
HRESULT xaml_text_apply_style(IInspectable *target, IStyle *style);
DOUBLE xaml_scaled_font_size(DOUBLE size, BOOL enabled);
HRESULT xaml_font_icon_set_text_scale(IFontIcon *iface, BOOL enabled);
HRESULT xaml_style_resolve_resource(IInspectable *target, IInspectable *key, IInspectable **value);
HRESULT xaml_parse_font_weight(HSTRING name, UINT16 *weight);
/* The typed ABI declaration is included by the implementation files. */

struct xaml_element;
HRESULT xaml_pivot_click(struct xaml_element *element, POINT point);
struct xaml_name_entry;
struct xaml_member_binding;
struct xaml_element_ops
{
    LONG (*measure)( struct xaml_element *element, HDC dc, LONG width );
    void (*draw)( struct xaml_element *element, HDC dc, const RECT *bounds );
    struct xaml_element *(*hit_test)( struct xaml_element *element, POINT point );
    void (*loaded)( struct xaml_element *element );
};
struct xaml_element
{
    IInspectable ui;
    IInspectable ui4;
    IInspectable ui5;
    IInspectable ui7;
    IInspectable *owner;
    struct xaml_element *parent;
    HWND hwnd;
    RECT bounds;
    const struct xaml_element_ops *ops;
    INT32 grid_row, grid_column, grid_row_span, grid_column_span, z_index;
    DOUBLE canvas_left, canvas_top;
    INT32 local_grid_row, local_grid_column, local_grid_row_span, local_grid_column_span;
    boolean exit_access_key_display;
    boolean hit_test_visible, use_layout_rounding;
    INT32 xy_focus_keyboard_navigation, tab_focus_navigation;
    INT32 visibility;
    INT32 local_visibility;
    INT32 horizontal_alignment, vertical_alignment;
    BOOL has_local_horizontal_alignment, has_local_vertical_alignment;
    BOOL is_template_root;
    INT32 automation_view, automation_landmark, automation_heading;
    DOUBLE width, height, opacity;
    BOOL has_local_width, has_local_height;
    DOUBLE min_width, max_width, min_height, max_height;
    BOOL has_local_min_width, has_local_max_width, has_local_min_height, has_local_max_height;
    DOUBLE margin_left, margin_top, margin_right, margin_bottom;
    __x_ABI_CWine_CXaml_CXamlThickness local_margin;
    __x_ABI_CWine_CXaml_CXamlThickness style_margin, focus_visual_margin;
    BOOL has_local_focus_visual_margin;
    BOOL has_local_margin;
    struct xaml_state_layer *state_layers;
    UINT16 state_text_weight_base;
    boolean state_text_selection_base;
    DOUBLE state_font_size_base;
    __x_ABI_CWine_CXaml_CXamlThickness state_padding_base;
    BOOL state_padding_saved;
    BOOL state_text_weight_saved, state_text_selection_saved, state_font_size_saved, state_text_applying;
    IInspectable *transitions, *tooltip, *keyboard_accelerators, *attached_flyout, *render_transform;
    IInspectable *visual_state_host;
    IWeakReference *xbf_binding_connector;
    DOUBLE transform_origin_x, transform_origin_y;
    IInspectable *data_context;
    IDataTemplateExtension *template_extension;
    IInspectable *template_component;
    IXamlBinding *command_binding, *visibility_binding, *style_binding, *enabled_binding, *text_binding, *width_binding, *height_binding, *min_width_binding, *min_height_binding, *max_width_binding, *max_height_binding;
    IInspectable *binding_style_value;
    IXamlNotifyPropertyChanged *text_binding_source;
    IXamlPropertyChangedHandler *text_binding_handler;
    EventRegistrationToken text_binding_token;
    BOOL has_data_context;
    HSTRING uid;
    HSTRING access_key;
    HSTRING automation_id, automation_name;
    struct xaml_name_entry *names;
    struct xaml_member_binding *member_bindings;
    struct xaml_context_handler *context_handlers, *tap_handlers, *access_key_handlers, *key_handlers, *right_tap_handlers;
    INT64 next_context_token;
    BOOL has_name_scope;
};
HRESULT xaml_element_vector_create(struct xaml_element *parent, IElementVector **out);
void xaml_element_vector_detach(IElementVector *vector);
void xaml_element_vector_loaded(IElementVector *vector);
void xaml_framework_loaded(IInspectable *inner);
void xaml_framework_layout_updated(struct xaml_element *element);
struct xaml_element *xaml_framework_template_root(IInspectable *inner);
HRESULT xaml_visual_state_host(IInspectable *target, BOOL create, IInspectable **out);
HRESULT xaml_control_template_root(IInspectable *target, IInspectable **out);
extern IActivationFactory *xaml_rectangle_factory;
extern IActivationFactory *xaml_canvas_factory;
extern IActivationFactory *xaml_media_element_factory;
extern IActivationFactory *xaml_dispatcher_timer_factory;
extern IActivationFactory *xaml_composition_target_factory;
extern IActivationFactory *xaml_swap_chain_panel_factory;
extern IActivationFactory *xaml_grid_factory, *xaml_column_definition_factory, *xaml_row_definition_factory;
extern IActivationFactory *xaml_list_view_factory;
extern IActivationFactory *xaml_items_control_factory;
extern IActivationFactory *xaml_items_panel_template_factory;
HRESULT xaml_items_panel_template_set_xbf(IItemsPanelTemplate *iface, IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, BOOL needs_resources);
extern IActivationFactory *xaml_collection_changed_factory;
extern IActivationFactory *xaml_framework_statics_factory;
extern IActivationFactory *xaml_ui_element_statics_factory;
HRESULT xaml_visibility_property(IInspectable **out);
extern IActivationFactory *xaml_scroll_viewer_factory;
extern IActivationFactory *xaml_hyperlink_button_factory;
HRESULT xaml_data_context_property(IInspectable **out);
HRESULT xaml_height_property(IInspectable **out);
HRESULT xaml_list_view_click(struct xaml_element *element, POINT point);
extern IActivationFactory *xaml_transition_collection_factory, *xaml_reposition_transition_factory;
extern IActivationFactory *xaml_add_delete_transition_factory, *xaml_content_transition_factory, *xaml_reorder_transition_factory;
extern IActivationFactory *xaml_brush_transition_factory;
HRESULT xaml_grid_add_definition(IInspectable *collection, IInspectable *definition);
HRESULT xaml_definition_bind_length(IInspectable *object, IXamlBinding *binding);
HRESULT xaml_grid_set_visual_states(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset);
HRESULT xaml_grid_set_named_groups(IInspectable *object, IInspectable *groups);
HRESULT xaml_grid_get_named_groups(IInspectable *object, IInspectable **groups);
HRESULT xaml_grid_bind_background(IInspectable *target, IInspectable *owner);
HRESULT xaml_xbf_read_adaptive_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
                                       IInspectable *root, IInspectable *application, DOUBLE *min_width, DOUBLE *min_height);
HRESULT xaml_xbf_connect_adaptive_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, IComponentConnector *connector, IAdaptiveTrigger **trigger);
HRESULT xaml_xbf_connect_custom_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, IComponentConnector *connector, IInspectable **trigger);
HRESULT xaml_adaptive_trigger_create(DOUBLE width, DOUBLE height, IAdaptiveTrigger **out);
HRESULT xaml_xbf_named_state_connection(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                         UINT32 ordinal, HSTRING *name, UINT32 *connection, UINT32 *group, BOOL *is_group);
HRESULT xaml_grid_set_adaptive_states(IInspectable *object, const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                      IInspectable *root, IInspectable *application, IComponentConnector *connector);
HRESULT xaml_grid_validate_visual_states(IInspectable *object);
HRESULT xaml_grid_evaluate_adaptive_states(IInspectable *object, IInspectable *control, DOUBLE width, DOUBLE height);
HRESULT xaml_grid_find_visual_state(IInspectable *object, HSTRING name, UINT32 *group, UINT32 **setters, UINT32 *setter_count, BOOL *has_transitions);
HRESULT xaml_grid_read_visual_setter(IInspectable *object, UINT32 offset, HSTRING *target, IInspectable **value);
HRESULT xaml_grid_resolve_visual_setter(IInspectable *object, UINT32 offset, IInspectable **target,
                                        HSTRING *property, IInspectable **value);
HRESULT xaml_grid_go_to_visual_state(IInspectable *object, IInspectable *control, HSTRING name, boolean use_transitions, boolean *found);
HRESULT xaml_xbf_find_visual_state(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                   HSTRING name, UINT32 *group, UINT32 **setters, UINT32 *setter_count, BOOL *has_transitions);
HRESULT xaml_xbf_read_visual_setter(const BYTE *data, UINT32 size, UINT32 section, UINT32 offset,
                                    IInspectable *scope, HSTRING *target, IInspectable **value);
extern const GUID xaml_iid_ui_element;
extern const GUID xaml_iid_ui_element4;
extern const GUID xaml_iid_ui_element5;
extern const GUID xaml_iid_framework_element7;
extern const GUID xaml_iid_ui_element7;
extern const GUID xaml_iid_dependency_object;
extern const GUID xaml_iid_dependency_object2;
HRESULT xaml_create_dependency_base(IInspectable *outer, IInspectable **inner, IInspectable **dependency);
HRESULT xaml_create_framework_base(IInspectable *outer, struct xaml_element *element, IInspectable **inner, IInspectable **framework, IInspectable **dependency);
void xaml_element_init( struct xaml_element *element, IInspectable *owner, const struct xaml_element_ops *ops );
void xaml_element_cleanup(struct xaml_element *element);
HRESULT xaml_element_get_keyboard_accelerators(struct xaml_element *element, IInspectable **out);
HRESULT xaml_register_name(IInspectable *root, HSTRING name, IInspectable *object);
HRESULT xaml_find_name(struct xaml_element *element, HSTRING name, IInspectable **out);
HRESULT xaml_name_scope_mark(IInspectable *root, struct xaml_name_entry **mark, BOOL *had_scope);
void xaml_name_scope_rollback(IInspectable *root, struct xaml_name_entry *mark, BOOL had_scope);
struct xaml_element *xaml_element_from_interface( IInspectable *iface );
void xaml_element_invalidate( struct xaml_element *element );
void xaml_element_set_local_visibility(struct xaml_element *element, INT32 value);
HRESULT xaml_element_set_access_key(struct xaml_element *element, HSTRING value);
void xaml_element_set_local_margin(struct xaml_element *element, __x_ABI_CWine_CXaml_CXamlThickness value);
void xaml_element_set_style_margin(struct xaml_element *element, __x_ABI_CWine_CXaml_CXamlThickness value);
void xaml_element_set_style_alignment(struct xaml_element *element, INT32 horizontal, INT32 vertical);
enum xaml_state_property { XAML_STATE_VISIBILITY, XAML_STATE_MARGIN, XAML_STATE_GRID_ROW, XAML_STATE_GRID_COLUMN, XAML_STATE_GRID_ROW_SPAN, XAML_STATE_GRID_COLUMN_SPAN, XAML_STATE_TEXT_WEIGHT, XAML_STATE_TEXT_SELECTION, XAML_STATE_FONT_SIZE, XAML_STATE_PADDING };
union xaml_state_value { INT32 visibility, integer; DOUBLE number; __x_ABI_CWine_CXaml_CXamlThickness margin; };
HRESULT xaml_element_add_state_layer(struct xaml_element *element, enum xaml_state_property property,
                                     union xaml_state_value value, struct xaml_state_layer **out);
void xaml_element_remove_state_layer(struct xaml_element *element, struct xaml_state_layer *layer);
void xaml_inset_rect(RECT *rect, __x_ABI_CWine_CXaml_CXamlThickness padding);
BOOL xaml_border_regions(HDC dc, const RECT *bounds, __x_ABI_CWine_CXaml_CXamlCornerRadius radius, __x_ABI_CWine_CXaml_CXamlThickness thickness, RECT *inner, HRGN *outside, HRGN *inside, HRGN *ring);
LONG xaml_element_measure( struct xaml_element *element, HDC dc, LONG width );
LONG xaml_element_measure_width(struct xaml_element *element, HDC dc, LONG available);
void xaml_element_draw( struct xaml_element *element, HDC dc, const RECT *bounds );
HRESULT xaml_element_set_opacity( IInspectable *object, DOUBLE opacity );
HRESULT xaml_element_bind_member(IInspectable *target, HSTRING owner, HSTRING name, IXamlBinding *binding);
HRESULT xaml_element_key_down(struct xaml_element *element, UINT key, LPARAM status, BOOL *handled);
HRESULT xaml_element_right_tapped(struct xaml_element *element, POINT point, BOOL *handled);
HRESULT xaml_draw_element_to_hdc(IInspectable *object, HDC dc, const RECT *bounds);
void xaml_brush_fill( IInspectable *brush, HDC dc, const RECT *bounds );
BOOL xaml_gradient_fill(IInspectable *brush, HDC dc, const RECT *bounds);
void xaml_element_loaded( struct xaml_element *element );
HRESULT xaml_window_focus_element(struct xaml_element *element, boolean *focused);
struct xaml_element *xaml_element_hit_test( struct xaml_element *element, POINT point );
LONG xaml_panel_measure( struct xaml_element *element, HDC dc, LONG width );
void xaml_panel_draw( struct xaml_element *element, HDC dc, const RECT *bounds );
LONG xaml_panel_measure_width( struct xaml_element *element, HDC dc, LONG width );
struct xaml_element *xaml_panel_hit_test( struct xaml_element *element, POINT point );
LONG xaml_text_measure( struct xaml_element *element, HDC dc, LONG width );
void xaml_text_draw( struct xaml_element *element, HDC dc, const RECT *bounds );
LONG xaml_text_measure_width(struct xaml_element *element, HDC dc);
LONG xaml_button_measure( struct xaml_element *element, HDC dc, LONG width );
void xaml_button_draw( struct xaml_element *element, HDC dc, const RECT *bounds );
HRESULT xaml_button_click( struct xaml_element *element );
HRESULT xaml_lifecycle_get_core_window( ICoreWindow **value );
void xaml_window_cleanup(void);

extern IActivationFactory *color_helper_factory;
extern IActivationFactory *xaml_application_factory;
extern IActivationFactory *xaml_button_factory;
extern IActivationFactory *xaml_button_base_factory;
HRESULT xaml_button_command_property(IInspectable **out);
HRESULT xaml_binding_resolve(struct xaml_element *element, IXamlBinding *binding, IInspectable **out);
HRESULT xaml_binding_resolve_command(struct xaml_element *element, IInspectable **out);
HRESULT xaml_binding_update_visibility(struct xaml_element *element);
HRESULT xaml_binding_update_dimensions(struct xaml_element *element);
HRESULT xaml_binding_update_style(struct xaml_element *element);
HRESULT xaml_binding_update_enabled(struct xaml_element *element);
HRESULT xaml_binding_update_text(struct xaml_element *element);
HRESULT xaml_binding_set_weak_source(IXamlBinding *binding, IInspectable *source);
HRESULT xaml_template_binding_create(IInspectable **out);
void xaml_binding_clear_text_subscription(struct xaml_element *element);
extern IActivationFactory *xaml_window_factory;
extern IActivationFactory *xaml_stack_panel_factory;
extern IActivationFactory *xaml_panel_factory;
extern IActivationFactory *xaml_text_block_factory;
HRESULT xaml_create_application( IInspectable *outer, IInspectable **inner, IInspectable **instance );
HRESULT xaml_get_core_application_factory( REFIID iid, void **out );
HRESULT xaml_lifecycle_start( IApplicationInitializationCallback *callback );
HRESULT xaml_lifecycle_request_exit(void);
HRESULT xaml_lifecycle_set_application( IInspectable *outer, IApplication *application );
HRESULT xaml_lifecycle_get_application( IInspectable **value );
HRESULT xaml_lifecycle_get_current_application( IInspectable **value, BOOL *has_run );
HRESULT xaml_page_navigated_to(IInspectable *page, __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName type, IInspectable *parameter);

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

HRESULT xaml_create_independent_input(HWND presentation, UINT32 types, IInspectable **out);
