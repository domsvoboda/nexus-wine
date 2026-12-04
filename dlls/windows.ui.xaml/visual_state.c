/* VisualStateManager statics for XBF-backed control content. */
#include "private.h"
#include <stdlib.h>
#include <math.h>

struct adaptive_trigger { IAdaptiveTrigger iface; LONG ref; DOUBLE width, height; };
static struct adaptive_trigger *trigger_from_iface(IAdaptiveTrigger *iface) { return CONTAINING_RECORD(iface, struct adaptive_trigger, iface); }
static HRESULT WINAPI trigger_query(IAdaptiveTrigger *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IAdaptiveTrigger)) return E_NOINTERFACE;
    *out = iface; IAdaptiveTrigger_AddRef(iface); return S_OK;
}
static ULONG WINAPI trigger_addref(IAdaptiveTrigger *iface) { return InterlockedIncrement(&trigger_from_iface(iface)->ref); }
static ULONG WINAPI trigger_release(IAdaptiveTrigger *iface) { struct adaptive_trigger *trigger = trigger_from_iface(iface); ULONG ref = InterlockedDecrement(&trigger->ref); if (!ref) free(trigger); return ref; }
static HRESULT WINAPI trigger_iids(IAdaptiveTrigger *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI trigger_name(IAdaptiveTrigger *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.AdaptiveTrigger"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI trigger_trust(IAdaptiveTrigger *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI trigger_get_width(IAdaptiveTrigger *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = trigger_from_iface(iface)->width; return S_OK; }
static HRESULT WINAPI trigger_set_width(IAdaptiveTrigger *iface, DOUBLE value) { if (!isfinite(value) || value < 0) return E_INVALIDARG; trigger_from_iface(iface)->width = value; return S_OK; }
static HRESULT WINAPI trigger_get_height(IAdaptiveTrigger *iface, DOUBLE *out) { if (!out) return E_POINTER; *out = trigger_from_iface(iface)->height; return S_OK; }
static HRESULT WINAPI trigger_set_height(IAdaptiveTrigger *iface, DOUBLE value) { if (!isfinite(value) || value < 0) return E_INVALIDARG; trigger_from_iface(iface)->height = value; return S_OK; }
static const IAdaptiveTriggerVtbl trigger_vtbl = {trigger_query, trigger_addref, trigger_release, trigger_iids, trigger_name, trigger_trust, trigger_get_width, trigger_set_width, trigger_get_height, trigger_set_height};
HRESULT xaml_adaptive_trigger_create(DOUBLE width, DOUBLE height, IAdaptiveTrigger **out)
{
    struct adaptive_trigger *trigger;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(trigger = calloc(1, sizeof(*trigger)))) return E_OUTOFMEMORY;
    trigger->iface.lpVtbl = &trigger_vtbl; trigger->ref = 1; trigger->width = width; trigger->height = height;
    *out = &trigger->iface; return S_OK;
}

struct named_state { IVisualState iface; LONG ref; HSTRING name; IInspectable *storyboard; };
static struct named_state *from_state(IVisualState *iface) { return CONTAINING_RECORD(iface, struct named_state, iface); }
static HRESULT WINAPI state_query(IVisualState *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IVisualState)) return E_NOINTERFACE; *out = iface; IVisualState_AddRef(iface); return S_OK; }
static ULONG WINAPI state_addref(IVisualState *iface) { return InterlockedIncrement(&from_state(iface)->ref); }
static ULONG WINAPI state_release(IVisualState *iface)
{ struct named_state *state = from_state(iface); ULONG ref = InterlockedDecrement(&state->ref); if (!ref) { WindowsDeleteString(state->name); if (state->storyboard) IInspectable_Release(state->storyboard); free(state); } return ref; }
static HRESULT WINAPI state_iids(IVisualState *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI state_class_name(IVisualState *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.VisualState"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI state_trust(IVisualState *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI state_name(IVisualState *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_state(iface)->name, out); }
static HRESULT WINAPI state_get_storyboard(IVisualState *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_state(iface)->storyboard; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI state_set_storyboard(IVisualState *iface, IInspectable *value) { struct named_state *state = from_state(iface); IInspectable *old = state->storyboard; if (value) IInspectable_AddRef(value); state->storyboard = value; if (old) IInspectable_Release(old); return S_OK; }
static const IVisualStateVtbl state_vtbl = {state_query, state_addref, state_release, state_iids, state_class_name, state_trust, state_name, state_get_storyboard, state_set_storyboard};

struct state_event { struct state_event *next; IVisualStateChangedEventHandler *handler; INT64 token; BOOL changing; };
struct named_group { IVisualStateGroup iface; LONG ref; HSTRING name; IVisualStateVector *states; IInspectable *transitions; IVisualState *current; struct state_event *events; INT64 next_event; };
static struct named_group *from_group(IVisualStateGroup *iface) { return CONTAINING_RECORD(iface, struct named_group, iface); }
static HRESULT WINAPI group_query(IVisualStateGroup *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IVisualStateGroup)) return E_NOINTERFACE; *out = iface; IVisualStateGroup_AddRef(iface); return S_OK; }
static ULONG WINAPI group_addref(IVisualStateGroup *iface) { return InterlockedIncrement(&from_group(iface)->ref); }
static ULONG WINAPI group_release(IVisualStateGroup *iface)
{ struct named_group *group = from_group(iface); ULONG ref = InterlockedDecrement(&group->ref); if (!ref) { struct state_event *event, *next; for (event = group->events; event; event = next) { next = event->next; IVisualStateChangedEventHandler_Release(event->handler); free(event); } WindowsDeleteString(group->name); if (group->current) IVisualState_Release(group->current); if (group->states) IVisualStateVector_Release(group->states); if (group->transitions) IInspectable_Release(group->transitions); free(group); } return ref; }
static HRESULT WINAPI group_iids(IVisualStateGroup *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI group_class_name(IVisualStateGroup *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.VisualStateGroup"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI group_trust(IVisualStateGroup *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI group_name(IVisualStateGroup *iface, HSTRING *out) { if (!out) return E_POINTER; return WindowsDuplicateString(from_group(iface)->name, out); }
static HRESULT WINAPI group_transitions(IVisualStateGroup *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_group(iface)->transitions; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI group_states(IVisualStateGroup *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = (IInspectable *)from_group(iface)->states; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI group_current(IVisualStateGroup *iface, IVisualState **out)
{ if (!out) return E_POINTER; *out = from_group(iface)->current; if (*out) IVisualState_AddRef(*out); return S_OK; }
static HRESULT add_group_event(IVisualStateGroup *iface, IUnknown *handler, EventRegistrationToken *token, BOOL changing)
{
    struct named_group *group = from_group(iface); struct state_event *event; IVisualStateChangedEventHandler *typed;
    HRESULT hr;
    if (!handler || !token) return E_POINTER;
    if (FAILED(hr = IUnknown_QueryInterface(handler, &IID_IVisualStateChangedEventHandler, (void **)&typed))) return hr;
    if (!(event = calloc(1, sizeof(*event)))) { IVisualStateChangedEventHandler_Release(typed); return E_OUTOFMEMORY; }
    event->handler = typed; event->changing = changing; event->token = ++group->next_event;
    token->value = event->token; event->next = group->events; group->events = event;
    return S_OK;
}
static HRESULT remove_group_event(IVisualStateGroup *iface, EventRegistrationToken token, BOOL changing)
{
    struct state_event **cursor, *event;
    for (cursor = &from_group(iface)->events; (event = *cursor); cursor = &event->next)
        if (event->token == token.value && event->changing == changing)
        { *cursor = event->next; IVisualStateChangedEventHandler_Release(event->handler); free(event); break; }
    return S_OK;
}
static HRESULT WINAPI group_add_changed(IVisualStateGroup *iface, IUnknown *handler, EventRegistrationToken *token) { return add_group_event(iface, handler, token, FALSE); }
static HRESULT WINAPI group_remove_changed(IVisualStateGroup *iface, EventRegistrationToken token) { return remove_group_event(iface, token, FALSE); }
static HRESULT WINAPI group_add_changing(IVisualStateGroup *iface, IUnknown *handler, EventRegistrationToken *token) { return add_group_event(iface, handler, token, TRUE); }
static HRESULT WINAPI group_remove_changing(IVisualStateGroup *iface, EventRegistrationToken token) { return remove_group_event(iface, token, TRUE); }
static const IVisualStateGroupVtbl group_vtbl = {group_query, group_addref, group_release, group_iids, group_class_name, group_trust, group_name,
    group_transitions, group_states, group_current, group_add_changed, group_remove_changed, group_add_changing, group_remove_changing};

struct state_changed_args { IVisualStateChangedEventArgs iface; LONG ref; IVisualState *old_state, *new_state; IInspectable *control; };
static struct state_changed_args *from_args(IVisualStateChangedEventArgs *iface) { return CONTAINING_RECORD(iface, struct state_changed_args, iface); }
static HRESULT WINAPI args_query(IVisualStateChangedEventArgs *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IVisualStateChangedEventArgs)) return E_NOINTERFACE; *out = iface; IVisualStateChangedEventArgs_AddRef(iface); return S_OK; }
static ULONG WINAPI args_addref(IVisualStateChangedEventArgs *iface) { return InterlockedIncrement(&from_args(iface)->ref); }
static ULONG WINAPI args_release(IVisualStateChangedEventArgs *iface)
{ struct state_changed_args *args = from_args(iface); ULONG ref = InterlockedDecrement(&args->ref); if (!ref) { if (args->old_state) IVisualState_Release(args->old_state); if (args->new_state) IVisualState_Release(args->new_state); if (args->control) IInspectable_Release(args->control); free(args); } return ref; }
static HRESULT WINAPI args_iids(IVisualStateChangedEventArgs *iface, ULONG *count, IID **out) { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI args_name(IVisualStateChangedEventArgs *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.VisualStateChangedEventArgs"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI args_trust(IVisualStateChangedEventArgs *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT get_state(IVisualState *value, IVisualState **out) { if (!out) return E_POINTER; *out = value; if (value) IVisualState_AddRef(value); return S_OK; }
static HRESULT set_state(IVisualState **slot, IVisualState *value) { IVisualState *old = *slot; if (value) IVisualState_AddRef(value); *slot = value; if (old) IVisualState_Release(old); return S_OK; }
static HRESULT WINAPI args_get_old(IVisualStateChangedEventArgs *iface, IVisualState **out) { return get_state(from_args(iface)->old_state, out); }
static HRESULT WINAPI args_set_old(IVisualStateChangedEventArgs *iface, IVisualState *value) { return set_state(&from_args(iface)->old_state, value); }
static HRESULT WINAPI args_get_new(IVisualStateChangedEventArgs *iface, IVisualState **out) { return get_state(from_args(iface)->new_state, out); }
static HRESULT WINAPI args_set_new(IVisualStateChangedEventArgs *iface, IVisualState *value) { return set_state(&from_args(iface)->new_state, value); }
static HRESULT WINAPI args_get_control(IVisualStateChangedEventArgs *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_args(iface)->control; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI args_set_control(IVisualStateChangedEventArgs *iface, IInspectable *value)
{
    struct state_changed_args *args = from_args(iface);
    IInspectable *old = args->control, *control = NULL;
    HRESULT hr;
    if (value && FAILED(hr = IInspectable_QueryInterface(value, &IID_IControl, (void **)&control))) return hr;
    args->control = control;
    if (old) IInspectable_Release(old);
    return S_OK;
}
static const IVisualStateChangedEventArgsVtbl args_vtbl = {args_query, args_addref, args_release, args_iids, args_name, args_trust, args_get_old, args_set_old, args_get_new, args_set_new, args_get_control, args_set_control};
static HRESULT notify_group(struct named_group *group, BOOL changing, IVisualStateChangedEventArgs *args)
{
    struct state_event *event;
    IVisualStateChangedEventHandler **handlers = NULL;
    UINT32 count = 0, i = 0;
    HRESULT hr = S_OK;
    for (event = group->events; event; event = event->next) if (event->changing == changing) ++count;
    if (count && !(handlers = calloc(count, sizeof(*handlers)))) return E_OUTOFMEMORY;
    for (event = group->events; event; event = event->next)
        if (event->changing == changing) { handlers[i] = event->handler; IVisualStateChangedEventHandler_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        HRESULT event_hr = IVisualStateChangedEventHandler_Invoke(handlers[i], (IInspectable *)&group->iface, args);
        if (FAILED(event_hr) && SUCCEEDED(hr)) hr = event_hr;
        IVisualStateChangedEventHandler_Release(handlers[i]);
    }
    free(handlers);
    return hr;
}

HRESULT xaml_visual_group_add_state(IInspectable *group_object, IInspectable *state)
{
    IVisualStateGroup *iface;
    HRESULT hr = IInspectable_QueryInterface(group_object, &IID_IVisualStateGroup, (void **)&iface);
    if (FAILED(hr)) return hr;
    if (iface->lpVtbl != &group_vtbl) hr = E_NOINTERFACE;
    else hr = IVisualStateVector_Append(from_group(iface)->states, state);
    IVisualStateGroup_Release(iface);
    return hr;
}
struct xaml_group_change { IVisualStateGroup *group; IVisualState *next; struct state_changed_args *args; };
void xaml_visual_group_cancel_change(struct xaml_group_change *change)
{
    if (!change) return;
    if (change->args) IVisualStateChangedEventArgs_Release(&change->args->iface);
    if (change->next) IVisualState_Release(change->next);
    if (change->group) IVisualStateGroup_Release(change->group);
    free(change);
}
HRESULT xaml_visual_group_begin_change(IInspectable *group_object, HSTRING name, IInspectable *control, struct xaml_group_change **out)
{
    IVisualStateGroup *iface;
    IVisualState *state = NULL;
    IInspectable *item = NULL;
    HSTRING candidate = NULL;
    struct xaml_group_change *change = NULL;
    UINT32 i, count;
    INT32 comparison;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    hr = IInspectable_QueryInterface(group_object, &IID_IVisualStateGroup, (void **)&iface);
    if (FAILED(hr)) return hr;
    if (iface->lpVtbl != &group_vtbl) { hr = E_NOINTERFACE; goto done; }
    if (name && FAILED(hr = IVisualStateVector_get_Size(from_group(iface)->states, &count))) goto done;
    for (i = 0; name && i < count; ++i)
    {
        hr = IVisualStateVector_GetAt(from_group(iface)->states, i, &item);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(item, &IID_IVisualState, (void **)&state);
        if (SUCCEEDED(hr)) hr = IVisualState_get_Name(state, &candidate);
        if (SUCCEEDED(hr)) hr = WindowsCompareStringOrdinal(candidate, name, &comparison);
        WindowsDeleteString(candidate); candidate = NULL;
        if (item) { IInspectable_Release(item); item = NULL; }
        if (FAILED(hr) || !comparison) break;
        IVisualState_Release(state); state = NULL;
    }
    if (name && SUCCEEDED(hr) && !state) hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (SUCCEEDED(hr))
    {
        struct named_group *group = from_group(iface);
        if (group->current == state) { hr = S_FALSE; goto done; }
        if (!(change = calloc(1, sizeof(*change))) || !(change->args = calloc(1, sizeof(*change->args))))
        { hr = E_OUTOFMEMORY; goto done; }
        change->group = iface; IVisualStateGroup_AddRef(iface);
        change->next = state; state = NULL;
        change->args->iface.lpVtbl = &args_vtbl; change->args->ref = 1;
        args_set_old(&change->args->iface, group->current); args_set_new(&change->args->iface, change->next);
        hr = args_set_control(&change->args->iface, control);
        if (SUCCEEDED(hr)) hr = notify_group(group, TRUE, &change->args->iface);
        if (SUCCEEDED(hr)) { *out = change; change = NULL; }
    }
done:
    if (candidate) WindowsDeleteString(candidate);
    if (item) IInspectable_Release(item);
    if (state) IVisualState_Release(state);
    IVisualStateGroup_Release(iface);
    xaml_visual_group_cancel_change(change);
    return hr;
}
HRESULT xaml_visual_group_complete_change(struct xaml_group_change *change)
{
    struct named_group *group;
    IVisualState *old;
    HRESULT hr;
    if (!change) return S_OK;
    group = from_group(change->group);
    old = group->current; group->current = change->next; change->next = NULL;
    if (old) IVisualState_Release(old);
    hr = notify_group(group, FALSE, &change->args->iface);
    if (SUCCEEDED(hr) && group->current && group->current == change->args->new_state)
    {
        IInspectable *object = NULL;
        IStoryboard *storyboard = NULL;
        if (SUCCEEDED(IVisualState_get_Storyboard(group->current, &object)) && object)
        {
            if (SUCCEEDED(IInspectable_QueryInterface(object, &IID_IStoryboard, (void **)&storyboard)))
            { hr = IStoryboard_Begin(storyboard); IStoryboard_Release(storyboard); }
            IInspectable_Release(object);
        }
    }
    xaml_visual_group_cancel_change(change);
    return hr;
}

HRESULT xaml_create_named_visual_object(HSTRING name, BOOL group, IInspectable **out)
{
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (group)
    {
        struct named_group *object = calloc(1, sizeof(*object));
        if (!object) return E_OUTOFMEMORY;
        object->iface.lpVtbl = &group_vtbl; object->ref = 1;
        if (FAILED(hr = WindowsDuplicateString(name, &object->name))) { free(object); return hr; }
        if (FAILED(hr = xaml_visual_vector_create(FALSE, (IInspectable **)&object->states))) { WindowsDeleteString(object->name); free(object); return hr; }
        if (FAILED(hr = xaml_visual_vector_create(2, &object->transitions))) { IVisualStateVector_Release(object->states); WindowsDeleteString(object->name); free(object); return hr; }
        *out = (IInspectable *)&object->iface;
    }
    else
    {
        struct named_state *object = calloc(1, sizeof(*object));
        if (!object) return E_OUTOFMEMORY;
        object->iface.lpVtbl = &state_vtbl; object->ref = 1;
        if (FAILED(hr = WindowsDuplicateString(name, &object->name))) { free(object); return hr; }
        *out = (IInspectable *)&object->iface;
    }
    return S_OK;
}

static IActivationFactory factory;
static IVisualStateManagerStatics statics;

static HRESULT query(REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IActivationFactory) || IsEqualGUID(iid, &IID_IAgileObject)) *out = &factory;
    else if (IsEqualGUID(iid, &IID_IVisualStateManagerStatics)) *out = &statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { return query(iid, out); }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{ static const WCHAR name[] = L"Windows.UI.Xaml.VisualStateManager"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};

static HRESULT WINAPI statics_query(IVisualStateManagerStatics *iface, REFIID iid, void **out) { return query(iid, out); }
static ULONG WINAPI statics_ref(IVisualStateManagerStatics *iface) { return 2; }
static HRESULT WINAPI statics_iids(IVisualStateManagerStatics *iface, ULONG *count, IID **iids) { return factory_iids(NULL, count, iids); }
static HRESULT WINAPI statics_name(IVisualStateManagerStatics *iface, HSTRING *out) { return factory_name(NULL, out); }
static HRESULT WINAPI statics_trust(IVisualStateManagerStatics *iface, TrustLevel *out) { return factory_trust(NULL, out); }
static HRESULT WINAPI get_groups(IVisualStateManagerStatics *iface, IInspectable *element, IInspectable **out)
{
    IInspectable *host = NULL; HRESULT hr;
    if (!out) return E_POINTER; *out = NULL;
    if (FAILED(hr = xaml_visual_state_host(element, FALSE, &host))) return hr;
    hr = xaml_grid_get_named_groups(host, out); IInspectable_Release(host); return hr;
}
static HRESULT WINAPI get_property(IVisualStateManagerStatics *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_manager(IVisualStateManagerStatics *iface, IInspectable *element, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI set_manager(IVisualStateManagerStatics *iface, IInspectable *element, IInspectable *manager)
{ return E_NOTIMPL; }
static HRESULT WINAPI go_to_state(IVisualStateManagerStatics *iface, IInspectable *control, HSTRING name,
                                  boolean transitions, boolean *found)
{
    IUserControl *user = NULL;
    IContentControl *content_control = NULL;
    IControl *base_control = NULL;
    IInspectable *content = NULL, *host = NULL;
    HRESULT hr;
    if (!control || !name || !found) return E_INVALIDARG;
    *found = FALSE;
    hr = xaml_control_template_root(control, &content);
    if (SUCCEEDED(hr) && content) { /* Use the applied control template's state groups. */ }
    else if (SUCCEEDED(IInspectable_QueryInterface(control, &IID_IUserControl, (void **)&user)))
    { hr = IUserControl_get_Content(user, &content); IUserControl_Release(user); }
    else if (SUCCEEDED(IInspectable_QueryInterface(control, &IID_IContentControl, (void **)&content_control)))
    { hr = IContentControl_get_Content(content_control, &content); IContentControl_Release(content_control); }
    else if (SUCCEEDED(IInspectable_QueryInterface(control, &IID_IControl, (void **)&base_control)))
    {
        IControl_Release(base_control);
        /* A control without an instantiated template has no state groups. */
        return S_OK;
    }
    else return E_NOINTERFACE;
    if (SUCCEEDED(hr) && content)
    {
        hr = xaml_visual_state_host(content, FALSE, &host);
        if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) hr = S_OK;
        else if (SUCCEEDED(hr)) hr = xaml_grid_go_to_visual_state(host, control, name, transitions, found);
    }
    if (host) IInspectable_Release(host);
    if (content) IInspectable_Release(content);
    return hr;
}
static const IVisualStateManagerStaticsVtbl statics_vtbl = {statics_query, statics_ref, statics_ref, statics_iids,
    statics_name, statics_trust, get_groups, get_property, get_manager, set_manager, go_to_state};
static IVisualStateManagerStatics statics = {&statics_vtbl};
IActivationFactory *xaml_visual_state_manager_factory = &factory;
