/* Windows.UI.Xaml.Controls.TextBlock.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include <math.h>
#include <stdlib.h>
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.ui.viewmanagement.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);

HRESULT xaml_parse_font_weight(HSTRING name, UINT16 *weight)
{
    static const struct { const WCHAR *name; UINT16 value; } weights[] = {
        {L"Thin", 100}, {L"ExtraLight", 200}, {L"UltraLight", 200}, {L"Light", 300},
        {L"SemiLight", 350}, {L"Normal", 400}, {L"Regular", 400}, {L"Medium", 500},
        {L"SemiBold", 600}, {L"DemiBold", 600}, {L"Bold", 700}, {L"ExtraBold", 800},
        {L"UltraBold", 800}, {L"Black", 900}, {L"Heavy", 900}, {L"ExtraBlack", 950}, {L"UltraBlack", 950}
    };
    UINT32 i;
    if (!weight) return E_POINTER;
    for (i = 0; i < ARRAY_SIZE(weights); ++i)
        if (!_wcsicmp(WindowsGetStringRawBuffer(name, NULL), weights[i].name)) { *weight = weights[i].value; return S_OK; }
    return E_INVALIDARG;
}

struct text_block
{
    ITextBlock text_block;
    ITextBlock2 text_block2;
    struct xaml_element element;
    LONG ref;
    HSTRING text;
    IInspectable *foreground;
    IFontFamily *font_family;
    IInspectable *framework_inner, *framework, *dependency;
    IInspectable *foreground_theme;
    DOUBLE font_size;
    __x_ABI_CWine_CXaml_CXamlThickness padding;
    INT32 trimming;
    INT32 wrapping;
    INT32 optical_alignment;
    INT32 text_alignment, character_spacing;
    UINT16 font_weight;
    boolean is_text_selection_enabled, text_scale_enabled;
    UINT32 local_properties;
};
enum text_property_bits { TEXT_FONT_SIZE = 1, TEXT_FONT_FAMILY = 2, TEXT_FONT_WEIGHT = 4,
                          TEXT_FOREGROUND = 8, TEXT_WRAPPING = 16, TEXT_TRIMMING = 32, TEXT_OPTICAL = 64, TEXT_SPACING = 128 };
static struct text_block *impl_from_text( ITextBlock *iface )
{
    return CONTAINING_RECORD( iface, struct text_block, text_block );
}
static HRESULT WINAPI text_QueryInterface( ITextBlock *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &xaml_iid_ui_element )) *out = &impl_from_text( iface )->element.ui;
    else if (IsEqualGUID( iid, &IID_ITextBlock2 )) *out = &impl_from_text( iface )->text_block2;
    else if (IsEqualGUID( iid, &xaml_iid_ui_element4 )) *out = &impl_from_text( iface )->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &impl_from_text( iface )->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &impl_from_text( iface )->element.ui7;
    else if (IsEqualGUID( iid, &IID_IFrameworkElement )) *out = impl_from_text(iface)->framework;
    else if (IsEqualGUID(iid, &xaml_iid_dependency_object2) || (IsEqualGUID(iid, &IID_IFrameworkElement2) || IsEqualGUID(iid, &IID_IFrameworkElement3))) return IInspectable_QueryInterface(impl_from_text(iface)->framework_inner, iid, out);
    else if (IsEqualGUID( iid, &xaml_iid_dependency_object )) *out = impl_from_text(iface)->dependency;
    else if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_ITextBlock )) *out = iface;
    else return E_NOINTERFACE;
    ITextBlock_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI text_AddRef( ITextBlock *iface ) { return InterlockedIncrement( &impl_from_text( iface )->ref ); }
static ULONG WINAPI text_Release( ITextBlock *iface )
{
    struct text_block *text = impl_from_text( iface );
    ULONG ref = InterlockedDecrement( &text->ref );
    if (!ref) { WindowsDeleteString( text->text ); if (text->foreground) IInspectable_Release(text->foreground); if (text->foreground_theme) IInspectable_Release(text->foreground_theme); if (text->font_family) IFontFamily_Release(text->font_family); if (text->framework_inner) IInspectable_Release(text->framework_inner); xaml_element_cleanup(&text->element); free( text ); }
    return ref;
}
static HRESULT WINAPI text_GetIids( ITextBlock *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI text_GetRuntimeClassName( ITextBlock *iface, HSTRING *name )
{
    static const WCHAR class_name[] = L"Windows.UI.Xaml.Controls.TextBlock";
    if (!name) return E_POINTER;
    return WindowsCreateString( class_name, ARRAY_SIZE( class_name ) - 1, name );
}
static HRESULT WINAPI text_GetTrustLevel( ITextBlock *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI text_get_FontSize( ITextBlock *iface, DOUBLE *value )
{
    if (!value) return E_POINTER;
    *value = impl_from_text( iface )->font_size;
    return S_OK;
}
static HRESULT WINAPI text_put_FontSize( ITextBlock *iface, DOUBLE value )
{
    struct text_block *text = impl_from_text(iface);
    DOUBLE previous = text->font_size;
    if (!(value > 0.0)) return E_INVALIDARG;
    if (text->element.state_font_size_saved && !text->element.state_text_applying) text->element.state_font_size_base = value;
    else text->font_size = value;
    if (!text->element.state_text_applying) text->local_properties |= TEXT_FONT_SIZE;
    if (text->font_size != previous) xaml_element_invalidate(&text->element);
    return S_OK;
}
static HRESULT WINAPI text_get_Text( ITextBlock *iface, HSTRING *value )
{
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl_from_text( iface )->text, value );
}
static HRESULT WINAPI text_put_Text( ITextBlock *iface, HSTRING value )
{
    struct text_block *text = impl_from_text( iface );
    HSTRING copy;
    HRESULT hr;
    if (FAILED( hr = WindowsDuplicateString( value, &copy ))) return hr;
    WindowsDeleteString( text->text );
    text->text = copy;
    xaml_element_invalidate( &text->element );
    return S_OK;
}
#define STUB_PROP(name, type) \
    static HRESULT WINAPI text_get_##name( ITextBlock *iface, type *value ) { return E_NOTIMPL; } \
    static HRESULT WINAPI text_put_##name( ITextBlock *iface, type value ) { return E_NOTIMPL; }
#define STUB_GET(name, type) static HRESULT WINAPI text_get_##name( ITextBlock *iface, type *value ) { return E_NOTIMPL; }
STUB_PROP( FontStyle, INT32 )
STUB_PROP( FontStretch, INT32 )
static HRESULT WINAPI text_get_CharacterSpacing(ITextBlock *iface, INT32 *out)
{ if (!out) return E_POINTER; *out = impl_from_text(iface)->character_spacing; return S_OK; }
static HRESULT WINAPI text_put_CharacterSpacing(ITextBlock *iface, INT32 value)
{ struct text_block *text = impl_from_text(iface); text->character_spacing = value; text->local_properties |= TEXT_SPACING; xaml_element_invalidate(&text->element); return S_OK; }
STUB_GET( Inlines, IInspectable * )
STUB_PROP( LineHeight, DOUBLE )
STUB_PROP( LineStackingStrategy, INT32 )
static HRESULT WINAPI text_get_IsTextSelectionEnabled(ITextBlock *iface, boolean *out) { if (!out) return E_POINTER; *out=impl_from_text(iface)->is_text_selection_enabled; return S_OK; }
static HRESULT WINAPI text_put_IsTextSelectionEnabled(ITextBlock *iface, boolean value) { struct text_block *text=impl_from_text(iface); if (text->element.state_text_selection_saved && !text->element.state_text_applying) text->element.state_text_selection_base=!!value; else text->is_text_selection_enabled=!!value; return S_OK; }
STUB_GET( SelectedText, HSTRING )
STUB_GET( ContentStart, IInspectable * )
STUB_GET( ContentEnd, IInspectable * )
STUB_GET( SelectionStart, IInspectable * )
STUB_GET( SelectionEnd, IInspectable * )
STUB_GET( BaselineOffset, DOUBLE )
#undef STUB_PROP
#undef STUB_GET
static HRESULT WINAPI text_get_Padding(ITextBlock *iface, __x_ABI_CWine_CXaml_CXamlThickness *value)
{ if (!value) return E_POINTER; *value = impl_from_text(iface)->padding; return S_OK; }
static HRESULT WINAPI text_put_Padding(ITextBlock *iface, __x_ABI_CWine_CXaml_CXamlThickness value)
{
    if (!isfinite(value.left) || !isfinite(value.top) || !isfinite(value.right) || !isfinite(value.bottom) ||
        value.left < 0 || value.top < 0 || value.right < 0 || value.bottom < 0) return E_INVALIDARG;
    impl_from_text(iface)->padding = value; xaml_element_invalidate(&impl_from_text(iface)->element); return S_OK;
}
static HRESULT WINAPI text_get_TextAlignment(ITextBlock *iface, INT32 *value)
{ if (!value) return E_POINTER; *value = impl_from_text(iface)->text_alignment; return S_OK; }
static HRESULT WINAPI text_put_TextAlignment(ITextBlock *iface, INT32 value)
{ if (value < 0 || value > 3) return E_INVALIDARG; impl_from_text(iface)->text_alignment = value; xaml_element_invalidate(&impl_from_text(iface)->element); return S_OK; }
static HRESULT WINAPI text_get_FontFamily(ITextBlock *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = (IInspectable *)impl_from_text(iface)->font_family; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI text_put_FontFamily(ITextBlock *iface, IInspectable *value)
{
    struct text_block *text = impl_from_text(iface);
    IFontFamily *family = NULL, *old;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IFontFamily, (void **)&family))) return hr;
    old = text->font_family; text->font_family = family;
    text->local_properties |= TEXT_FONT_FAMILY;
    if (old) IFontFamily_Release(old);
    xaml_element_invalidate(&text->element);
    return S_OK;
}
static HRESULT WINAPI text_get_FontWeight(ITextBlock *iface, UINT16 *out) { if (!out) return E_POINTER; *out = impl_from_text(iface)->font_weight; return S_OK; }
static HRESULT WINAPI text_put_FontWeight(ITextBlock *iface, UINT16 value) { struct text_block *text=impl_from_text(iface); if (value > 999) return E_INVALIDARG; if (text->element.state_text_weight_saved && !text->element.state_text_applying) text->element.state_text_weight_base=value; else text->font_weight=value; if (!text->element.state_text_applying) text->local_properties |= TEXT_FONT_WEIGHT; xaml_element_invalidate(&text->element); return S_OK; }
static HRESULT WINAPI text_get_Foreground(ITextBlock *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = impl_from_text(iface)->foreground; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI text_put_Foreground(ITextBlock *iface, IInspectable *value)
{
    struct text_block *text = impl_from_text(iface);
    IInspectable *old = text->foreground;
    IBrush *brush = NULL;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush))) return hr;
    if (brush) IBrush_Release(brush);
    if (value) IInspectable_AddRef(value);
    text->foreground = value;
    text->local_properties |= TEXT_FOREGROUND;
    if (old) IInspectable_Release(old);
    xaml_element_invalidate(&text->element);
    return S_OK;
}
static HRESULT WINAPI text_get_TextWrapping(ITextBlock *iface, INT32 *out) { if (!out) return E_POINTER; *out = impl_from_text(iface)->wrapping; return S_OK; }
static HRESULT WINAPI text_put_TextWrapping(ITextBlock *iface, INT32 value) { if (value < 1 || value > 3) return E_INVALIDARG; impl_from_text(iface)->wrapping = value; impl_from_text(iface)->local_properties |= TEXT_WRAPPING; xaml_element_invalidate(&impl_from_text(iface)->element); return S_OK; }
static HRESULT WINAPI text_get_TextTrimming(ITextBlock *iface, INT32 *out) { if (!out) return E_POINTER; *out = impl_from_text(iface)->trimming; return S_OK; }
static HRESULT WINAPI text_put_TextTrimming(ITextBlock *iface, INT32 value) { if (value < 0 || value > 3) return E_INVALIDARG; impl_from_text(iface)->trimming = value; impl_from_text(iface)->local_properties |= TEXT_TRIMMING; xaml_element_invalidate(&impl_from_text(iface)->element); return S_OK; }
static HRESULT WINAPI text_add_SelectionChanged( ITextBlock *iface, IUnknown *handler, EventRegistrationToken *token ) { return E_NOTIMPL; }
static HRESULT WINAPI text_remove_SelectionChanged( ITextBlock *iface, EventRegistrationToken token ) { return E_NOTIMPL; }
static HRESULT WINAPI text_add_ContextMenuOpening( ITextBlock *iface, IUnknown *handler, EventRegistrationToken *token ) { return E_NOTIMPL; }
static HRESULT WINAPI text_remove_ContextMenuOpening( ITextBlock *iface, EventRegistrationToken token ) { return E_NOTIMPL; }
static HRESULT WINAPI text_SelectAll( ITextBlock *iface ) { return E_NOTIMPL; }
static HRESULT WINAPI text_Select( ITextBlock *iface, IInspectable *start, IInspectable *end ) { return E_NOTIMPL; }
static HRESULT WINAPI text_Focus( ITextBlock *iface, INT32 state, boolean *result ) { return E_NOTIMPL; }
DEFINE_IINSPECTABLE_(text2, ITextBlock2, struct text_block, from_text2, text_block2, &impl->text_block)
static HRESULT WINAPI text2_get_object(ITextBlock2 *iface, IInspectable **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI text2_set_object(ITextBlock2 *iface, IInspectable *value) { return E_NOTIMPL; }
static HRESULT WINAPI text2_get_int(ITextBlock2 *iface, INT32 *out) { if (!out) return E_POINTER; *out = 0; return E_NOTIMPL; }
static HRESULT WINAPI text2_set_int(ITextBlock2 *iface, INT32 value) { return E_NOTIMPL; }
static HRESULT WINAPI text2_get_bool(ITextBlock2 *iface, boolean *out) { if (!out) return E_POINTER; *out = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI text2_set_bool(ITextBlock2 *iface, boolean value) { return E_NOTIMPL; }
static HRESULT WINAPI text2_get_optical(ITextBlock2 *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_text2(iface)->optical_alignment; return S_OK; }
static HRESULT WINAPI text2_set_optical(ITextBlock2 *iface, INT32 value)
{ struct text_block *text = from_text2(iface); if (value < 0 || value > 1) return E_INVALIDARG; text->optical_alignment = value; text->local_properties |= TEXT_OPTICAL; xaml_element_invalidate(&text->element); return S_OK; }
static const ITextBlock2Vtbl text2_vtbl = {text2_QueryInterface, text2_AddRef, text2_Release, text2_GetIids, text2_GetRuntimeClassName, text2_GetTrustLevel,
    text2_get_object, text2_set_object, text2_get_int, text2_set_int, text2_get_int, text2_set_int, text2_get_optical, text2_set_optical,
    text2_get_bool, text2_set_bool, text2_get_int, text2_set_int};
static const ITextBlockVtbl text_vtbl =
{
    text_QueryInterface, text_AddRef, text_Release, text_GetIids, text_GetRuntimeClassName, text_GetTrustLevel,
    text_get_FontSize, text_put_FontSize, text_get_FontFamily, text_put_FontFamily, text_get_FontWeight,
    text_put_FontWeight, text_get_FontStyle, text_put_FontStyle, text_get_FontStretch, text_put_FontStretch,
    text_get_CharacterSpacing, text_put_CharacterSpacing, text_get_Foreground, text_put_Foreground,
    text_get_TextWrapping, text_put_TextWrapping, text_get_TextTrimming, text_put_TextTrimming,
    text_get_TextAlignment, text_put_TextAlignment, text_get_Text, text_put_Text, text_get_Inlines,
    text_get_Padding, text_put_Padding, text_get_LineHeight, text_put_LineHeight, text_get_LineStackingStrategy,
    text_put_LineStackingStrategy, text_get_IsTextSelectionEnabled, text_put_IsTextSelectionEnabled,
    text_get_SelectedText, text_get_ContentStart, text_get_ContentEnd, text_get_SelectionStart,
    text_get_SelectionEnd, text_get_BaselineOffset, text_add_SelectionChanged, text_remove_SelectionChanged,
    text_add_ContextMenuOpening, text_remove_ContextMenuOpening, text_SelectAll, text_Select, text_Focus
};

struct text_style_values
{
    IInspectable *target, *foreground, *foreground_theme;
    IFontFamily *family;
    DOUBLE size;
    UINT16 weight;
    INT32 wrapping, trimming, optical, horizontal, vertical, spacing;
    boolean text_scale_enabled;
    __x_ABI_CWine_CXaml_CXamlThickness margin;
};
static HRESULT visit_text_style(void *context, HSTRING owner, HSTRING name, IInspectable *raw, UINT32 kind)
{
    struct text_style_values *style = context;
    const WCHAR *property = WindowsGetStringRawBuffer(name, NULL);
    IInspectable *value = raw, *resolved = NULL;
    IPropertyValue *boxed = NULL;
    IFontFamily *family = NULL;
    IBrush *brush = NULL;
    HSTRING string = NULL;
    FLOAT single;
    INT32 number;
    HRESULT hr;
    TRACE("style property %s.%s kind %u\n", debugstr_hstring(owner), debugstr_hstring(name), kind);
    if (kind == 2)
    {
        if (wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") || wcscmp(property, L"Foreground")) return E_NOTIMPL;
        if (style->foreground_theme) IInspectable_Release(style->foreground_theme);
        style->foreground_theme = raw; IInspectable_AddRef(raw);
    }
    if (kind == 1 || kind == 2)
    {
        if (FAILED(hr = xaml_style_resolve_resource(style->target, raw, &resolved))) return hr;
        value = resolved;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") && !wcscmp(property, L"Margin"))
    {
        IThicknessReference *reference = NULL;
        hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &style->margin);
        if (reference) IThicknessReference_Release(reference);
        if (resolved) IInspectable_Release(resolved);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        (!wcscmp(property, L"HorizontalAlignment") || !wcscmp(property, L"VerticalAlignment")))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &number);
        if (SUCCEEDED(hr) && (number < 0 || number > 3)) hr = E_INVALIDARG;
        if (SUCCEEDED(hr))
        { if (!wcscmp(property, L"HorizontalAlignment")) style->horizontal = number; else style->vertical = number; }
        if (boxed) IPropertyValue_Release(boxed);
        if (resolved) IInspectable_Release(resolved);
        return hr;
    }
    if (wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock"))
    { if (resolved) IInspectable_Release(resolved); return E_NOTIMPL; }
    if (!wcscmp(property, L"Foreground"))
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IBrush, (void **)&brush) : E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            if (style->foreground) IInspectable_Release(style->foreground);
            style->foreground = value; IInspectable_AddRef(value);
        }
    }
    else if (!wcscmp(property, L"FontFamily") && value &&
             SUCCEEDED(IInspectable_QueryInterface(value, &IID_IFontFamily, (void **)&family)))
    {
        if (style->family) IFontFamily_Release(style->family);
        style->family = family; family = NULL; hr = S_OK;
    }
    else
    {
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr) && !wcscmp(property, L"FontFamily"))
        {
            hr = IPropertyValue_GetString(boxed, &string);
            if (SUCCEEDED(hr)) hr = xaml_create_xaml_font_family(string, (IInspectable **)&family);
            if (SUCCEEDED(hr)) { if (style->family) IFontFamily_Release(style->family); style->family = family; family = NULL; }
        }
        else if (SUCCEEDED(hr) && !wcscmp(property, L"FontWeight"))
        {
            hr = IPropertyValue_GetString(boxed, &string);
            if (SUCCEEDED(hr)) hr = xaml_parse_font_weight(string, &style->weight);
        }
        else if (SUCCEEDED(hr) && !wcscmp(property, L"FontSize"))
        {
            hr = IPropertyValue_GetDouble(boxed, &style->size);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) style->size = single;
            if (SUCCEEDED(hr) && !(style->size > 0)) hr = E_INVALIDARG;
        }
        else if (SUCCEEDED(hr) && !wcscmp(property, L"IsTextScaleFactorEnabled"))
        { hr = IPropertyValue_GetBoolean(boxed, &style->text_scale_enabled); }
        else if (SUCCEEDED(hr) && !wcscmp(property, L"CharacterSpacing"))
        { hr = IPropertyValue_GetInt32(boxed, &style->spacing); }
        else if (SUCCEEDED(hr) && (!wcscmp(property, L"TextWrapping") || !wcscmp(property, L"TextTrimming") || !wcscmp(property, L"OpticalMarginAlignment") ||
                                  !wcscmp(property, L"LineStackingStrategy") || !wcscmp(property, L"TextLineBounds")))
        {
            hr = IPropertyValue_GetInt32(boxed, &number);
            if (SUCCEEDED(hr) && !wcscmp(property, L"TextWrapping"))
            { if (number < 1 || number > 3) hr = E_INVALIDARG; else style->wrapping = number; }
            else if (SUCCEEDED(hr) && !wcscmp(property, L"TextTrimming"))
            { if (number < 0 || number > 3) hr = E_INVALIDARG; else style->trimming = number; }
            else if (SUCCEEDED(hr) && !wcscmp(property, L"OpticalMarginAlignment"))
            { if (number < 0 || number > 1) hr = E_INVALIDARG; else style->optical = number; }
            else if (SUCCEEDED(hr) && number) hr = E_NOTIMPL;
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
    }
    WindowsDeleteString(string);
    if (boxed) IPropertyValue_Release(boxed);
    if (brush) IBrush_Release(brush);
    if (family) IFontFamily_Release(family);
    if (resolved) IInspectable_Release(resolved);
    TRACE("style property %s result %#lx\n", debugstr_hstring(name), hr);
    return hr;
}
HRESULT xaml_text_apply_style(IInspectable *target, IStyle *style)
{
    struct text_style_values values = {0};
    struct text_block *text;
    ITextBlock *iface;
    TypeName target_type = {0};
    HRESULT hr;
    if (!target) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(target, &IID_ITextBlock, (void **)&iface))) return hr;
    if (iface->lpVtbl != &text_vtbl) { ITextBlock_Release(iface); return E_NOINTERFACE; }
    text = impl_from_text(iface);
    values.target = target; values.text_scale_enabled = TRUE; values.size = 14.0; values.weight = 400; values.wrapping = 1; values.horizontal = values.vertical = 3;
    if (style)
    {
        hr = IStyle_get_TargetType(style, &target_type);
        if (SUCCEEDED(hr) && !WindowsIsStringEmpty(target_type.Name) &&
            wcscmp(WindowsGetStringRawBuffer(target_type.Name, NULL), L"Windows.UI.Xaml.Controls.TextBlock")) hr = E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = xaml_style_visit(style, visit_text_style, &values);
        WindowsDeleteString(target_type.Name);
    }
    else hr = S_OK;
    if (SUCCEEDED(hr))
    {
        if (!(text->local_properties & TEXT_FONT_SIZE)) { if (text->element.state_font_size_saved) text->element.state_font_size_base=values.size; else text->font_size=values.size; }
        if (!(text->local_properties & TEXT_FONT_WEIGHT)) { if (text->element.state_text_weight_saved) text->element.state_text_weight_base = values.weight; else text->font_weight = values.weight; }
        if (!(text->local_properties & TEXT_WRAPPING)) text->wrapping = values.wrapping;
        if (!(text->local_properties & TEXT_TRIMMING)) text->trimming = values.trimming;
        if (!(text->local_properties & TEXT_OPTICAL)) text->optical_alignment = values.optical;
        if (!(text->local_properties & TEXT_SPACING)) text->character_spacing = values.spacing;
        text->text_scale_enabled = values.text_scale_enabled;
        xaml_element_set_style_margin(&text->element, values.margin);
        xaml_element_set_style_alignment(&text->element, values.horizontal, values.vertical);
        if (!(text->local_properties & TEXT_FONT_FAMILY))
        { if (text->font_family) IFontFamily_Release(text->font_family); text->font_family = values.family; values.family = NULL; }
        if (!(text->local_properties & TEXT_FOREGROUND))
        { if (text->foreground) IInspectable_Release(text->foreground); text->foreground = values.foreground; values.foreground = NULL;
          if (text->foreground_theme) IInspectable_Release(text->foreground_theme); text->foreground_theme = values.foreground_theme; values.foreground_theme = NULL; }
        xaml_element_invalidate(&text->element);
    }
    if (values.family) IFontFamily_Release(values.family);
    if (values.foreground) IInspectable_Release(values.foreground);
    if (values.foreground_theme) IInspectable_Release(values.foreground_theme);
    ITextBlock_Release(iface);
    return hr;
}

struct text_factory { IActivationFactory activation; LONG ref; };
static struct text_factory *impl_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct text_factory, activation );
}
static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID( iid, &IID_IUnknown ) && !IsEqualGUID( iid, &IID_IInspectable ) &&
        !IsEqualGUID( iid, &IID_IAgileObject ) && !IsEqualGUID( iid, &IID_IActivationFactory )) return E_NOINTERFACE;
    *out = iface;
    IActivationFactory_AddRef( iface );
    return S_OK;
}
static ULONG WINAPI factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &impl_from_factory( iface )->ref ); }
static ULONG WINAPI factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &impl_from_factory( iface )->ref ); }
static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids ) { return E_NOTIMPL; }
static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name ) { return text_GetRuntimeClassName( NULL, name ); }
static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level ) { return text_GetTrustLevel( NULL, level ); }
static const struct xaml_element_ops text_ops = { xaml_text_measure, xaml_text_draw, NULL };

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct text_block *text;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    if (!(text = calloc( 1, sizeof(*text) ))) return E_OUTOFMEMORY;
    text->text_block.lpVtbl = &text_vtbl;
    text->text_block2.lpVtbl = &text2_vtbl;
    text->font_size = 14.0;
    text->font_weight = 400;
    text->text_alignment = 1;
    text->text_scale_enabled = TRUE;
    text->wrapping = 1;
    text->ref = 1;
    xaml_element_init( &text->element, (IInspectable *)&text->text_block, &text_ops );
    if (FAILED(hr = xaml_create_framework_base((IInspectable *)&text->text_block, &text->element, &text->framework_inner, &text->framework, &text->dependency))) { free(text); return hr; }
    *instance = (IInspectable *)&text->text_block;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release, factory_GetIids,
    factory_GetRuntimeClassName, factory_GetTrustLevel, factory_ActivateInstance
};
static struct text_factory text_factory = { { &factory_vtbl }, 1 };
IActivationFactory *xaml_text_block_factory = &text_factory.activation;

DOUBLE xaml_scaled_font_size(DOUBLE size, BOOL enabled)
{
    static const GUID settings2_iid = {0xbad82401,0x2721,0x44f9,{0xbb,0x91,0x2b,0xb2,0x28,0xbe,0x44,0x2f}};
    IInspectable *settings = NULL;
    IUISettings2 *settings2 = NULL;
    HSTRING name = NULL;
    DOUBLE factor = 1.0;
    HRESULT hr;
    if (!enabled) return size;
    hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
            ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &name);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &settings);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &settings2_iid, (void **)&settings2);
    if (SUCCEEDED(hr)) IUISettings2_get_TextScaleFactor(settings2, &factor);
    if (settings2) IUISettings2_Release(settings2);
    if (settings) IInspectable_Release(settings);
    WindowsDeleteString(name);
    return size * factor;
}
static DOUBLE effective_font_size(struct text_block *text)
{ return xaml_scaled_font_size(text->font_size, text->text_scale_enabled); }
LONG xaml_text_measure_width(struct xaml_element *element, HDC dc)
{
    struct text_block *text = impl_from_text((ITextBlock *)element->owner);
    HSTRING family = NULL;
    const WCHAR *face = L"Tahoma", *value;
    UINT32 length;
    HFONT font, old;
    SIZE size = {0};
    if (!dc) return 0;
    value = WindowsGetStringRawBuffer(text->text, &length);
    if (text->font_family && SUCCEEDED(xaml_font_family_get_face(text->font_family, &family)) && !WindowsIsStringEmpty(family))
        face = WindowsGetStringRawBuffer(family, NULL);
    font = CreateFontW(-(int)(effective_font_size(text) + 0.5), 0, 0, 0, text->font_weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    old = font ? SelectObject(dc, font) : NULL;
    {
        int old_spacing = SetTextCharacterExtra(dc, (int)lround(text->character_spacing * effective_font_size(text) / 1000.0));
        GetTextExtentPoint32W(dc, value, length, &size);
        SetTextCharacterExtra(dc, old_spacing);
    }
    if (font) { SelectObject(dc, old); DeleteObject(font); }
    WindowsDeleteString(family);
    return size.cx + (LONG)(text->padding.left + text->padding.right);
}
LONG xaml_text_measure( struct xaml_element *element, HDC dc, LONG width )
{
    struct text_block *text = impl_from_text( (ITextBlock *)element->owner );
    width = max(0, width - (LONG)(text->padding.left + text->padding.right));
    if (text->wrapping != 1 && dc && width > 0)
    {
        const WCHAR *value;
        UINT32 length;
        RECT rect = {0, 0, width, 0};
        HFONT font, old_font;
        LONG height;
        HSTRING family = NULL;
        const WCHAR *face = L"Tahoma";
        value = WindowsGetStringRawBuffer(text->text, &length);
        if (text->font_family && SUCCEEDED(xaml_font_family_get_face(text->font_family, &family)) && !WindowsIsStringEmpty(family))
            face = WindowsGetStringRawBuffer(family, NULL);
        font = CreateFontW(-(int)(effective_font_size(text) + 0.5), 0, 0, 0, text->font_weight, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE, face);
        WindowsDeleteString(family);
        old_font = font ? SelectObject(dc, font) : NULL;
        { int old_spacing = SetTextCharacterExtra(dc, (int)lround(text->character_spacing * effective_font_size(text) / 1000.0));
          height = DrawTextW(dc, value, length, &rect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
          SetTextCharacterExtra(dc, old_spacing); }
        if (font) { SelectObject(dc, old_font); DeleteObject(font); }
        return max(1, height) + (LONG)(text->padding.top + text->padding.bottom);
    }
    return max( 1, (LONG)(effective_font_size(text) * 1.5 + 0.5) ) + (LONG)(text->padding.top + text->padding.bottom);
}
void xaml_text_draw( struct xaml_element *element, HDC dc, const RECT *bounds )
{
    struct text_block *text = impl_from_text( (ITextBlock *)element->owner );
    const WCHAR *value;
    HFONT font, old_font;
    RECT rect = *bounds;
    UINT32 length;
    ISolidColorBrush *foreground = NULL;
    IXamlCompositionBrushBase *composition = NULL;
    __x_ABI_CWine_CXaml_CXamlColor color;
    HSTRING family = NULL;
    const WCHAR *face = L"Tahoma";
    xaml_inset_rect(&rect, text->padding);
    if (text->foreground_theme && !(text->local_properties & TEXT_FOREGROUND))
    {
        IInspectable *brush = NULL;
        if (SUCCEEDED(xaml_style_resolve_resource(element->owner, text->foreground_theme, &brush)))
        { if (text->foreground) IInspectable_Release(text->foreground); text->foreground = brush; }
    }
    value = WindowsGetStringRawBuffer( text->text, &length );
    if (text->font_family && SUCCEEDED(xaml_font_family_get_face(text->font_family, &family)) && !WindowsIsStringEmpty(family))
        face = WindowsGetStringRawBuffer(family, NULL);
    font = CreateFontW( -(int)(effective_font_size(text) + 0.5), 0, 0, 0, text->font_weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, face );
    WindowsDeleteString(family);
    old_font = font ? SelectObject( dc, font ) : NULL;
    if (text->optical_alignment && length)
    {
        ABC first, last;
        if (GetCharABCWidthsW(dc, value[0], value[0], &first)) rect.left -= first.abcA;
        if (GetCharABCWidthsW(dc, value[length - 1], value[length - 1], &last)) rect.right += last.abcC;
    }
    SetBkMode( dc, TRANSPARENT );
    if (text->foreground && SUCCEEDED(IInspectable_QueryInterface(text->foreground, &IID_ISolidColorBrush, (void **)&foreground)))
    {
        if (SUCCEEDED(ISolidColorBrush_get_Color(foreground, &color))) SetTextColor(dc, RGB(color.r, color.g, color.b));
        else SetTextColor(dc, RGB(0, 0, 0));
        ISolidColorBrush_Release(foreground);
    }
    else if (text->foreground && SUCCEEDED(IInspectable_QueryInterface(text->foreground, &IID_IXamlCompositionBrushBase, (void **)&composition)))
    {
        if (SUCCEEDED(IXamlCompositionBrushBase_get_FallbackColor(composition, &color))) SetTextColor(dc, RGB(color.r, color.g, color.b));
        else SetTextColor(dc, RGB(0, 0, 0));
        IXamlCompositionBrushBase_Release(composition);
    }
    else SetTextColor( dc, RGB(0, 0, 0) );
    { int old_spacing = SetTextCharacterExtra(dc, (int)lround(text->character_spacing * effective_font_size(text) / 1000.0));
    DrawTextW( dc, value, length, &rect, (text->text_alignment == 0 ? DT_CENTER : text->text_alignment == 2 ? DT_RIGHT : DT_LEFT) | DT_TOP | (text->wrapping != 1 ? DT_WORDBREAK : DT_SINGLELINE) | DT_NOPREFIX |
               (text->trimming == 1 ? DT_END_ELLIPSIS : text->trimming == 2 ? DT_WORD_ELLIPSIS : 0) );
    SetTextCharacterExtra(dc, old_spacing); }
    if (font) { SelectObject( dc, old_font ); DeleteObject( font ); }
}
