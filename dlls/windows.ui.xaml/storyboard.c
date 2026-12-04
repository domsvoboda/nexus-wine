/* XAML storyboard and its collection of timelines. */
#include "private.h"
#include <stdlib.h>

struct completed_handler { struct completed_handler *next; IUnknown *handler; INT64 token; };

struct storyboard
{
    IStoryboard iface;
    ITimeline timeline;
    struct completed_handler *completed;
    INT64 token;
    LONG ref;
    IInspectable *children;
};

static struct storyboard *impl_from_storyboard(IStoryboard *iface)
{ return CONTAINING_RECORD(iface, struct storyboard, iface); }

static HRESULT WINAPI storyboard_query(IStoryboard *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_ITimeline))
    {
        *out = &impl_from_storyboard(iface)->timeline;
        IStoryboard_AddRef(iface);
        return S_OK;
    }
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IAgileObject) && !IsEqualGUID(iid, &IID_IStoryboard)) return E_NOINTERFACE;
    *out = iface;
    IStoryboard_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI storyboard_addref(IStoryboard *iface)
{ return InterlockedIncrement(&impl_from_storyboard(iface)->ref); }
static ULONG WINAPI storyboard_release(IStoryboard *iface)
{
    struct storyboard *storyboard = impl_from_storyboard(iface);
    ULONG ref = InterlockedDecrement(&storyboard->ref);
    if (!ref)
    {
        struct completed_handler *event, *next;
        for (event = storyboard->completed; event; event = next) { next = event->next; IUnknown_Release(event->handler); free(event); }
        IInspectable_Release(storyboard->children); free(storyboard);
    }
    return ref;
}
static HRESULT WINAPI storyboard_iids(IStoryboard *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI storyboard_name(IStoryboard *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.Storyboard";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI storyboard_trust(IStoryboard *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI storyboard_children(IStoryboard *iface, IInspectable **out)
{
    if (!out) return E_POINTER;
    *out = impl_from_storyboard(iface)->children;
    IInspectable_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI storyboard_seek(IStoryboard *iface, INT64 offset) { return E_NOTIMPL; }
static HRESULT WINAPI storyboard_action(IStoryboard *iface) { return E_NOTIMPL; }
/* EventHandler<Object> has the IUnknown delegate ABI followed by Invoke. */
struct completed_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IInspectable *); };
static HRESULT WINAPI storyboard_begin(IStoryboard *iface)
{
    struct completed_handler *event;
    IUnknown **handlers = NULL;
    ITimelineVector *children;
    UINT32 count, i = 0;
    HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(impl_from_storyboard(iface)->children, &IID_ITimelineVector, (void **)&children))) return hr;
    hr = ITimelineVector_get_Size(children, &count);
    ITimelineVector_Release(children);
    if (FAILED(hr)) return hr;
    if (count) return E_NOTIMPL;
    for (event = impl_from_storyboard(iface)->completed; event; event = event->next) ++i;
    count = i; i = 0;
    if (count && !(handlers = calloc(count, sizeof(*handlers)))) return E_OUTOFMEMORY;
    for (event = impl_from_storyboard(iface)->completed; event; event = event->next)
    { handlers[i] = event->handler; IUnknown_AddRef(handlers[i]); ++i; }
    for (i = 0; i < count; ++i)
    {
        const struct completed_vtbl *vtbl = *(const struct completed_vtbl **)handlers[i];
        HRESULT callback = vtbl->invoke(handlers[i], (IInspectable *)iface, NULL);
        if (FAILED(callback) && SUCCEEDED(hr)) hr = callback;
        IUnknown_Release(handlers[i]);
    }
    free(handlers);
    return hr;
}
static struct storyboard *from_timeline(ITimeline *iface) { return CONTAINING_RECORD(iface, struct storyboard, timeline); }
static HRESULT WINAPI timeline_query(ITimeline *iface, REFIID iid, void **out) { return storyboard_query(&from_timeline(iface)->iface, iid, out); }
static ULONG WINAPI timeline_addref(ITimeline *iface) { return storyboard_addref(&from_timeline(iface)->iface); }
static ULONG WINAPI timeline_release(ITimeline *iface) { return storyboard_release(&from_timeline(iface)->iface); }
static HRESULT WINAPI timeline_iids(ITimeline *iface, ULONG *count, IID **out) { return storyboard_iids(NULL, count, out); }
static HRESULT WINAPI timeline_name(ITimeline *iface, HSTRING *out) { return storyboard_name(NULL, out); }
static HRESULT WINAPI timeline_trust(ITimeline *iface, TrustLevel *out) { return storyboard_trust(NULL, out); }
static HRESULT WINAPI timeline_get_bool(ITimeline *iface, boolean *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_bool(ITimeline *iface, boolean value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_get_object(ITimeline *iface, IInspectable **value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_object(ITimeline *iface, IInspectable *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_get_duration(ITimeline *iface, __x_ABI_CWine_CXaml_CXamlDuration *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_duration(ITimeline *iface, __x_ABI_CWine_CXaml_CXamlDuration value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_get_double(ITimeline *iface, DOUBLE *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_double(ITimeline *iface, DOUBLE value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_get_int(ITimeline *iface, INT32 *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_int(ITimeline *iface, INT32 value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_get_repeat(ITimeline *iface, __x_ABI_CWine_CXaml_CXamlRepeatBehavior *value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_put_repeat(ITimeline *iface, __x_ABI_CWine_CXaml_CXamlRepeatBehavior value) { return E_NOTIMPL; }
static HRESULT WINAPI timeline_add_completed(ITimeline *iface, IInspectable *handler, EventRegistrationToken *token)
{
    struct storyboard *storyboard = from_timeline(iface);
    struct completed_handler *event, **tail;
    if (!handler || !token) return E_POINTER;
    if (!(event = calloc(1, sizeof(*event)))) return E_OUTOFMEMORY;
    event->handler = (IUnknown *)handler; IUnknown_AddRef(event->handler);
    token->value = event->token = ++storyboard->token;
    for (tail = &storyboard->completed; *tail; tail = &(*tail)->next) ;
    *tail = event;
    return S_OK;
}
static HRESULT WINAPI timeline_remove_completed(ITimeline *iface, EventRegistrationToken token)
{
    struct completed_handler **cursor, *event;
    for (cursor = &from_timeline(iface)->completed; (event = *cursor); cursor = &event->next)
        if (event->token == token.value) { *cursor = event->next; IUnknown_Release(event->handler); free(event); break; }
    return S_OK;
}
static const ITimelineVtbl timeline_vtbl = {timeline_query, timeline_addref, timeline_release, timeline_iids, timeline_name, timeline_trust,
    timeline_get_bool, timeline_put_bool, timeline_get_object, timeline_put_object, timeline_get_duration, timeline_put_duration,
    timeline_get_double, timeline_put_double, timeline_get_int, timeline_put_int, timeline_get_repeat, timeline_put_repeat,
    timeline_add_completed, timeline_remove_completed};
static HRESULT WINAPI storyboard_state(IStoryboard *iface, INT32 *out)
{ if (!out) return E_POINTER; return E_NOTIMPL; }
static HRESULT WINAPI storyboard_time(IStoryboard *iface, INT64 *out)
{ if (!out) return E_POINTER; return E_NOTIMPL; }
static const IStoryboardVtbl storyboard_vtbl =
{
    storyboard_query, storyboard_addref, storyboard_release, storyboard_iids, storyboard_name, storyboard_trust,
    storyboard_children, storyboard_seek, storyboard_action, storyboard_begin, storyboard_action,
    storyboard_action, storyboard_state, storyboard_time, storyboard_seek, storyboard_action
};

static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) &&
        !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE;
    *out = iface;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out)
{ return storyboard_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out)
{ return storyboard_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out)
{ return storyboard_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct storyboard *storyboard;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(storyboard = calloc(1, sizeof(*storyboard)))) return E_OUTOFMEMORY;
    storyboard->iface.lpVtbl = &storyboard_vtbl;
    storyboard->timeline.lpVtbl = &timeline_vtbl;
    storyboard->ref = 1;
    if (FAILED(hr = xaml_visual_vector_create(5, &storyboard->children))) { free(storyboard); return hr; }
    *out = (IInspectable *)&storyboard->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl =
{ factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate };
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_storyboard_factory = &factory;
