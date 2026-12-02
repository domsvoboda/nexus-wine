#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_UI_Xaml_Interop
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include <stdio.h>

struct handler { const struct handler_vtbl *vtbl; LONG refs; unsigned int calls; };
struct handler_vtbl { HRESULT (WINAPI *query)(struct handler *, REFIID, void **); ULONG (WINAPI *addref)(struct handler *); ULONG (WINAPI *release)(struct handler *); HRESULT (WINAPI *invoke)(struct handler *, IInspectable *, IInspectable *); };
static HRESULT WINAPI handler_query(struct handler *handler, REFIID iid, void **out) { if (!out) return E_POINTER; *out = handler; ++handler->refs; return S_OK; }
static ULONG WINAPI handler_addref(struct handler *handler) { return ++handler->refs; }
static ULONG WINAPI handler_release(struct handler *handler) { return --handler->refs; }
static HRESULT WINAPI handler_invoke(struct handler *handler, IInspectable *sender, IInspectable *args) { if (!sender) return E_POINTER; ++handler->calls; return S_OK; }
static const struct handler_vtbl handler_vtbl = {handler_query, handler_addref, handler_release, handler_invoke};

static HRESULT activate(const WCHAR *name, IInspectable **out)
{
    HSTRING string;
    HRESULT hr = WindowsCreateString(name, lstrlenW(name), &string);
    if (FAILED(hr)) return hr;
    hr = RoActivateInstance(string, out);
    WindowsDeleteString(string);
    return hr;
}

int main(void)
{
    IInspectable *instance = NULL, *children = NULL, *again = NULL, *button = NULL, *animation = NULL;
    IInspectable *frame_object = NULL, *frames_object = NULL, *ease_object = NULL;
    IDoubleAnimationUsingKeyFrames *animation_iface = NULL;
    IDoubleKeyFrameVector *frames = NULL;
    IDoubleKeyFrame *frame = NULL;
    IEasingFunctionBase *ease = NULL;
    __x_ABI_CWine_CXaml_CXamlKeyTime time = {3670000}, actual;
    DOUBLE number;
    IStoryboard *storyboard = NULL;
    ITimeline *timeline = NULL;
    struct handler handler = {&handler_vtbl, 1, 0}, other = {&handler_vtbl, 1, 0};
    EventRegistrationToken token, other_token;
    ITimelineVector *vector = NULL;
    UINT32 size;
    RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(activate(L"Windows.UI.Xaml.Media.Animation.Storyboard", &instance))) return 1;
    if (FAILED(IInspectable_QueryInterface(instance, &IID_IStoryboard, (void **)&storyboard))) return 2;
    if (FAILED(IInspectable_QueryInterface(instance, &IID_ITimeline, (void **)&timeline)) ||
        FAILED(ITimeline_AddCompleted(timeline, (IInspectable *)&handler, &token)) ||
        FAILED(ITimeline_AddCompleted(timeline, (IInspectable *)&other, &other_token)) ||
        FAILED(IStoryboard_Begin(storyboard)) || handler.calls != 1 || other.calls != 1 ||
        FAILED(ITimeline_RemoveCompleted(timeline, token)) || handler.refs != 1 ||
        FAILED(IStoryboard_Begin(storyboard)) || handler.calls != 1 || other.calls != 2 ||
        FAILED(ITimeline_RemoveCompleted(timeline, other_token)) || other.refs != 1) return 11;
    if (FAILED(IStoryboard_get_Children(storyboard, &children)) ||
        FAILED(IStoryboard_get_Children(storyboard, &again)) || children != again) return 3;
    if (FAILED(IInspectable_QueryInterface(children, &IID_ITimelineVector, (void **)&vector)) ||
        FAILED(ITimelineVector_get_Size(vector, &size)) || size) return 4;
    { HRESULT activation = activate(L"Windows.UI.Xaml.Controls.Button", &button);
      HRESULT append = SUCCEEDED(activation) ? ITimelineVector_Append(vector, button) : activation;
      if (FAILED(activation)) { puts("Button activation failed"); return 5; }
      if (append != E_INVALIDARG) { puts("Invalid child was accepted"); return 5; } }
    if (FAILED(activate(L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames", &animation)) ||
        FAILED(ITimelineVector_Append(vector, animation)) ||
        FAILED(ITimelineVector_get_Size(vector, &size)) || size != 1 ||
        IStoryboard_Begin(storyboard) != E_NOTIMPL) return 6;
    if (FAILED(activate(L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame", &frame_object)) ||
        FAILED(activate(L"Windows.UI.Xaml.Media.Animation.ExponentialEase", &ease_object))) return 7;
    if (FAILED(IInspectable_QueryInterface(animation, &IID_IDoubleAnimationUsingKeyFrames, (void **)&animation_iface)) ||
        FAILED(IDoubleAnimationUsingKeyFrames_get_KeyFrames(animation_iface, &frames_object)) ||
        FAILED(IInspectable_QueryInterface(frames_object, &IID_IDoubleKeyFrameVector, (void **)&frames)) ||
        FAILED(IDoubleKeyFrameVector_Append(frames, frame_object)) ||
        FAILED(IDoubleKeyFrameVector_get_Size(frames, &size)) || size != 1) return 8;
    if (FAILED(IInspectable_QueryInterface(frame_object, &IID_IDoubleKeyFrame, (void **)&frame)) ||
        FAILED(IDoubleKeyFrame_put_KeyTime(frame, time)) || FAILED(IDoubleKeyFrame_get_KeyTime(frame, &actual)) ||
        actual.duration != time.duration || FAILED(IDoubleKeyFrame_put_Value(frame, 0.92)) ||
        FAILED(IDoubleKeyFrame_get_Value(frame, &number)) || number != 0.92) return 9;
    if (FAILED(IInspectable_QueryInterface(ease_object, &IID_IEasingFunctionBase, (void **)&ease)) ||
        FAILED(IEasingFunctionBase_Ease(ease, 0, &number)) || number != 0 ||
        FAILED(IEasingFunctionBase_Ease(ease, 1, &number)) || number != 1) return 10;
    IEasingFunctionBase_Release(ease); IDoubleKeyFrame_Release(frame); IDoubleKeyFrameVector_Release(frames);
    IInspectable_Release(frames_object); IDoubleAnimationUsingKeyFrames_Release(animation_iface);
    IInspectable_Release(ease_object); IInspectable_Release(frame_object);
    IInspectable_Release(animation);
    IInspectable_Release(button);
    ITimelineVector_Release(vector);
    IInspectable_Release(again);
    IInspectable_Release(children);
    ITimeline_Release(timeline);
    IStoryboard_Release(storyboard);
    IInspectable_Release(instance);
    RoUninitialize();
    puts("Storyboard activation and timeline collection passed");
    return 0;
}
