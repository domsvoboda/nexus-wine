/* UIElement static dependency properties. */
#include "private.h"
#define WIDL_using_Windows_UI_Xaml
#include "windows.ui.xaml.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct factory { IActivationFactory activation; IUIElementStatics statics; };
static struct factory factory;
static HRESULT WINAPI query(IActivationFactory *iface, REFIID iid, void **out)
{ if (!out) return E_POINTER; *out=NULL; if (IsEqualGUID(iid,&IID_IUnknown) || IsEqualGUID(iid,&IID_IInspectable) || IsEqualGUID(iid,&IID_IActivationFactory)) *out=&factory.activation; else if (IsEqualGUID(iid,&IID_IUIElementStatics)) *out=&factory.statics; else return E_NOINTERFACE; return S_OK; }
static ULONG WINAPI ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI iids(IActivationFactory *iface,ULONG *count,IID **out) { if (!count || !out) return E_POINTER; *count=0; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI name(IActivationFactory *iface,HSTRING *out) { static const WCHAR n[]=L"Windows.UI.Xaml.UIElement"; if (!out) return E_POINTER; return WindowsCreateString(n,ARRAY_SIZE(n)-1,out); }
static HRESULT WINAPI trust(IActivationFactory *iface,TrustLevel *out) { if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI activate(IActivationFactory *iface,IInspectable **out) { if (out) *out=NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl activation_vtbl={query,ref,ref,iids,name,trust,activate};
static INIT_ONCE property_once=INIT_ONCE_STATIC_INIT; static IDependencyProperty *visibility_property;
static BOOL CALLBACK create_property(INIT_ONCE *once,void *param,void **context)
{ IDependencyPropertyStatics *statics=NULL; TypeName type={0}, owner={0}; HSTRING property=NULL; HRESULT hr;
  hr=WindowsCreateString(L"Visibility",10,&property);
  if (SUCCEEDED(hr)) hr=WindowsCreateString(L"Windows.UI.Xaml.Visibility",26,&type.Name);
  if (SUCCEEDED(hr)) hr=WindowsCreateString(L"Windows.UI.Xaml.UIElement",25,&owner.Name);
  if (SUCCEEDED(hr)) hr=IActivationFactory_QueryInterface(xaml_dependency_property_factory,&IID_IDependencyPropertyStatics,(void **)&statics);
  if (SUCCEEDED(hr)) hr=IDependencyPropertyStatics_Register(statics,property,type,owner,NULL,&visibility_property);
  if (statics) IDependencyPropertyStatics_Release(statics); WindowsDeleteString(property); WindowsDeleteString(type.Name); WindowsDeleteString(owner.Name); return SUCCEEDED(hr); }
HRESULT xaml_visibility_property(IInspectable **out)
{ if (!out) return E_POINTER; *out=NULL; if (!InitOnceExecuteOnce(&property_once,create_property,NULL,NULL)) return E_FAIL; *out=(IInspectable *)visibility_property; IInspectable_AddRef(*out); return S_OK; }
DEFINE_IINSPECTABLE_(statics,IUIElementStatics,struct factory,from_statics,statics,&impl->activation)
static HRESULT WINAPI get_KeyDownEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("KeyDownEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_KeyUpEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("KeyUpEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerEnteredEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerEnteredEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerPressedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerPressedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerMovedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerMovedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerReleasedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerReleasedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerExitedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerExitedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerCaptureLostEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerCaptureLostEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerCanceledEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerCanceledEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerWheelChangedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerWheelChangedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_TappedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("TappedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_DoubleTappedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("DoubleTappedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_HoldingEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("HoldingEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_RightTappedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("RightTappedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationStartingEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationStartingEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationInertiaStartingEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationInertiaStartingEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationStartedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationStartedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationDeltaEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationDeltaEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationCompletedEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationCompletedEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_DragEnterEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("DragEnterEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_DragLeaveEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("DragLeaveEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_DragOverEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("DragOverEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_DropEvent(IUIElementStatics *iface,IInspectable **out) { TRACE("DropEvent not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_AllowDropProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("AllowDropProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_OpacityProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("OpacityProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ClipProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("ClipProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_RenderTransformProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("RenderTransformProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ProjectionProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("ProjectionProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_RenderTransformOriginProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("RenderTransformOriginProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_IsHitTestVisibleProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("IsHitTestVisibleProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_VisibilityProperty(IUIElementStatics *iface,IInspectable **out) { return xaml_visibility_property(out); }
static HRESULT WINAPI get_UseLayoutRoundingProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("UseLayoutRoundingProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_TransitionsProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("TransitionsProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_CacheModeProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("CacheModeProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_IsTapEnabledProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("IsTapEnabledProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_IsDoubleTapEnabledProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("IsDoubleTapEnabledProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_IsRightTapEnabledProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("IsRightTapEnabledProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_IsHoldingEnabledProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("IsHoldingEnabledProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_ManipulationModeProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("ManipulationModeProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI get_PointerCapturesProperty(IUIElementStatics *iface,IInspectable **out) { TRACE("PointerCapturesProperty not implemented\n"); if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static const IUIElementStaticsVtbl statics_vtbl={statics_QueryInterface,statics_AddRef,statics_Release,statics_GetIids,statics_GetRuntimeClassName,statics_GetTrustLevel,get_KeyDownEvent,get_KeyUpEvent,get_PointerEnteredEvent,get_PointerPressedEvent,get_PointerMovedEvent,get_PointerReleasedEvent,get_PointerExitedEvent,get_PointerCaptureLostEvent,get_PointerCanceledEvent,get_PointerWheelChangedEvent,get_TappedEvent,get_DoubleTappedEvent,get_HoldingEvent,get_RightTappedEvent,get_ManipulationStartingEvent,get_ManipulationInertiaStartingEvent,get_ManipulationStartedEvent,get_ManipulationDeltaEvent,get_ManipulationCompletedEvent,get_DragEnterEvent,get_DragLeaveEvent,get_DragOverEvent,get_DropEvent,get_AllowDropProperty,get_OpacityProperty,get_ClipProperty,get_RenderTransformProperty,get_ProjectionProperty,get_RenderTransformOriginProperty,get_IsHitTestVisibleProperty,get_VisibilityProperty,get_UseLayoutRoundingProperty,get_TransitionsProperty,get_CacheModeProperty,get_IsTapEnabledProperty,get_IsDoubleTapEnabledProperty,get_IsRightTapEnabledProperty,get_IsHoldingEnabledProperty,get_ManipulationModeProperty,get_PointerCapturesProperty};
static struct factory factory={{&activation_vtbl},{&statics_vtbl}};
IActivationFactory *xaml_ui_element_statics_factory=&factory.activation;
