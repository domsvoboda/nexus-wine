/* XAML easing double keyframes. */
#include "private.h"
#include <stdlib.h>

struct double_keyframe
{
    IDoubleKeyFrame iface;
    IEasingDoubleKeyFrame easing;
    LONG ref;
    DOUBLE value;
    __x_ABI_CWine_CXaml_CXamlKeyTime time;
    IInspectable *function;
};
static struct double_keyframe *from_frame(IDoubleKeyFrame *iface)
{ return CONTAINING_RECORD(iface, struct double_keyframe, iface); }
static struct double_keyframe *from_easing(IEasingDoubleKeyFrame *iface)
{ return CONTAINING_RECORD(iface, struct double_keyframe, easing); }
static HRESULT WINAPI frame_query(IDoubleKeyFrame *iface, REFIID iid, void **out)
{
    struct double_keyframe *frame = from_frame(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IDoubleKeyFrame)) *out = iface;
    else if (IsEqualGUID(iid, &IID_IEasingDoubleKeyFrame)) *out = &frame->easing;
    else return E_NOINTERFACE;
    IDoubleKeyFrame_AddRef(iface);
    return S_OK;
}
static ULONG WINAPI frame_addref(IDoubleKeyFrame *iface) { return InterlockedIncrement(&from_frame(iface)->ref); }
static ULONG WINAPI frame_release(IDoubleKeyFrame *iface)
{
    struct double_keyframe *frame = from_frame(iface);
    ULONG ref = InterlockedDecrement(&frame->ref);
    if (!ref) { if (frame->function) IInspectable_Release(frame->function); free(frame); }
    return ref;
}
static HRESULT WINAPI frame_iids(IDoubleKeyFrame *iface, ULONG *count, IID **out)
{ if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI frame_name(IDoubleKeyFrame *iface, HSTRING *out)
{
    static const WCHAR name[] = L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, out);
}
static HRESULT WINAPI frame_trust(IDoubleKeyFrame *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI frame_get_value(IDoubleKeyFrame *iface, DOUBLE *out)
{ if (!out) return E_POINTER; *out = from_frame(iface)->value; return S_OK; }
static HRESULT WINAPI frame_set_value(IDoubleKeyFrame *iface, DOUBLE value)
{ from_frame(iface)->value = value; return S_OK; }
static HRESULT WINAPI frame_get_time(IDoubleKeyFrame *iface, __x_ABI_CWine_CXaml_CXamlKeyTime *out)
{ if (!out) return E_POINTER; *out = from_frame(iface)->time; return S_OK; }
static HRESULT WINAPI frame_set_time(IDoubleKeyFrame *iface, __x_ABI_CWine_CXaml_CXamlKeyTime value)
{ if (value.duration < 0) return E_INVALIDARG; from_frame(iface)->time = value; return S_OK; }
static const IDoubleKeyFrameVtbl frame_vtbl = {frame_query, frame_addref, frame_release, frame_iids, frame_name, frame_trust,
    frame_get_value, frame_set_value, frame_get_time, frame_set_time};
static HRESULT WINAPI easing_query(IEasingDoubleKeyFrame *iface, REFIID iid, void **out)
{ return frame_query(&from_easing(iface)->iface, iid, out); }
static ULONG WINAPI easing_addref(IEasingDoubleKeyFrame *iface) { return frame_addref(&from_easing(iface)->iface); }
static ULONG WINAPI easing_release(IEasingDoubleKeyFrame *iface) { return frame_release(&from_easing(iface)->iface); }
static HRESULT WINAPI easing_iids(IEasingDoubleKeyFrame *iface, ULONG *count, IID **out)
{ return frame_iids(&from_easing(iface)->iface, count, out); }
static HRESULT WINAPI easing_name(IEasingDoubleKeyFrame *iface, HSTRING *out) { return frame_name(&from_easing(iface)->iface, out); }
static HRESULT WINAPI easing_trust(IEasingDoubleKeyFrame *iface, TrustLevel *out) { return frame_trust(&from_easing(iface)->iface, out); }
static HRESULT WINAPI easing_get_function(IEasingDoubleKeyFrame *iface, IInspectable **out)
{ if (!out) return E_POINTER; *out = from_easing(iface)->function; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI easing_set_function(IEasingDoubleKeyFrame *iface, IInspectable *value)
{
    struct double_keyframe *frame = from_easing(iface);
    IInspectable *old = frame->function;
    if (value) IInspectable_AddRef(value);
    frame->function = value;
    if (old) IInspectable_Release(old);
    return S_OK;
}
static const IEasingDoubleKeyFrameVtbl easing_vtbl = {easing_query, easing_addref, easing_release, easing_iids, easing_name,
    easing_trust, easing_get_function, easing_set_function};
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **out) { return frame_iids(NULL, count, out); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return frame_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return frame_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
    struct double_keyframe *frame;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(frame = calloc(1, sizeof(*frame)))) return E_OUTOFMEMORY;
    frame->iface.lpVtbl = &frame_vtbl;
    frame->easing.lpVtbl = &easing_vtbl;
    frame->ref = 1;
    *out = (IInspectable *)&frame->iface;
    return S_OK;
}
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_double_keyframe_factory = &factory;
