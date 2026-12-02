/* WinRT boxed Color, Thickness and GridLength values. */
#include "private.h"
#include <stdlib.h>

typedef __x_ABI_CWine_CXaml_CXamlThickness XamlThickness;
typedef __x_ABI_CWine_CXaml_CXamlColor XamlColor;
typedef __x_ABI_CWine_CXaml_CXamlGridLength XamlGridLength;
enum box_kind { BOX_THICKNESS, BOX_COLOR, BOX_GRID_LENGTH, BOX_CORNER, BOX_VISIBILITY, BOX_SYMBOL, BOX_AUDIO_CATEGORY, BOX_AUDIO_DEVICE, BOX_STEREO_PACKING, BOX_STEREO_RENDER, BOX_STRETCH, BOX_DURATION, BOX_MEDIA_STATE };
struct boxed_thickness
{
    IThicknessReference reference;
    IPropertyValue property;
    LONG ref;
    XamlThickness value;
    XamlColor color;
    XamlGridLength grid_length;
    __x_ABI_CWine_CXaml_CXamlCornerRadius corner;
    INT32 visibility;
    __x_ABI_CWine_CXaml_CXamlDuration duration;
    enum box_kind kind;
};
static struct boxed_thickness *from_reference(IThicknessReference *iface)
{ return CONTAINING_RECORD(iface, struct boxed_thickness, reference); }
static HRESULT WINAPI reference_query(IThicknessReference *iface, REFIID iid, void **out)
{
    struct boxed_thickness *box = from_reference(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, box->kind == BOX_MEDIA_STATE ? &IID_IMediaStateReference : box->kind == BOX_DURATION ? &IID_IDurationReference : box->kind == BOX_STRETCH ? &IID_IStretchReference : box->kind == BOX_STEREO_RENDER ? &IID_IStereoRenderReference : box->kind == BOX_STEREO_PACKING ? &IID_IStereoPackingReference : box->kind == BOX_AUDIO_DEVICE ? &IID_IAudioDeviceTypeReference : box->kind == BOX_AUDIO_CATEGORY ? &IID_IAudioCategoryReference : box->kind == BOX_SYMBOL ? &IID_ISymbolReference : box->kind == BOX_VISIBILITY ? &IID_IVisibilityReference : box->kind == BOX_COLOR ? &IID_IColorReference :
                         box->kind == BOX_GRID_LENGTH ? &IID_IGridLengthReference :
                         box->kind == BOX_CORNER ? &IID_ICornerRadiusReference : &IID_IThicknessReference)) *out = &box->reference;
    else if (IsEqualGUID(iid, &IID_IPropertyValue)) *out = &box->property;
    else return E_NOINTERFACE;
    InterlockedIncrement(&box->ref);
    return S_OK;
}
static ULONG WINAPI reference_addref(IThicknessReference *iface) { return InterlockedIncrement(&from_reference(iface)->ref); }
static ULONG WINAPI reference_release(IThicknessReference *iface)
{
    struct boxed_thickness *box = from_reference(iface);
    ULONG ref = InterlockedDecrement(&box->ref);
    if (!ref) free(box);
    return ref;
}
static HRESULT WINAPI reference_iids(IThicknessReference *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    *count = 0; *iids = NULL;
    if (!(*iids = CoTaskMemAlloc(2 * sizeof(**iids)))) return E_OUTOFMEMORY;
    (*iids)[0] = from_reference(iface)->kind == BOX_MEDIA_STATE ? IID_IMediaStateReference : from_reference(iface)->kind == BOX_DURATION ? IID_IDurationReference : from_reference(iface)->kind == BOX_STRETCH ? IID_IStretchReference : from_reference(iface)->kind == BOX_STEREO_RENDER ? IID_IStereoRenderReference : from_reference(iface)->kind == BOX_STEREO_PACKING ? IID_IStereoPackingReference : from_reference(iface)->kind == BOX_AUDIO_DEVICE ? IID_IAudioDeviceTypeReference : from_reference(iface)->kind == BOX_AUDIO_CATEGORY ? IID_IAudioCategoryReference : from_reference(iface)->kind == BOX_SYMBOL ? IID_ISymbolReference : from_reference(iface)->kind == BOX_VISIBILITY ? IID_IVisibilityReference :
                 from_reference(iface)->kind == BOX_COLOR ? IID_IColorReference :
                 from_reference(iface)->kind == BOX_GRID_LENGTH ? IID_IGridLengthReference :
                 from_reference(iface)->kind == BOX_CORNER ? IID_ICornerRadiusReference : IID_IThicknessReference;
    (*iids)[1] = IID_IPropertyValue; *count = 2;
    return S_OK;
}
static HRESULT WINAPI reference_name(IThicknessReference *iface, HSTRING *out)
{
    const WCHAR *name = from_reference(iface)->kind == BOX_MEDIA_STATE ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.MediaElementState>" :
            from_reference(iface)->kind == BOX_DURATION ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Duration>" :
            from_reference(iface)->kind == BOX_STRETCH ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.Stretch>" :
            from_reference(iface)->kind == BOX_STEREO_RENDER ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.Stereo3DVideoRenderMode>" :
            from_reference(iface)->kind == BOX_STEREO_PACKING ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.Stereo3DVideoPackingMode>" :
            from_reference(iface)->kind == BOX_AUDIO_DEVICE ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.AudioDeviceType>" :
            from_reference(iface)->kind == BOX_AUDIO_CATEGORY ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Media.AudioCategory>" :
            from_reference(iface)->kind == BOX_SYMBOL ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Controls.Symbol>" :
            from_reference(iface)->kind == BOX_VISIBILITY ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Visibility>" :
            from_reference(iface)->kind == BOX_COLOR ? L"Windows.Foundation.IReference`1<Windows.UI.Color>" :
            from_reference(iface)->kind == BOX_GRID_LENGTH ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.GridLength>" :
            from_reference(iface)->kind == BOX_CORNER ? L"Windows.Foundation.IReference`1<Windows.UI.Xaml.CornerRadius>" :
            L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Thickness>";
    if (!out) return E_POINTER;
    return WindowsCreateString(name, wcslen(name), out);
}
static HRESULT WINAPI reference_trust(IThicknessReference *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI reference_value(IThicknessReference *iface, XamlThickness *out)
{ if (!out) return E_POINTER; *out = from_reference(iface)->value; return S_OK; }
static const IThicknessReferenceVtbl reference_vtbl = {reference_query, reference_addref, reference_release,
    reference_iids, reference_name, reference_trust, reference_value};

static HRESULT WINAPI color_query(IColorReference *iface, REFIID iid, void **out)
{ return reference_query((IThicknessReference *)iface, iid, out); }
static ULONG WINAPI color_addref(IColorReference *iface) { return reference_addref((IThicknessReference *)iface); }
static ULONG WINAPI color_release(IColorReference *iface) { return reference_release((IThicknessReference *)iface); }
static HRESULT WINAPI color_iids(IColorReference *iface, ULONG *count, IID **iids)
{ return reference_iids((IThicknessReference *)iface, count, iids); }
static HRESULT WINAPI color_name(IColorReference *iface, HSTRING *out) { return reference_name((IThicknessReference *)iface, out); }
static HRESULT WINAPI color_trust(IColorReference *iface, TrustLevel *out) { return reference_trust((IThicknessReference *)iface, out); }
static HRESULT WINAPI color_value(IColorReference *iface, XamlColor *out)
{ if (!out) return E_POINTER; *out = from_reference((IThicknessReference *)iface)->color; return S_OK; }
static const IColorReferenceVtbl color_vtbl = {color_query, color_addref, color_release, color_iids, color_name, color_trust, color_value};
static HRESULT WINAPI grid_query(IGridLengthReference *iface, REFIID iid, void **out)
{ return reference_query((IThicknessReference *)iface, iid, out); }
static ULONG WINAPI grid_addref(IGridLengthReference *iface) { return reference_addref((IThicknessReference *)iface); }
static ULONG WINAPI grid_release(IGridLengthReference *iface) { return reference_release((IThicknessReference *)iface); }
static HRESULT WINAPI grid_iids(IGridLengthReference *iface, ULONG *count, IID **iids)
{ return reference_iids((IThicknessReference *)iface, count, iids); }
static HRESULT WINAPI grid_name(IGridLengthReference *iface, HSTRING *out) { return reference_name((IThicknessReference *)iface, out); }
static HRESULT WINAPI grid_trust(IGridLengthReference *iface, TrustLevel *out) { return reference_trust((IThicknessReference *)iface, out); }
static HRESULT WINAPI grid_value(IGridLengthReference *iface, XamlGridLength *out)
{ if (!out) return E_POINTER; *out = from_reference((IThicknessReference *)iface)->grid_length; return S_OK; }
static const IGridLengthReferenceVtbl grid_vtbl = {grid_query, grid_addref, grid_release, grid_iids, grid_name, grid_trust, grid_value};

static HRESULT WINAPI corner_query(ICornerRadiusReference *iface, REFIID iid, void **out) { return reference_query((IThicknessReference *)iface, iid, out); }
static ULONG WINAPI corner_addref(ICornerRadiusReference *iface) { return reference_addref((IThicknessReference *)iface); }
static ULONG WINAPI corner_release(ICornerRadiusReference *iface) { return reference_release((IThicknessReference *)iface); }
static HRESULT WINAPI corner_iids(ICornerRadiusReference *iface, ULONG *count, IID **iids) { return reference_iids((IThicknessReference *)iface, count, iids); }
static HRESULT WINAPI corner_name(ICornerRadiusReference *iface, HSTRING *out) { return reference_name((IThicknessReference *)iface, out); }
static HRESULT WINAPI corner_trust(ICornerRadiusReference *iface, TrustLevel *out) { return reference_trust((IThicknessReference *)iface, out); }
static HRESULT WINAPI corner_value(ICornerRadiusReference *iface, __x_ABI_CWine_CXaml_CXamlCornerRadius *out)
{ if (!out) return E_POINTER; *out = from_reference((IThicknessReference *)iface)->corner; return S_OK; }
static const ICornerRadiusReferenceVtbl corner_vtbl = {corner_query, corner_addref, corner_release, corner_iids, corner_name, corner_trust, corner_value};

static HRESULT WINAPI visibility_query(IVisibilityReference *iface, REFIID iid, void **out) { return reference_query((IThicknessReference *)iface, iid, out); }
static ULONG WINAPI visibility_addref(IVisibilityReference *iface) { return reference_addref((IThicknessReference *)iface); }
static ULONG WINAPI visibility_release(IVisibilityReference *iface) { return reference_release((IThicknessReference *)iface); }
static HRESULT WINAPI visibility_iids(IVisibilityReference *iface, ULONG *count, IID **iids) { return reference_iids((IThicknessReference *)iface, count, iids); }
static HRESULT WINAPI visibility_name(IVisibilityReference *iface, HSTRING *out) { return reference_name((IThicknessReference *)iface, out); }
static HRESULT WINAPI visibility_trust(IVisibilityReference *iface, TrustLevel *out) { return reference_trust((IThicknessReference *)iface, out); }
static HRESULT WINAPI visibility_value(IVisibilityReference *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_reference((IThicknessReference *)iface)->visibility; return S_OK; }
static const IVisibilityReferenceVtbl visibility_vtbl = {visibility_query, visibility_addref, visibility_release, visibility_iids, visibility_name, visibility_trust, visibility_value};

static HRESULT WINAPI duration_query(IDurationReference *iface, REFIID iid, void **out) { return reference_query((IThicknessReference *)iface, iid, out); }
static ULONG WINAPI duration_addref(IDurationReference *iface) { return reference_addref((IThicknessReference *)iface); }
static ULONG WINAPI duration_release(IDurationReference *iface) { return reference_release((IThicknessReference *)iface); }
static HRESULT WINAPI duration_iids(IDurationReference *iface, ULONG *count, IID **out) { return reference_iids((IThicknessReference *)iface, count, out); }
static HRESULT WINAPI duration_name(IDurationReference *iface, HSTRING *out) { return reference_name((IThicknessReference *)iface, out); }
static HRESULT WINAPI duration_trust(IDurationReference *iface, TrustLevel *out) { return reference_trust((IThicknessReference *)iface, out); }
static HRESULT WINAPI duration_value(IDurationReference *iface, __x_ABI_CWine_CXaml_CXamlDuration *out) { if (!out) return E_POINTER; *out = from_reference((IThicknessReference *)iface)->duration; return S_OK; }
static const IDurationReferenceVtbl duration_vtbl = {duration_query, duration_addref, duration_release, duration_iids, duration_name, duration_trust, duration_value};

DEFINE_IINSPECTABLE_(property, IPropertyValue, struct boxed_thickness, from_property, property, &impl->reference)
static HRESULT WINAPI property_type(IPropertyValue *iface, PropertyType *out)
{ if (!out) return E_POINTER; *out = PropertyType_OtherType; return S_OK; }
static HRESULT WINAPI property_numeric(IPropertyValue *iface, boolean *out)
{ if (!out) return E_POINTER; *out = FALSE; return S_OK; }
#define SCALAR(name, type) static HRESULT WINAPI property_##name(IPropertyValue *iface, type *out) \
    { return out ? TYPE_E_TYPEMISMATCH : E_POINTER; }
#define ARRAY(name, type) static HRESULT WINAPI property_##name##Array(IPropertyValue *iface, UINT32 *count, type **out) \
    { if (!count || !out) return E_POINTER; *count = 0; *out = NULL; return TYPE_E_TYPEMISMATCH; }
SCALAR(UInt8, BYTE) SCALAR(Int16, INT16) SCALAR(UInt16, UINT16) SCALAR(Int32, INT32)
SCALAR(UInt32, UINT32) SCALAR(Int64, INT64) SCALAR(UInt64, UINT64) SCALAR(Single, FLOAT)
SCALAR(Double, DOUBLE) SCALAR(Char16, WCHAR) SCALAR(Boolean, boolean) SCALAR(String, HSTRING)
SCALAR(Guid, GUID) SCALAR(DateTime, DateTime) SCALAR(TimeSpan, TimeSpan)
SCALAR(Point, Point) SCALAR(Size, Size) SCALAR(Rect, Rect)
ARRAY(UInt8, BYTE) ARRAY(Int16, INT16) ARRAY(UInt16, UINT16) ARRAY(Int32, INT32)
ARRAY(UInt32, UINT32) ARRAY(Int64, INT64) ARRAY(UInt64, UINT64) ARRAY(Single, FLOAT)
ARRAY(Double, DOUBLE) ARRAY(Char16, WCHAR) ARRAY(Boolean, boolean) ARRAY(String, HSTRING)
ARRAY(Inspectable, IInspectable *) ARRAY(Guid, GUID) ARRAY(DateTime, DateTime) ARRAY(TimeSpan, TimeSpan)
ARRAY(Point, Point) ARRAY(Size, Size) ARRAY(Rect, Rect)
#undef SCALAR
#undef ARRAY
static const IPropertyValueVtbl property_vtbl = {property_QueryInterface, property_AddRef, property_Release,
    property_GetIids, property_GetRuntimeClassName, property_GetTrustLevel, property_type, property_numeric,
    property_UInt8, property_Int16, property_UInt16, property_Int32, property_UInt32, property_Int64,
    property_UInt64, property_Single, property_Double, property_Char16, property_Boolean, property_String,
    property_Guid, property_DateTime, property_TimeSpan, property_Point, property_Size, property_Rect,
    property_UInt8Array, property_Int16Array, property_UInt16Array, property_Int32Array, property_UInt32Array,
    property_Int64Array, property_UInt64Array, property_SingleArray, property_DoubleArray, property_Char16Array,
    property_BooleanArray, property_StringArray, property_InspectableArray, property_GuidArray,
    property_DateTimeArray, property_TimeSpanArray, property_PointArray, property_SizeArray, property_RectArray};

HRESULT xaml_box_thickness(XamlThickness value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    box->reference.lpVtbl = &reference_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->value = value;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_color(XamlColor value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IColorReference *)&box->reference)->lpVtbl = &color_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->color = value; box->kind = BOX_COLOR;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_grid_length(XamlGridLength value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IGridLengthReference *)&box->reference)->lpVtbl = &grid_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->grid_length = value; box->kind = BOX_GRID_LENGTH;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_corner_radius(__x_ABI_CWine_CXaml_CXamlCornerRadius value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((ICornerRadiusReference *)&box->reference)->lpVtbl = &corner_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->corner = value; box->kind = BOX_CORNER;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_visibility(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (value < 0 || value > 1) return E_INVALIDARG;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_VISIBILITY;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_symbol(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_SYMBOL;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_audio_category(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_AUDIO_CATEGORY;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_audio_device(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_AUDIO_DEVICE;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_stereo_packing(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_STEREO_PACKING;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_stereo_render(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_STEREO_RENDER;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_stretch(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_STRETCH;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}

HRESULT xaml_box_duration(__x_ABI_CWine_CXaml_CXamlDuration value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER; *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IDurationReference *)&box->reference)->lpVtbl = &duration_vtbl;
    box->property.lpVtbl = &property_vtbl; box->ref = 1; box->duration = value; box->kind = BOX_DURATION;
    *out = (IInspectable *)&box->reference; return S_OK;
}

HRESULT xaml_box_media_state(INT32 value, IInspectable **out)
{
    struct boxed_thickness *box;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(box = calloc(1, sizeof(*box)))) return E_OUTOFMEMORY;
    ((IVisibilityReference *)&box->reference)->lpVtbl = &visibility_vtbl;
    box->property.lpVtbl = &property_vtbl;
    box->ref = 1; box->visibility = value; box->kind = BOX_MEDIA_STATE;
    *out = (IInspectable *)&box->reference;
    return S_OK;
}
