/* Shared identity and invalidation for the supported XAML elements.
 *
 * Copyright 2026
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1, or any later version.
 */
#include "private.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

const GUID xaml_iid_ui_element = {0x676d0be9,0xb65c,0x41c6,{0xba,0x40,0x58,0xcf,0x87,0xf2,0x01,0xc1}};
const GUID xaml_iid_ui_element7 = {0xcafc4968,0x6369,0x4249,{0x80,0xf9,0x3d,0x65,0x63,0x19,0xe8,0x11}};
const GUID xaml_iid_ui_element5 = {0x8eed9bc2,0xa58c,0x4453,{0xaf,0x0f,0xa9,0x2e,0xe0,0x6d,0x03,0x17}};
const GUID xaml_iid_framework_element7 = {0x2263886c,0xc069,0x570f,{0xb9,0xcc,0x9e,0x21,0xdd,0x02,0x8d,0x8e}};
const GUID xaml_iid_ui_element4 = {0x69145cd4,0x199a,0x4657,{0x9e,0x57,0xe9,0x9e,0x8f,0x13,0x67,0x12}};

void xaml_inset_rect(RECT *rect, __x_ABI_CWine_CXaml_CXamlThickness padding)
{
    rect->left += min(max(0, rect->right - rect->left), (LONG)min(padding.left, INT_MAX));
    rect->right -= min(max(0, rect->right - rect->left), (LONG)min(padding.right, INT_MAX));
    rect->top += min(max(0, rect->bottom - rect->top), (LONG)min(padding.top, INT_MAX));
    rect->bottom -= min(max(0, rect->bottom - rect->top), (LONG)min(padding.bottom, INT_MAX));
}

static struct xaml_element *impl_from_ui( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_element, ui );
}
static HRESULT WINAPI ui_QueryInterface( IInspectable *iface, REFIID iid, void **out )
{
    return IInspectable_QueryInterface( impl_from_ui( iface )->owner, iid, out );
}
static ULONG WINAPI ui_AddRef( IInspectable *iface ) { return IInspectable_AddRef( impl_from_ui( iface )->owner ); }
static ULONG WINAPI ui_Release( IInspectable *iface ) { return IInspectable_Release( impl_from_ui( iface )->owner ); }
static HRESULT WINAPI ui_GetIids( IInspectable *iface, ULONG *count, IID **iids )
{
    return IInspectable_GetIids( impl_from_ui( iface )->owner, count, iids );
}
static HRESULT WINAPI ui_GetRuntimeClassName( IInspectable *iface, HSTRING *name )
{
    return IInspectable_GetRuntimeClassName( impl_from_ui( iface )->owner, name );
}
static HRESULT WINAPI ui_GetTrustLevel( IInspectable *iface, TrustLevel *level )
{
    return IInspectable_GetTrustLevel( impl_from_ui( iface )->owner, level );
}
struct xaml_context_handler
{
    struct xaml_context_handler *next;
    IUnknown *handler;
    INT64 token;
    BOOL canceled;
};
static HRESULT WINAPI ui_add_tapped(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct xaml_element *element = impl_from_ui(iface);
    struct xaml_context_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler = handler; IUnknown_AddRef(handler); entry->token = ++element->next_context_token;
    entry->canceled = FALSE; entry->next = element->tap_handlers; element->tap_handlers = entry;
    token->value = entry->token; return S_OK;
}
static HRESULT WINAPI ui_remove_tapped(IInspectable *iface, EventRegistrationToken token)
{
    struct xaml_context_handler **cursor, *entry;
    for (cursor = &impl_from_ui(iface)->tap_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static HRESULT WINAPI ui_add_key_down(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct xaml_element *element = impl_from_ui(iface);
    struct xaml_context_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler = handler; IUnknown_AddRef(handler); entry->token = ++element->next_context_token;
    entry->canceled = FALSE; entry->next = element->key_handlers; element->key_handlers = entry;
    token->value = entry->token; return S_OK;
}
static HRESULT WINAPI ui_remove_key_down(IInspectable *iface, EventRegistrationToken token)
{
    struct xaml_context_handler **cursor, *entry;
    for (cursor = &impl_from_ui(iface)->key_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static HRESULT WINAPI ui_add_right_tapped(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct xaml_element *element = impl_from_ui(iface);
    struct xaml_context_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler = handler; IUnknown_AddRef(handler); entry->token = ++element->next_context_token;
    entry->canceled = FALSE; entry->next = element->right_tap_handlers; element->right_tap_handlers = entry;
    token->value = entry->token; return S_OK;
}
static HRESULT WINAPI ui_remove_right_tapped(IInspectable *iface, EventRegistrationToken token)
{
    struct xaml_context_handler **cursor, *entry;
    for (cursor = &impl_from_ui(iface)->right_tap_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
struct right_args { IRightTappedRoutedEventArgs iface; LONG ref; POINT point; boolean handled; };
static HRESULT WINAPI right_query(IRightTappedRoutedEventArgs *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IRightTappedRoutedEventArgs)) return E_NOINTERFACE; *out = iface; IRightTappedRoutedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI right_addref(IRightTappedRoutedEventArgs *iface) { return InterlockedIncrement(&CONTAINING_RECORD(iface, struct right_args, iface)->ref); }
static ULONG WINAPI right_release(IRightTappedRoutedEventArgs *iface) { struct right_args *args = CONTAINING_RECORD(iface, struct right_args, iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI right_iids(IRightTappedRoutedEventArgs *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI right_name(IRightTappedRoutedEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Input.RightTappedRoutedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI right_trust(IRightTappedRoutedEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI right_device(IRightTappedRoutedEventArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = 2; return S_OK; }
static HRESULT WINAPI right_handled(IRightTappedRoutedEventArgs *iface, boolean *out) { if (!out) return E_POINTER; *out = CONTAINING_RECORD(iface, struct right_args, iface)->handled; return S_OK; }
static HRESULT WINAPI right_set_handled(IRightTappedRoutedEventArgs *iface, boolean value) { CONTAINING_RECORD(iface, struct right_args, iface)->handled = !!value; return S_OK; }
static HRESULT WINAPI right_position(IRightTappedRoutedEventArgs *iface, IInspectable *relative, Point *out)
{
    struct right_args *args = CONTAINING_RECORD(iface, struct right_args, iface);
    struct xaml_element *element = relative ? xaml_element_from_interface(relative) : NULL;
    if (!out) return E_POINTER;
    if (relative && !element) return E_INVALIDARG;
    out->X = args->point.x - (element ? element->bounds.left : 0);
    out->Y = args->point.y - (element ? element->bounds.top : 0);
    return S_OK;
}
static const IRightTappedRoutedEventArgsVtbl right_vtbl = {right_query, right_addref, right_release, right_iids, right_name, right_trust, right_device, right_handled, right_set_handled, right_position};
struct right_handler_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IRightTappedRoutedEventArgs *); };
static HRESULT snapshot_context_handlers(struct xaml_context_handler *entry, IUnknown ***handlers, unsigned int *count)
{
    struct xaml_context_handler *cursor;
    unsigned int i = 0;
    *count = 0; *handlers = NULL;
    for (cursor = entry; cursor; cursor = cursor->next) ++*count;
    if (*count && !(*handlers = calloc(*count, sizeof(**handlers)))) return E_OUTOFMEMORY;
    for (cursor = entry; cursor; cursor = cursor->next)
    { (*handlers)[i++] = cursor->handler; IUnknown_AddRef(cursor->handler); }
    return S_OK;
}
HRESULT xaml_element_right_tapped(struct xaml_element *element, POINT point, BOOL *handled)
{
    struct right_args *args;
    IUnknown **handlers;
    unsigned int count, i;
    HRESULT hr = S_OK;
    if (!handled) return E_POINTER;
    *handled = FALSE;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    args->iface.lpVtbl = &right_vtbl; args->ref = 1; args->point = point;
    for (; element && !args->handled && SUCCEEDED(hr); element = element->parent)
    {
        hr = snapshot_context_handlers(element->right_tap_handlers, &handlers, &count);
        if (FAILED(hr)) break;
        for (i = 0; i < count; ++i)
        {
            if (!args->handled && SUCCEEDED(hr)) hr = ((const struct right_handler_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i], element->owner, &args->iface);
            IUnknown_Release(handlers[i]);
        }
        free(handlers);
    }
    *handled = args->handled;
    IRightTappedRoutedEventArgs_Release(&args->iface);
    return hr;
}
struct key_args { IKeyRoutedEventArgs iface; LONG ref; INT32 key; CorePhysicalKeyStatus status; boolean handled; };
static HRESULT WINAPI key_query(IKeyRoutedEventArgs *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IKeyRoutedEventArgs)) return E_NOINTERFACE; *out = iface; IKeyRoutedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI key_addref(IKeyRoutedEventArgs *iface) { return InterlockedIncrement(&CONTAINING_RECORD(iface, struct key_args, iface)->ref); }
static ULONG WINAPI key_release(IKeyRoutedEventArgs *iface) { struct key_args *args = CONTAINING_RECORD(iface, struct key_args, iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) free(args); return ref; }
static HRESULT WINAPI key_iids(IKeyRoutedEventArgs *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI key_name(IKeyRoutedEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Input.KeyRoutedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI key_trust(IKeyRoutedEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI key_get(IKeyRoutedEventArgs *iface, INT32 *out) { if (!out) return E_POINTER; *out = CONTAINING_RECORD(iface, struct key_args, iface)->key; return S_OK; }
static HRESULT WINAPI key_status(IKeyRoutedEventArgs *iface, CorePhysicalKeyStatus *out) { if (!out) return E_POINTER; *out = CONTAINING_RECORD(iface, struct key_args, iface)->status; return S_OK; }
static HRESULT WINAPI key_handled(IKeyRoutedEventArgs *iface, boolean *out) { if (!out) return E_POINTER; *out = CONTAINING_RECORD(iface, struct key_args, iface)->handled; return S_OK; }
static HRESULT WINAPI key_set_handled(IKeyRoutedEventArgs *iface, boolean value) { CONTAINING_RECORD(iface, struct key_args, iface)->handled = !!value; return S_OK; }
static const IKeyRoutedEventArgsVtbl key_vtbl = {key_query, key_addref, key_release, key_iids, key_name, key_trust, key_get, key_status, key_handled, key_set_handled};
struct key_handler_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IKeyRoutedEventArgs *); };
HRESULT xaml_element_key_down(struct xaml_element *element, UINT key, LPARAM bits, BOOL *handled)
{
    struct key_args *args;
    IUnknown **handlers;
    unsigned int count, i;
    HRESULT hr = S_OK;
    if (!handled) return E_POINTER;
    *handled = FALSE;
    if (!(args = calloc(1, sizeof(*args)))) return E_OUTOFMEMORY;
    args->iface.lpVtbl = &key_vtbl; args->ref = 1; args->key = key;
    args->status.RepeatCount = LOWORD(bits); args->status.ScanCode = (bits >> 16) & 0xff;
    args->status.IsExtendedKey = !!(bits & (1u << 24)); args->status.IsMenuKeyDown = !!(bits & (1u << 29));
    args->status.WasKeyDown = !!(bits & (1u << 30)); args->status.IsKeyReleased = !!(bits & (1u << 31));
    for (; element && !args->handled && SUCCEEDED(hr); element = element->parent)
    {
        hr = snapshot_context_handlers(element->key_handlers, &handlers, &count);
        if (FAILED(hr)) break;
        for (i = 0; i < count; ++i)
        {
            if (!args->handled && SUCCEEDED(hr)) hr = ((const struct key_handler_vtbl *)handlers[i]->lpVtbl)->invoke(handlers[i], element->owner, &args->iface);
            IUnknown_Release(handlers[i]);
        }
        free(handlers);
    }
    *handled = args->handled;
    IKeyRoutedEventArgs_Release(&args->iface);
    return hr;
}
struct visual_transform { IGeneralTransform iface; LONG ref; FLOAT x, y; };
static struct visual_transform *from_transform(IGeneralTransform *iface) { return CONTAINING_RECORD(iface, struct visual_transform, iface); }
static HRESULT create_visual_transform(FLOAT x, FLOAT y, IGeneralTransform **out);
static HRESULT WINAPI transform_query(IGeneralTransform *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IGeneralTransform)) return E_NOINTERFACE; *out = iface; IGeneralTransform_AddRef(iface); return S_OK; }
static ULONG WINAPI transform_addref(IGeneralTransform *iface) { return InterlockedIncrement(&from_transform(iface)->ref); }
static ULONG WINAPI transform_release(IGeneralTransform *iface) { struct visual_transform *t = from_transform(iface); ULONG ref = InterlockedDecrement(&t->ref); if (!ref) free(t); return ref; }
static HRESULT WINAPI transform_iids(IGeneralTransform *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI transform_name(IGeneralTransform *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Media.GeneralTransform"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI transform_trust(IGeneralTransform *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI transform_inverse(IGeneralTransform *iface, IGeneralTransform **out) { struct visual_transform *t = from_transform(iface); return create_visual_transform(-t->x, -t->y, out); }
static HRESULT WINAPI transform_point(IGeneralTransform *iface, Point point, Point *out) { struct visual_transform *t = from_transform(iface); if (!out) return E_POINTER; out->X = point.X + t->x; out->Y = point.Y + t->y; return S_OK; }
static HRESULT WINAPI transform_try(IGeneralTransform *iface, Point point, Point *out, boolean *success) { HRESULT hr; if (!success) return E_POINTER; hr = transform_point(iface, point, out); *success = SUCCEEDED(hr); return hr; }
static HRESULT WINAPI transform_bounds(IGeneralTransform *iface, Rect rect, Rect *out) { struct visual_transform *t = from_transform(iface); if (!out) return E_POINTER; *out = rect; out->X += t->x; out->Y += t->y; return S_OK; }
static const IGeneralTransformVtbl transform_vtbl = {transform_query, transform_addref, transform_release, transform_iids, transform_name, transform_trust, transform_inverse, transform_point, transform_try, transform_bounds};
static HRESULT create_visual_transform(FLOAT x, FLOAT y, IGeneralTransform **out)
{ struct visual_transform *t; if (!out) return E_POINTER; *out = NULL; if (!(t = calloc(1, sizeof(*t)))) return E_OUTOFMEMORY; t->iface.lpVtbl = &transform_vtbl; t->ref = 1; t->x = x; t->y = y; *out = &t->iface; return S_OK; }
static HRESULT WINAPI ui_transform_to_visual(IInspectable *iface, IInspectable *target, IGeneralTransform **out)
{
    struct xaml_element *source = impl_from_ui(iface), *other = NULL; IInspectable *ui = NULL; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (target)
    {
        if (FAILED(hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui))) return hr;
        other = xaml_element_from_interface(ui);
        if (!other) { IInspectable_Release(ui); return E_INVALIDARG; }
    }
    hr = create_visual_transform(source->bounds.left - (other ? other->bounds.left : 0), source->bounds.top - (other ? other->bounds.top : 0), out);
    if (ui) IInspectable_Release(ui); return hr;
}

/* IUIElement has 96 methods beyond IInspectable. None is required by the
 * current path; reserve all slots so unsupported calls fail rather than
 * jumping beyond a truncated vtable. This fork targets the x64 ABI. */
static HRESULT WINAPI ui_unimplemented( IInspectable *iface ) { return E_NOTIMPL; }
static HRESULT WINAPI ui_get_hit_test_visible(IInspectable *iface, boolean *value)
{ if (!value) return E_POINTER; *value = impl_from_ui(iface)->hit_test_visible; return S_OK; }
static HRESULT WINAPI ui_set_hit_test_visible(IInspectable *iface, boolean value)
{ impl_from_ui(iface)->hit_test_visible = !!value; return S_OK; }
static HRESULT WINAPI ui_get_layout_rounding(IInspectable *iface, boolean *value)
{ if (!value) return E_POINTER; *value = impl_from_ui(iface)->use_layout_rounding; return S_OK; }
static HRESULT WINAPI ui_set_layout_rounding(IInspectable *iface, boolean value)
{ struct xaml_element *element = impl_from_ui(iface); element->use_layout_rounding = !!value; xaml_element_invalidate(element); return S_OK; }
static HRESULT WINAPI ui_get_visibility(IInspectable *iface, INT32 *value)
{ if (!value) return E_POINTER; *value = impl_from_ui(iface)->visibility; return S_OK; }
static HRESULT WINAPI ui_set_visibility(IInspectable *iface, INT32 value)
{
    struct xaml_element *element = impl_from_ui(iface);
    if (value != 0 && value != 1) return E_INVALIDARG;
    xaml_element_set_local_visibility(element, value); return S_OK;
}
static HRESULT WINAPI ui_get_render_size(IInspectable *iface, Size *value)
{
    struct xaml_element *element = impl_from_ui(iface);
    if (!value) return E_POINTER;
    value->Width = element->bounds.right - element->bounds.left;
    value->Height = element->bounds.bottom - element->bounds.top;
    return S_OK;
}
static HRESULT WINAPI ui_get_transitions(IInspectable *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = impl_from_ui(iface)->transitions; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI ui_set_transitions(IInspectable *iface, IInspectable *value)
{ struct xaml_element *element = impl_from_ui(iface); if (value) IInspectable_AddRef(value); if (element->transitions) IInspectable_Release(element->transitions); element->transitions = value; return S_OK; }
static HRESULT WINAPI ui_invalidate_layout(IInspectable *iface)
{ xaml_element_invalidate(impl_from_ui(iface)); return S_OK; }
static const struct
{
    IInspectableVtbl inspectable;
    void *unsupported[96];
} element_vtbl =
{
    { ui_QueryInterface, ui_AddRef, ui_Release, ui_GetIids, ui_GetRuntimeClassName, ui_GetTrustLevel },
    { [0 ... 12] = (void *)ui_unimplemented, [13] = (void *)ui_get_hit_test_visible, [14] = (void *)ui_set_hit_test_visible, [15] = (void *)ui_get_visibility,
      [16] = (void *)ui_set_visibility, [17] = (void *)ui_get_render_size, [18] = (void *)ui_get_layout_rounding, [19] = (void *)ui_set_layout_rounding,
      [20] = (void *)ui_get_transitions, [21] = (void *)ui_set_transitions, [22 ... 36] = (void *)ui_unimplemented, [37] = (void *)ui_add_key_down, [38] = (void *)ui_remove_key_down, [39 ... 66] = (void *)ui_unimplemented,
      [67] = (void *)ui_add_tapped, [68] = (void *)ui_remove_tapped, [69 ... 72] = (void *)ui_unimplemented, [73] = (void *)ui_add_right_tapped, [74] = (void *)ui_remove_right_tapped, [75 ... 91] = (void *)ui_unimplemented, [92] = (void *)ui_transform_to_visual,
      [93] = (void *)ui_invalidate_layout, [94] = (void *)ui_invalidate_layout, [95] = (void *)ui_invalidate_layout }
};

static struct xaml_element *impl_from_ui4(IInspectable *iface) { return CONTAINING_RECORD(iface, struct xaml_element, ui4); }
static HRESULT WINAPI ui4_query(IInspectable *iface, REFIID iid, void **out)
{ return IInspectable_QueryInterface(impl_from_ui4(iface)->owner, iid, out); }
static ULONG WINAPI ui4_addref(IInspectable *iface) { return IInspectable_AddRef(impl_from_ui4(iface)->owner); }
static ULONG WINAPI ui4_release(IInspectable *iface) { return IInspectable_Release(impl_from_ui4(iface)->owner); }
static HRESULT WINAPI ui4_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return IInspectable_GetIids(impl_from_ui4(iface)->owner, count, iids); }
static HRESULT WINAPI ui4_name(IInspectable *iface, HSTRING *name)
{ return IInspectable_GetRuntimeClassName(impl_from_ui4(iface)->owner, name); }
static HRESULT WINAPI ui4_trust(IInspectable *iface, TrustLevel *level)
{ return IInspectable_GetTrustLevel(impl_from_ui4(iface)->owner, level); }
static HRESULT WINAPI ui4_get_exit_display(IInspectable *iface, boolean *out)
{ if (!out) return E_POINTER; *out = impl_from_ui4(iface)->exit_access_key_display; return S_OK; }
static HRESULT WINAPI ui4_set_exit_display(IInspectable *iface, boolean value)
{ impl_from_ui4(iface)->exit_access_key_display = !!value; return S_OK; }
static HRESULT WINAPI ui4_get_access_key(IInspectable *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(impl_from_ui4(iface)->access_key, out); }
HRESULT xaml_element_set_access_key(struct xaml_element *element, HSTRING value)
{
    HSTRING copy;
    HRESULT hr = WindowsDuplicateString(value, &copy);
    if (FAILED(hr)) return hr;
    WindowsDeleteString(element->access_key); element->access_key = copy;
    return S_OK;
}
static HRESULT WINAPI ui4_set_access_key(IInspectable *iface, HSTRING value)
{ return xaml_element_set_access_key(impl_from_ui4(iface), value); }
static HRESULT ui4_add_context(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token, BOOL canceled)
{
    struct xaml_element *element = impl_from_ui4(iface);
    struct xaml_context_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler = handler; IUnknown_AddRef(handler);
    entry->token = ++element->next_context_token; entry->canceled = canceled;
    entry->next = element->context_handlers; element->context_handlers = entry;
    token->value = entry->token;
    return S_OK;
}
static HRESULT WINAPI ui4_add_requested(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return ui4_add_context(iface, handler, token, FALSE); }
static HRESULT WINAPI ui4_add_canceled(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return ui4_add_context(iface, handler, token, TRUE); }
static HRESULT ui4_remove_context(IInspectable *iface, EventRegistrationToken token, BOOL canceled)
{
    struct xaml_context_handler **cursor, *entry;
    for (cursor = &impl_from_ui4(iface)->context_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value && entry->canceled == canceled)
        { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static HRESULT WINAPI ui4_remove_requested(IInspectable *iface, EventRegistrationToken token)
{ return ui4_remove_context(iface, token, FALSE); }
static HRESULT WINAPI ui4_remove_canceled(IInspectable *iface, EventRegistrationToken token)
{ return ui4_remove_context(iface, token, TRUE); }
static HRESULT WINAPI ui4_add_access_invoked(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
    struct xaml_element *element = impl_from_ui4(iface);
    struct xaml_context_handler *entry;
    if (!handler || !token) return E_POINTER;
    if (!(entry = malloc(sizeof(*entry)))) return E_OUTOFMEMORY;
    entry->handler = handler; IUnknown_AddRef(handler); entry->token = ++element->next_context_token;
    entry->canceled = FALSE; entry->next = element->access_key_handlers; element->access_key_handlers = entry;
    token->value = entry->token; return S_OK;
}
static HRESULT WINAPI ui4_remove_access_invoked(IInspectable *iface, EventRegistrationToken token)
{
    struct xaml_context_handler **cursor, *entry;
    for (cursor = &impl_from_ui4(iface)->access_key_handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value) { *cursor = entry->next; IUnknown_Release(entry->handler); free(entry); break; }
    return S_OK;
}
static const struct
{
    IInspectableVtbl inspectable;
    void *methods[20];
} element4_vtbl =
{
    { ui4_query, ui4_addref, ui4_release, ui4_iids, ui4_name, ui4_trust },
    { [0 ... 1] = (void *)ui_unimplemented, [2] = (void *)ui4_get_exit_display,
      [3] = (void *)ui4_set_exit_display, [4 ... 7] = (void *)ui_unimplemented, [8] = (void *)ui4_get_access_key,
      [9] = (void *)ui4_set_access_key, [10] = (void *)ui4_add_requested,
      [11] = (void *)ui4_remove_requested, [12] = (void *)ui4_add_canceled,
      [13] = (void *)ui4_remove_canceled, [14 ... 17] = (void *)ui_unimplemented,
      [18] = (void *)ui4_add_access_invoked, [19] = (void *)ui4_remove_access_invoked }
};

static struct xaml_element *impl_from_ui5(IInspectable *iface) { return CONTAINING_RECORD(iface, struct xaml_element, ui5); }
static HRESULT WINAPI ui5_query(IInspectable *iface, REFIID iid, void **out) { return IInspectable_QueryInterface(impl_from_ui5(iface)->owner, iid, out); }
static ULONG WINAPI ui5_addref(IInspectable *iface) { return IInspectable_AddRef(impl_from_ui5(iface)->owner); }
static ULONG WINAPI ui5_release(IInspectable *iface) { return IInspectable_Release(impl_from_ui5(iface)->owner); }
static HRESULT WINAPI ui5_iids(IInspectable *iface, ULONG *count, IID **out) { return IInspectable_GetIids(impl_from_ui5(iface)->owner, count, out); }
static HRESULT WINAPI ui5_name(IInspectable *iface, HSTRING *out) { return IInspectable_GetRuntimeClassName(impl_from_ui5(iface)->owner, out); }
static HRESULT WINAPI ui5_trust(IInspectable *iface, TrustLevel *out) { return IInspectable_GetTrustLevel(impl_from_ui5(iface)->owner, out); }
static HRESULT WINAPI ui5_get_xy(IInspectable *iface, INT32 *out) { if (!out) return E_POINTER; *out = impl_from_ui5(iface)->xy_focus_keyboard_navigation; return S_OK; }
static HRESULT WINAPI ui5_set_xy(IInspectable *iface, INT32 value) { if (value < 0 || value > 2) return E_INVALIDARG; impl_from_ui5(iface)->xy_focus_keyboard_navigation = value; return S_OK; }
static HRESULT WINAPI ui5_get_tab(IInspectable *iface, INT32 *out) { if (!out) return E_POINTER; *out = impl_from_ui5(iface)->tab_focus_navigation; return S_OK; }
static HRESULT WINAPI ui5_set_tab(IInspectable *iface, INT32 value) { if (value < 0 || value > 3) return E_INVALIDARG; impl_from_ui5(iface)->tab_focus_navigation = value; return S_OK; }
static const struct { IInspectableVtbl inspectable; void *methods[29]; } element5_vtbl =
{ {ui5_query, ui5_addref, ui5_release, ui5_iids, ui5_name, ui5_trust},
  { [0 ... 6] = (void *)ui_unimplemented, [7] = (void *)ui5_get_xy, [8] = (void *)ui5_set_xy,
    [9 ... 18] = (void *)ui_unimplemented, [19] = (void *)ui5_get_tab, [20] = (void *)ui5_set_tab,
    [21 ... 28] = (void *)ui_unimplemented } };

static struct xaml_element *impl_from_ui7(IInspectable *iface) { return CONTAINING_RECORD(iface, struct xaml_element, ui7); }
static HRESULT WINAPI ui7_query(IInspectable *iface, REFIID iid, void **out) { return IInspectable_QueryInterface(impl_from_ui7(iface)->owner, iid, out); }
static ULONG WINAPI ui7_addref(IInspectable *iface) { return IInspectable_AddRef(impl_from_ui7(iface)->owner); }
static ULONG WINAPI ui7_release(IInspectable *iface) { return IInspectable_Release(impl_from_ui7(iface)->owner); }
static HRESULT WINAPI ui7_iids(IInspectable *iface, ULONG *count, IID **iids) { return IInspectable_GetIids(impl_from_ui7(iface)->owner, count, iids); }
static HRESULT WINAPI ui7_name(IInspectable *iface, HSTRING *name) { return IInspectable_GetRuntimeClassName(impl_from_ui7(iface)->owner, name); }
static HRESULT WINAPI ui7_trust(IInspectable *iface, TrustLevel *level) { return IInspectable_GetTrustLevel(impl_from_ui7(iface)->owner, level); }
static HRESULT WINAPI ui7_get_accelerators(IInspectable *iface, IInspectable **out) { return xaml_element_get_keyboard_accelerators(impl_from_ui7(iface), out); }
static const struct { IInspectableVtbl inspectable; void *methods[10]; } element7_vtbl =
{ {ui7_query, ui7_addref, ui7_release, ui7_iids, ui7_name, ui7_trust},
  { [0] = (void *)ui7_get_accelerators, [1 ... 9] = (void *)ui_unimplemented } };

void xaml_element_init( struct xaml_element *element, IInspectable *owner, const struct xaml_element_ops *ops )
{
    element->exit_access_key_display = TRUE;
    element->ui.lpVtbl = &element_vtbl.inspectable;
    element->ui4.lpVtbl = &element4_vtbl.inspectable;
    element->ui5.lpVtbl = &element5_vtbl.inspectable;
    element->ui7.lpVtbl = &element7_vtbl.inspectable;
    element->owner = owner;
    element->hit_test_visible = TRUE;
    element->use_layout_rounding = TRUE;
    element->opacity = 1.0;
    element->ops = ops;
    element->grid_row_span = element->grid_column_span = 1;
    element->local_grid_row_span = element->local_grid_column_span = 1;
    element->width = element->height = NAN;
    element->canvas_left = element->canvas_top = NAN;
    element->max_width = element->max_height = INFINITY;
    element->horizontal_alignment = element->vertical_alignment = 3;
    element->automation_view = 1;
}
struct xaml_state_layer
{
    struct xaml_state_layer *next;
    struct xaml_element *element;
    enum xaml_state_property property;
    union xaml_state_value value;
};
static void update_state_values(struct xaml_element *element)
{
    struct xaml_state_layer *layer;
    INT32 visibility = element->local_visibility;
    __x_ABI_CWine_CXaml_CXamlThickness margin = element->has_local_margin ? element->local_margin : element->style_margin;
    BOOL have_visibility = FALSE, have_margin = FALSE;
    BOOL have_row = FALSE, have_column = FALSE, have_row_span = FALSE, have_column_span = FALSE;
    BOOL have_weight = FALSE, have_selection = FALSE, have_font_size = FALSE, have_padding = FALSE;
    __x_ABI_CWine_CXaml_CXamlThickness padding = element->state_padding_base;
    UINT16 weight = element->state_text_weight_base;
    boolean selection = element->state_text_selection_base;
    DOUBLE font_size = element->state_font_size_base;
    ITextBlock *text = NULL;
    IControl *control = NULL;
    element->grid_row = element->local_grid_row; element->grid_column = element->local_grid_column;
    element->grid_row_span = element->local_grid_row_span; element->grid_column_span = element->local_grid_column_span;
    for (layer = element->state_layers; layer; layer = layer->next)
    {
        if (layer->property == XAML_STATE_VISIBILITY && !have_visibility)
        { visibility = layer->value.visibility; have_visibility = TRUE; }
        else if (layer->property == XAML_STATE_MARGIN && !have_margin)
        { margin = layer->value.margin; have_margin = TRUE; }
        else if (layer->property == XAML_STATE_GRID_ROW && !have_row)
        { element->grid_row = layer->value.integer; have_row = TRUE; }
        else if (layer->property == XAML_STATE_GRID_COLUMN && !have_column)
        { element->grid_column = layer->value.integer; have_column = TRUE; }
        else if (layer->property == XAML_STATE_GRID_ROW_SPAN && !have_row_span)
        { element->grid_row_span = layer->value.integer; have_row_span = TRUE; }
        else if (layer->property == XAML_STATE_GRID_COLUMN_SPAN && !have_column_span)
        { element->grid_column_span = layer->value.integer; have_column_span = TRUE; }
        else if (layer->property == XAML_STATE_TEXT_WEIGHT && !have_weight)
        { weight = layer->value.integer; have_weight = TRUE; }
        else if (layer->property == XAML_STATE_TEXT_SELECTION && !have_selection)
        { selection = layer->value.integer; have_selection = TRUE; }
        else if (layer->property == XAML_STATE_FONT_SIZE && !have_font_size)
        { font_size = layer->value.number; have_font_size = TRUE; }
        else if (layer->property == XAML_STATE_PADDING && !have_padding)
        { padding = layer->value.margin; have_padding = TRUE; }
    }
    element->visibility = visibility;
    element->margin_left = margin.left; element->margin_top = margin.top;
    element->margin_right = margin.right; element->margin_bottom = margin.bottom;
    if ((element->state_text_weight_saved || element->state_text_selection_saved) &&
        SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_ITextBlock, (void **)&text)))
    {
        element->state_text_applying = TRUE;
        if (element->state_text_weight_saved) ITextBlock_put_FontWeight(text, weight);
        if (element->state_text_selection_saved) ITextBlock_put_IsTextSelectionEnabled(text, selection);
        element->state_text_applying = FALSE;
        ITextBlock_Release(text);
        if (!have_weight) element->state_text_weight_saved = FALSE;
        if (!have_selection) element->state_text_selection_saved = FALSE;
    }
    if (element->state_font_size_saved)
    {
        element->state_text_applying = TRUE;
        if (SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_ITextBlock, (void **)&text)))
        { ITextBlock_put_FontSize(text, font_size); ITextBlock_Release(text); }
        else if (SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control)))
        { IControl_put_FontSize(control, font_size); IControl_Release(control); }
        element->state_text_applying = FALSE;
        if (!have_font_size) element->state_font_size_saved = FALSE;
    }
    if (element->state_padding_saved && SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control)))
    {
        element->state_text_applying = TRUE;
        IControl_put_Padding(control, padding);
        element->state_text_applying = FALSE;
        IControl_Release(control);
        if (!have_padding) element->state_padding_saved = FALSE;
    }
    xaml_element_invalidate(element);
}
void xaml_element_set_local_visibility(struct xaml_element *element, INT32 value)
{ element->local_visibility = value; update_state_values(element); }
void xaml_element_set_local_margin(struct xaml_element *element, __x_ABI_CWine_CXaml_CXamlThickness value)
{ element->local_margin = value; element->has_local_margin = TRUE; update_state_values(element); }
void xaml_element_set_style_margin(struct xaml_element *element, __x_ABI_CWine_CXaml_CXamlThickness value)
{ element->style_margin = value; update_state_values(element); }
void xaml_element_set_style_alignment(struct xaml_element *element, INT32 horizontal, INT32 vertical)
{
    if (!element->has_local_horizontal_alignment) element->horizontal_alignment = horizontal;
    if (!element->has_local_vertical_alignment) element->vertical_alignment = vertical;
    xaml_element_invalidate(element);
}
HRESULT xaml_element_add_state_layer(struct xaml_element *element, enum xaml_state_property property,
                                     union xaml_state_value value, struct xaml_state_layer **out)
{
    struct xaml_state_layer *layer;
    ITextBlock *text;
    HRESULT hr;
    if (!element || !out || property < XAML_STATE_VISIBILITY || property > XAML_STATE_PADDING) return E_INVALIDARG;
    *out = NULL;
    if (!(layer = malloc(sizeof(*layer)))) return E_OUTOFMEMORY;
    if (property == XAML_STATE_PADDING && !element->state_padding_saved)
    {
        IControl *control;
        hr = IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) { hr = IControl_get_Padding(control, &element->state_padding_base); IControl_Release(control); }
        if (FAILED(hr)) { free(layer); return hr; }
        element->state_padding_saved = TRUE;
    }
    if (property == XAML_STATE_FONT_SIZE && !element->state_font_size_saved)
    {
        IControl *control;
        hr = IInspectable_QueryInterface(element->owner, &IID_ITextBlock, (void **)&text);
        if (SUCCEEDED(hr)) { hr = ITextBlock_get_FontSize(text, &element->state_font_size_base); ITextBlock_Release(text); }
        else if (SUCCEEDED(hr = IInspectable_QueryInterface(element->owner, &IID_IControl, (void **)&control)))
        { hr = IControl_get_FontSize(control, &element->state_font_size_base); IControl_Release(control); }
        if (FAILED(hr)) { free(layer); return hr; }
        element->state_font_size_saved = TRUE;
    }
    if ((property == XAML_STATE_TEXT_WEIGHT && !element->state_text_weight_saved) ||
        (property == XAML_STATE_TEXT_SELECTION && !element->state_text_selection_saved))
    {
        hr = IInspectable_QueryInterface(element->owner, &IID_ITextBlock, (void **)&text);
        if (SUCCEEDED(hr))
        {
            if (property == XAML_STATE_TEXT_WEIGHT) hr = ITextBlock_get_FontWeight(text, &element->state_text_weight_base);
            else hr = ITextBlock_get_IsTextSelectionEnabled(text, &element->state_text_selection_base);
            ITextBlock_Release(text);
        }
        if (FAILED(hr)) { free(layer); return hr; }
        if (property == XAML_STATE_TEXT_WEIGHT) element->state_text_weight_saved = TRUE;
        else element->state_text_selection_saved = TRUE;
    }
    layer->element = element; layer->property = property; layer->value = value; layer->next = element->state_layers;
    element->state_layers = layer; *out = layer; update_state_values(element); return S_OK;
}
void xaml_element_remove_state_layer(struct xaml_element *element, struct xaml_state_layer *layer)
{
    struct xaml_state_layer **cursor;
    if (!layer) return;
    if (!layer->element) { free(layer); return; }
    if (!element || layer->element != element) return;
    for (cursor = &element->state_layers; *cursor && *cursor != layer; cursor = &(*cursor)->next) ;
    if (!*cursor) return;
    *cursor = layer->next; free(layer); update_state_values(element);
}
struct xaml_name_entry { struct xaml_name_entry *next; HSTRING name; IInspectable *object; };
struct xaml_member_binding
{
    struct xaml_member_binding *next;
    HSTRING owner, name;
    IXamlBinding *binding;
};
HRESULT xaml_element_bind_member(IInspectable *target, HSTRING owner, HSTRING name, IXamlBinding *binding)
{
    IInspectable *ui = NULL;
    struct xaml_member_binding *entry;
    struct xaml_element *element;
    HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) { IInspectable_Release(ui); return E_NOINTERFACE; }
    if (!(entry = calloc(1, sizeof(*entry)))) { IInspectable_Release(ui); return E_OUTOFMEMORY; }
    if (FAILED(hr = WindowsDuplicateString(owner, &entry->owner)) || FAILED(hr = WindowsDuplicateString(name, &entry->name)))
    { WindowsDeleteString(entry->owner); free(entry); IInspectable_Release(ui); return hr; }
    entry->binding = binding; IXamlBinding_AddRef(binding);
    entry->next = element->member_bindings; element->member_bindings = entry;
    IInspectable_Release(ui);
    return S_OK;
}
static void update_member_bindings(struct xaml_element *element)
{
    struct xaml_member_binding *entry;
    IInspectable *value;
    for (entry = element->member_bindings; entry; entry = entry->next)
    {
        value = NULL;
        if (SUCCEEDED(xaml_binding_resolve(element, entry->binding, &value)) && value)
        { xaml_set_metadata_property(entry->owner, entry->name, element->owner, value); IInspectable_Release(value); }
    }
}
void xaml_element_cleanup(struct xaml_element *element)
{
    struct xaml_name_entry *entry, *next;
    struct xaml_state_layer *layer, *next_layer;

    while (element->member_bindings)
    {
        struct xaml_member_binding *entry = element->member_bindings;
        element->member_bindings = entry->next;
        WindowsDeleteString(entry->owner); WindowsDeleteString(entry->name);
        IXamlBinding_Release(entry->binding); free(entry);
    }
    if (element->visual_state_host)
    {
        IInspectable *ui = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface(element->visual_state_host, &xaml_iid_ui_element, (void **)&ui)))
        { struct xaml_element *host = xaml_element_from_interface(ui); if (host) host->parent = NULL; IInspectable_Release(ui); }
        IInspectable_Release(element->visual_state_host); element->visual_state_host = NULL;
    }
    /* Layer owners can outlive a detached target.  Leave their tokens valid
     * while severing the references into the element being destroyed. */
    for (layer = element->state_layers; layer; layer = next_layer)
    { next_layer = layer->next; layer->element = NULL; layer->next = NULL; }
    element->state_layers = NULL;
    for (entry = element->names; entry; entry = next)
    {
        next = entry->next;
        WindowsDeleteString(entry->name);
        IInspectable_Release(entry->object);
        free(entry);
    }
    while (element->right_tap_handlers)
    {
        struct xaml_context_handler *handler = element->right_tap_handlers;
        element->right_tap_handlers = handler->next;
        IUnknown_Release(handler->handler); free(handler);
    }
    while (element->key_handlers)
    {
        struct xaml_context_handler *handler = element->key_handlers;
        element->key_handlers = handler->next;
        IUnknown_Release(handler->handler); free(handler);
    }
    while (element->access_key_handlers)
    {
        struct xaml_context_handler *handler = element->access_key_handlers;
        element->access_key_handlers = handler->next;
        IUnknown_Release(handler->handler);
        free(handler);
    }
    while (element->tap_handlers)
    {
        struct xaml_context_handler *handler = element->tap_handlers;
        element->tap_handlers = handler->next;
        IUnknown_Release(handler->handler);
        free(handler);
    }
    while (element->context_handlers)
    {
        struct xaml_context_handler *handler = element->context_handlers;
        element->context_handlers = handler->next;
        IUnknown_Release(handler->handler);
        free(handler);
    }
    if (element->transitions) IInspectable_Release(element->transitions);
    if (element->keyboard_accelerators) IInspectable_Release(element->keyboard_accelerators);
    if (element->tooltip) IInspectable_Release(element->tooltip);
    if (element->attached_flyout) IInspectable_Release(element->attached_flyout);
    if (element->render_transform) IInspectable_Release(element->render_transform);
    if (element->data_context) IInspectable_Release(element->data_context);
    if (element->template_extension) IDataTemplateExtension_Release(element->template_extension);
    if (element->template_component) IInspectable_Release(element->template_component);
    if (element->command_binding) IXamlBinding_Release(element->command_binding);
    if (element->visibility_binding) IXamlBinding_Release(element->visibility_binding);
    if (element->style_binding) IXamlBinding_Release(element->style_binding);
    if (element->xbf_binding_connector) IWeakReference_Release(element->xbf_binding_connector);
    if (element->enabled_binding) IXamlBinding_Release(element->enabled_binding);
    xaml_binding_clear_text_subscription(element);
    if (element->text_binding) IXamlBinding_Release(element->text_binding);
    if (element->width_binding) IXamlBinding_Release(element->width_binding);
    if (element->height_binding) IXamlBinding_Release(element->height_binding);
    if (element->min_width_binding) IXamlBinding_Release(element->min_width_binding);
    if (element->min_height_binding) IXamlBinding_Release(element->min_height_binding);
    if (element->max_width_binding) IXamlBinding_Release(element->max_width_binding);
    if (element->max_height_binding) IXamlBinding_Release(element->max_height_binding);
    if (element->binding_style_value) IInspectable_Release(element->binding_style_value);
    WindowsDeleteString(element->uid);
    WindowsDeleteString(element->access_key);
    WindowsDeleteString(element->automation_id);
    WindowsDeleteString(element->automation_name);
}
HRESULT xaml_element_get_keyboard_accelerators(struct xaml_element *element, IInspectable **out)
{
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!element) return E_INVALIDARG;
    if (!element->keyboard_accelerators && FAILED(hr = xaml_visual_vector_create(4, &element->keyboard_accelerators))) return hr;
    *out = element->keyboard_accelerators;
    IInspectable_AddRef(*out);
    return S_OK;
}
struct xaml_element *xaml_element_from_interface( IInspectable *iface )
{
    if (!iface || iface->lpVtbl != &element_vtbl.inspectable) return NULL;
    return impl_from_ui( iface );
}
HRESULT xaml_register_name(IInspectable *root, HSTRING name, IInspectable *object)
{
    IInspectable *ui;
    IUnknown *root_identity = NULL, *object_identity = NULL;
    struct xaml_element *element;
    struct xaml_name_entry *entry;
    INT32 comparison;
    HRESULT hr;
    if (!root || !object) return E_INVALIDARG;
    if (FAILED(IInspectable_QueryInterface(root, &xaml_iid_ui_element, (void **)&ui))) return S_OK;
    element = xaml_element_from_interface(ui);
    if (!element) { IInspectable_Release(ui); return E_NOINTERFACE; }
    element->has_name_scope = TRUE;
    if (root == object || WindowsIsStringEmpty(name)) { IInspectable_Release(ui); return S_OK; }
    hr = IInspectable_QueryInterface(root, &IID_IUnknown, (void **)&root_identity);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &IID_IUnknown, (void **)&object_identity);
    if (SUCCEEDED(hr) && root_identity == object_identity)
    {
        IUnknown_Release(object_identity);
        IUnknown_Release(root_identity);
        IInspectable_Release(ui);
        return S_OK;
    }
    if (object_identity) IUnknown_Release(object_identity);
    if (root_identity) IUnknown_Release(root_identity);
    if (FAILED(hr)) { IInspectable_Release(ui); return hr; }
    for (entry = element->names; entry; entry = entry->next)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(entry->name, name, &comparison)) && !comparison)
        { IInspectable_Release(ui); return entry->object == object ? S_OK : E_INVALIDARG; }
    }
    if (!(entry = calloc(1, sizeof(*entry)))) { IInspectable_Release(ui); return E_OUTOFMEMORY; }
    if (FAILED(hr = WindowsDuplicateString(name, &entry->name))) { free(entry); IInspectable_Release(ui); return hr; }
    entry->object = object;
    IInspectable_AddRef(object);
    entry->next = element->names;
    element->names = entry;
    IInspectable_Release(ui);
    return S_OK;
}
HRESULT xaml_name_scope_mark(IInspectable *root, struct xaml_name_entry **mark, BOOL *had_scope)
{
    IInspectable *ui;
    struct xaml_element *element;
    if (!mark || !had_scope) return E_POINTER;
    *mark = NULL;
    *had_scope = FALSE;
    if (!root || FAILED(IInspectable_QueryInterface(root, &xaml_iid_ui_element, (void **)&ui))) return S_FALSE;
    element = xaml_element_from_interface(ui);
    if (!element) { IInspectable_Release(ui); return E_NOINTERFACE; }
    *mark = element->names;
    *had_scope = element->has_name_scope;
    IInspectable_Release(ui);
    return S_OK;
}
void xaml_name_scope_rollback(IInspectable *root, struct xaml_name_entry *mark, BOOL had_scope)
{
    IInspectable *ui;
    struct xaml_element *element;
    struct xaml_name_entry *entry;
    if (!root || FAILED(IInspectable_QueryInterface(root, &xaml_iid_ui_element, (void **)&ui))) return;
    element = xaml_element_from_interface(ui);
    if (element)
    {
        while ((entry = element->names) && entry != mark)
        {
            element->names = entry->next;
            WindowsDeleteString(entry->name);
            IInspectable_Release(entry->object);
            free(entry);
        }
        element->has_name_scope = had_scope;
    }
    IInspectable_Release(ui);
}
HRESULT xaml_find_name(struct xaml_element *element, HSTRING name, IInspectable **out)
{
    struct xaml_name_entry *entry;
    IFrameworkElement *framework;
    HSTRING root_name = NULL;
    INT32 comparison;
    if (!out) return E_POINTER;
    *out = NULL;
    while (element && !element->has_name_scope) element = element->parent;
    if (!element) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface(element->owner, &IID_IFrameworkElement, (void **)&framework)))
    {
        if (SUCCEEDED(IFrameworkElement_get_Name(framework, &root_name)) &&
            !WindowsIsStringEmpty(root_name) && SUCCEEDED(WindowsCompareStringOrdinal(root_name, name, &comparison)) && !comparison)
        {
            *out = element->owner;
            IInspectable_AddRef(*out);
        }
        WindowsDeleteString(root_name);
        IFrameworkElement_Release(framework);
        if (*out) return S_OK;
    }
    for (entry = element->names; entry; entry = entry->next)
        if (SUCCEEDED(WindowsCompareStringOrdinal(entry->name, name, &comparison)) && !comparison)
        {
            HRESULT hr = xaml_deferred_realize(entry->object, out);
            if (hr == E_NOINTERFACE) { *out = entry->object; IInspectable_AddRef(*out); return S_OK; }
            return hr;
        }
    return S_OK;
}
void xaml_element_invalidate( struct xaml_element *element )
{
    while (element->parent) element = element->parent;
    if (element->hwnd) InvalidateRect( element->hwnd, NULL, TRUE );
}

LONG xaml_element_measure( struct xaml_element *element, HDC dc, LONG width )
{
    DOUBLE height;
    update_member_bindings(element);
    xaml_binding_update_style(element);
    xaml_binding_update_dimensions(element);
    xaml_binding_update_enabled(element);
    xaml_binding_update_text(element);
    if (element->visibility_binding) xaml_binding_update_visibility(element);
    if (element->visibility) return 0;
    if (element->height >= 0) height = element->height;
    else height = element->ops->measure(element, dc, width);
    height = max(element->min_height, min(element->max_height, height));
    return (LONG)(height + element->margin_top + element->margin_bottom);
}
LONG xaml_element_measure_width(struct xaml_element *element, HDC dc, LONG available)
{
    DOUBLE width;
    if (!element || element->visibility) return 0;
    xaml_binding_update_style(element);
    xaml_binding_update_dimensions(element);
    xaml_binding_update_text(element);
    if (element->width >= 0) width = element->width;
    else if (element->ops->draw == xaml_text_draw) width = xaml_text_measure_width(element, dc);
    else if (element->ops->draw == xaml_panel_draw) width = xaml_panel_measure_width(element, dc, available);
    else width = element->min_width;
    width = max(element->min_width, min(element->max_width, width));
    return min(available, (LONG)max(0, width + element->margin_left + element->margin_right));
}
HRESULT xaml_element_set_opacity( IInspectable *object, DOUBLE opacity )
{
    IInspectable *ui;
    struct xaml_element *element;
    HRESULT hr;
    if (!isfinite(opacity) || opacity < 0 || opacity > 1) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (!element) hr = E_NOINTERFACE;
    else { element->opacity = opacity; xaml_element_invalidate(element); }
    IInspectable_Release(ui);
    return hr;
}
void xaml_element_draw( struct xaml_element *element, HDC dc, const RECT *bounds )
{
    xaml_binding_update_style(element);
    xaml_binding_update_dimensions(element);
    xaml_binding_update_enabled(element);
    xaml_binding_update_text(element);
    if (element->visibility_binding) xaml_binding_update_visibility(element);
    element->bounds = *bounds;
    element->bounds.left += (LONG)element->margin_left; element->bounds.top += (LONG)element->margin_top;
    element->bounds.right -= (LONG)element->margin_right; element->bounds.bottom -= (LONG)element->margin_bottom;
    if (element->width >= 0 || element->min_width > 0 || isfinite(element->max_width) ||
        (element->horizontal_alignment != 3 && element->ops->draw == xaml_text_draw))
    {
        DOUBLE desired = element->width >= 0 ? element->width :
                element->horizontal_alignment != 3 && element->ops->draw == xaml_text_draw ?
                xaml_text_measure_width(element, dc) : element->bounds.right - element->bounds.left;
        LONG width = min(element->bounds.right - element->bounds.left, (LONG)max(element->min_width, min(element->max_width, desired)));
        if (element->horizontal_alignment == 1) element->bounds.left += (element->bounds.right - element->bounds.left - width) / 2;
        else if (element->horizontal_alignment == 2) element->bounds.left = element->bounds.right - width;
        element->bounds.right = element->bounds.left + width;
    }
    if (element->height >= 0 || element->min_height > 0 || isfinite(element->max_height))
    {
        DOUBLE desired = element->height >= 0 ? element->height : element->bounds.bottom - element->bounds.top;
        LONG height = min(element->bounds.bottom - element->bounds.top, (LONG)max(element->min_height, min(element->max_height, desired)));
        if (element->vertical_alignment == 1) element->bounds.top += (element->bounds.bottom - element->bounds.top - height) / 2;
        else if (element->vertical_alignment == 2) element->bounds.top = element->bounds.bottom - height;
        element->bounds.bottom = element->bounds.top + height;
    }
    TRACE("draw element %p owner %p parent %p visibility %d bounds %s\n", element, element->owner,
            element->parent, element->visibility, wine_dbgstr_rect(&element->bounds));
    if (!element->visibility)
    {
        if (element->opacity >= 1.0) element->ops->draw( element, dc, &element->bounds );
        else if (element->opacity > 0.0)
        {
            LONG width = element->bounds.right - element->bounds.left;
            LONG height = element->bounds.bottom - element->bounds.top;
            HDC memory = CreateCompatibleDC(dc);
            HBITMAP bitmap = width > 0 && height > 0 ? CreateCompatibleBitmap(dc, width, height) : NULL;
            if (memory && bitmap)
            {
                HGDIOBJ old = SelectObject(memory, bitmap);
                BLENDFUNCTION blend = { AC_SRC_OVER, 0, (BYTE)(element->opacity * 255.0 + 0.5), 0 };
                BitBlt(memory, 0, 0, width, height, dc, element->bounds.left, element->bounds.top, SRCCOPY);
                SetViewportOrgEx(memory, -element->bounds.left, -element->bounds.top, NULL);
                element->ops->draw(element, memory, &element->bounds);
                SetViewportOrgEx(memory, 0, 0, NULL);
                AlphaBlend(dc, element->bounds.left, element->bounds.top, width, height,
                           memory, 0, 0, width, height, blend);
                SelectObject(memory, old);
            }
            if (bitmap) DeleteObject(bitmap);
            if (memory) DeleteDC(memory);
        }
        xaml_framework_layout_updated(element);
    }
}
HRESULT xaml_draw_element_to_hdc(IInspectable *object, HDC dc, const RECT *bounds)
{
    IInspectable *ui;
    struct xaml_element *element;
    HRESULT hr;
    if (!object || !dc || !bounds) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui))) return hr;
    element = xaml_element_from_interface(ui);
    if (element) { xaml_element_draw(element, dc, bounds); hr = S_OK; }
    else hr = E_NOINTERFACE;
    IInspectable_Release(ui); return hr;
}
void xaml_element_loaded( struct xaml_element *element )
{
    if (element && element->ops->loaded) element->ops->loaded(element);
}
struct xaml_element *xaml_element_hit_test( struct xaml_element *element, POINT point )
{
    if (element->visibility || !element->hit_test_visible || !PtInRect( &element->bounds, point ) || !element->ops->hit_test) return NULL;
    return element->ops->hit_test( element, point );
}
