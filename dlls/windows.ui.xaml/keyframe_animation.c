/* XAML double keyframe animation properties. */
#include "private.h"
#include <stdlib.h>

struct keyframe_animation
{
    IDoubleAnimationUsingKeyFrames iface;
    ITimeline timeline;
    LONG ref;
    IInspectable *frames;
    HSTRING target_name, target_property;
    boolean dependent;
};
static struct keyframe_animation *impl_from_animation(IDoubleAnimationUsingKeyFrames *iface)
{ return CONTAINING_RECORD(iface, struct keyframe_animation, iface); }
static struct keyframe_animation *impl_from_timeline(ITimeline *iface)
{ return CONTAINING_RECORD(iface, struct keyframe_animation, timeline); }
static HRESULT WINAPI animation_query(IDoubleAnimationUsingKeyFrames *iface, REFIID iid, void **out)
{
    struct keyframe_animation *animation = impl_from_animation(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDoubleAnimationUsingKeyFrames)) *out = iface;
    else if (IsEqualGUID(iid, &IID_ITimeline)) *out = &animation->timeline;
    else return E_NOINTERFACE;
    IDoubleAnimationUsingKeyFrames_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI animation_addref(IDoubleAnimationUsingKeyFrames *iface)
{ return InterlockedIncrement(&impl_from_animation(iface)->ref); }
static ULONG WINAPI animation_release(IDoubleAnimationUsingKeyFrames *iface)
{
    struct keyframe_animation *animation = impl_from_animation(iface);
    ULONG ref = InterlockedDecrement(&animation->ref);
    if (!ref) { IInspectable_Release(animation->frames); WindowsDeleteString(animation->target_name); WindowsDeleteString(animation->target_property); free(animation); }
    return ref;
}
static HRESULT WINAPI animation_iids(IDoubleAnimationUsingKeyFrames *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI animation_name(IDoubleAnimationUsingKeyFrames *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI animation_trust(IDoubleAnimationUsingKeyFrames *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI animation_frames(IDoubleAnimationUsingKeyFrames *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = impl_from_animation(iface)->frames; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI animation_get_dependent(IDoubleAnimationUsingKeyFrames *iface, boolean *out)
{ if (!out) return E_POINTER; *out = impl_from_animation(iface)->dependent; return S_OK; }
static HRESULT WINAPI animation_set_dependent(IDoubleAnimationUsingKeyFrames *iface, boolean value)
{ impl_from_animation(iface)->dependent = !!value; return S_OK; }
static const IDoubleAnimationUsingKeyFramesVtbl animation_vtbl =
{ animation_query, animation_addref, animation_release, animation_iids, animation_name, animation_trust,
  animation_frames, animation_get_dependent, animation_set_dependent };
static HRESULT WINAPI timeline_query(ITimeline *iface, REFIID iid, void **out)
{ return animation_query(&impl_from_timeline(iface)->iface, iid, out); }
static ULONG WINAPI timeline_addref(ITimeline *iface) { return animation_addref(&impl_from_timeline(iface)->iface); }
static ULONG WINAPI timeline_release(ITimeline *iface) { return animation_release(&impl_from_timeline(iface)->iface); }
static HRESULT WINAPI timeline_iids(ITimeline *iface, ULONG *count, IID **out)
{ return animation_iids(&impl_from_timeline(iface)->iface, count, out); }
static HRESULT WINAPI timeline_name(ITimeline *iface, HSTRING *out)
{ return animation_name(&impl_from_timeline(iface)->iface, out); }
static HRESULT WINAPI timeline_trust(ITimeline *iface, TrustLevel *out)
{ return animation_trust(&impl_from_timeline(iface)->iface, out); }
#define GET_STUB(name, type) static HRESULT WINAPI timeline_get_##name(ITimeline *iface, type *out) { if (!out) return E_POINTER; return E_NOTIMPL; }
#define SET_STUB(name, type) static HRESULT WINAPI timeline_set_##name(ITimeline *iface, type value) { return E_NOTIMPL; }
GET_STUB(reverse, boolean) SET_STUB(reverse, boolean)
GET_STUB(begin, IInspectable *) SET_STUB(begin, IInspectable *)
GET_STUB(duration, __x_ABI_CWine_CXaml_CXamlDuration) SET_STUB(duration, __x_ABI_CWine_CXaml_CXamlDuration)
GET_STUB(speed, DOUBLE) SET_STUB(speed, DOUBLE)
GET_STUB(fill, INT32) SET_STUB(fill, INT32)
GET_STUB(repeat, __x_ABI_CWine_CXaml_CXamlRepeatBehavior) SET_STUB(repeat, __x_ABI_CWine_CXaml_CXamlRepeatBehavior)
#undef GET_STUB
#undef SET_STUB
static HRESULT WINAPI timeline_add_completed(ITimeline *iface, IInspectable *handler, EventRegistrationToken *token)
{ if (!token) return E_POINTER; return E_NOTIMPL; }
static HRESULT WINAPI timeline_remove_completed(ITimeline *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const ITimelineVtbl timeline_vtbl =
{ timeline_query, timeline_addref, timeline_release, timeline_iids, timeline_name, timeline_trust,
  timeline_get_reverse, timeline_set_reverse, timeline_get_begin, timeline_set_begin, timeline_get_duration, timeline_set_duration,
  timeline_get_speed, timeline_set_speed, timeline_get_fill, timeline_set_fill, timeline_get_repeat, timeline_set_repeat,
  timeline_add_completed, timeline_remove_completed };
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return animation_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return animation_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return animation_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct keyframe_animation *animation;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(animation = calloc(1, sizeof(*animation)))) return E_OUTOFMEMORY;
    animation->iface.lpVtbl = &animation_vtbl;
    animation->timeline.lpVtbl = &timeline_vtbl;
    animation->ref = 1;
    if (FAILED(hr = xaml_visual_vector_create(6, &animation->frames))) { free(animation); return hr; }
    *out = (IInspectable *)&animation->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl =
{ factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate };
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_keyframe_animation_factory = &factory;

HRESULT xaml_keyframe_animation_set_target(IInspectable *object, BOOL property, HSTRING value)
{
    IDoubleAnimationUsingKeyFrames *iface;
    struct keyframe_animation *animation;
    HSTRING copy, *slot;
    HRESULT hr;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IDoubleAnimationUsingKeyFrames, (void **)&iface))) return hr;
    animation = impl_from_animation(iface);
    if (SUCCEEDED(hr = WindowsDuplicateString(value, &copy)))
    {
        slot = property ? &animation->target_property : &animation->target_name;
        WindowsDeleteString(*slot);
        *slot = copy;
    }
    IDoubleAnimationUsingKeyFrames_Release(iface);
    return hr;
}
