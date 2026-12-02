/* XBF component loader. The XBF framework indexes are from XbfTools. */
#include "private.h"
#define WIDL_using_Windows_UI_ViewManagement
#include "windows.ui.viewmanagement.h"
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <wchar.h>
#include "xbf_framework.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);
struct xbf_reader
{
    const BYTE *data;
    SIZE_T size, metadata_end, node, end, sections, section_base;
    UINT32 section_count;
    HSTRING *strings;
    UINT32 string_count;
    SIZE_T types, properties, namespaces, xml_namespaces;
    UINT32 type_count, property_count, namespace_count, xml_namespace_count;
    IXamlMetadataProvider *metadata;
    IComponentConnector *connector;
    IInspectable *root;
    HSTRING base_uri;
};
static BOOL in_range(struct xbf_reader *r, SIZE_T pos, SIZE_T count)
{ return pos <= r->size && count <= r->size - pos; }
static BOOL get_u16(struct xbf_reader *r, SIZE_T pos, UINT16 *out)
{ if (!in_range(r, pos, 2)) return FALSE; *out = r->data[pos] | (r->data[pos+1] << 8); return TRUE; }
static BOOL get_u32(struct xbf_reader *r, SIZE_T pos, UINT32 *out)
{ UINT16 a, b; if (!get_u16(r, pos, &a) || !get_u16(r, pos + 2, &b)) return FALSE; *out = a | ((UINT32)b << 16); return TRUE; }
static BOOL get_offset(struct xbf_reader *r, SIZE_T header, SIZE_T *out)
{
    UINT32 lo, hi;
    if (!get_u32(r, header, &lo) || !get_u32(r, header + 4, &hi) || hi || lo > r->metadata_end - 12) return FALSE;
    *out = 12 + (SIZE_T)lo;
    return TRUE;
}
static BOOL table(struct xbf_reader *r, SIZE_T header, UINT32 width, SIZE_T *out, UINT32 *count)
{
    SIZE_T pos;
    if (!get_offset(r, header, &pos) || pos > r->metadata_end || r->metadata_end - pos < 4 ||
        !get_u32(r, pos, count) || *count > (r->metadata_end - pos - 4) / width) return FALSE;
    *out = pos + 4; return TRUE;
}
static HRESULT read_tables(struct xbf_reader *r)
{
    SIZE_T pos;
    UINT32 length, i, metadata_size, sections, start, end;
    HRESULT hr;
    if (r->size < 84 || memcmp(r->data, "XBF\0", 4) || !get_u32(r, 4, &metadata_size) ||
        metadata_size > r->size - 12) return E_INVALIDARG;
    r->metadata_end = 12 + (SIZE_T)metadata_size;
    if (!get_u32(r, 12, &i) || i != 2 || !get_offset(r, 20, &pos) ||
        !get_u32(r, pos, &r->string_count) || r->string_count > 65535) return E_FAIL;
    pos += 4;
    if (!(r->strings = calloc(r->string_count ? r->string_count : 1, sizeof(*r->strings)))) return E_OUTOFMEMORY;
    for (i = 0; i < r->string_count; ++i)
    {
        if (pos > r->metadata_end || r->metadata_end - pos < 4 || !get_u32(r, pos, &length)) return E_FAIL;
        pos += 4;
        if (length > (r->metadata_end - pos) / 2 || (SIZE_T)length * 2 + 2 > r->metadata_end - pos) return E_FAIL;
        if (r->data[pos + (SIZE_T)length * 2] || r->data[pos + (SIZE_T)length * 2 + 1]) return E_FAIL;
        if (FAILED(hr = WindowsCreateString((const WCHAR *)(r->data + pos), length, &r->strings[i]))) return hr;
        pos += (SIZE_T)length * 2 + 2;
    }
    if (!table(r, 36, 8, &r->namespaces, &r->namespace_count) ||
        !table(r, 44, 12, &r->types, &r->type_count) ||
        !table(r, 52, 12, &r->properties, &r->property_count) ||
        !table(r, 60, 4, &r->xml_namespaces, &r->xml_namespace_count)) return E_FAIL;
    pos = r->metadata_end;
    if (!get_u32(r, pos, &sections) || !sections || sections > 4096 ||
        r->size - pos < 4 || sections > (r->size - pos - 4) / 8 ||
        !get_u32(r, pos + 4, &start) || !get_u32(r, pos + 8, &end)) return E_FAIL;
    r->sections = pos + 4; r->section_count = sections;
    pos += 4 + (SIZE_T)sections * 8;
    r->section_base = pos;
    if (start > end || end > r->size - pos) return E_FAIL;
    r->node = pos + start; r->end = pos + end;
    return S_OK;
}
static BOOL get_varint(struct xbf_reader *r, UINT32 *out)
{
    UINT32 value = 0, shift;
    BYTE b;
    for (shift = 0; shift < 35; shift += 7)
    {
        if (r->node >= r->end) return FALSE;
        b = r->data[r->node++];
        if (shift == 28 && (b & 0xf0)) return FALSE;
        value |= (UINT32)(b & 0x7f) << shift;
        if (!(b & 0x80)) { *out = value; return TRUE; }
    }
    return FALSE;
}
static BOOL section_bounds(struct xbf_reader *r, UINT32 section, SIZE_T *start, SIZE_T *end)
{
    UINT32 a, b;
    if (section >= r->section_count || !get_u32(r, r->sections + (SIZE_T)section * 8, &a) ||
        !get_u32(r, r->sections + (SIZE_T)section * 8 + 4, &b) || a > b || b > r->size - r->section_base) return FALSE;
    *start = r->section_base + a; *end = r->section_base + b; return TRUE;
}
static void free_tables(struct xbf_reader *r)
{
    UINT32 i;
    if (r->strings) { for (i = 0; i < r->string_count; ++i) WindowsDeleteString(r->strings[i]); free(r->strings); }
    if (r->metadata) IXamlMetadataProvider_Release(r->metadata);
    if (r->connector) IComponentConnector_Release(r->connector);
}
static HRESULT type_name(struct xbf_reader *r, UINT16 id, HSTRING *out)
{
    static const WCHAR *const presentation_namespaces[] = {
        L"Windows.UI.Xaml", L"Windows.UI.Xaml.Controls", L"Windows.UI.Xaml.Controls.Primitives",
        L"Windows.UI.Xaml.Media", L"Windows.UI.Xaml.Media.Animation", L"Windows.UI.Xaml.Shapes",
        L"Windows.UI.Xaml.Data", L"Windows.UI.Xaml.Documents", L"Windows.UI.Xaml.Input"
    };
    UINT32 flags, ns, name, ns_name, ns_len, name_len;
    const WCHAR *namespace_text, *name_text;
    WCHAR *full;
    HRESULT hr;
    *out = NULL;
    if (id & 0x8000)
    {
        id &= 0x7fff;
        if (id >= ARRAY_SIZE(xbf_known_types) || !xbf_known_types[id]) return E_NOTIMPL;
        return WindowsCreateString(xbf_known_types[id], wcslen(xbf_known_types[id]), out);
    }
    if (id >= r->type_count || !get_u32(r, r->types + (SIZE_T)id * 12, &flags) ||
        !get_u32(r, r->types + (SIZE_T)id * 12 + 4, &ns) ||
        !get_u32(r, r->types + (SIZE_T)id * 12 + 8, &name) || name >= r->string_count) return E_FAIL;
    if (flags & 2)
    {
        if (ns >= r->xml_namespace_count || !get_u32(r, r->xml_namespaces + (SIZE_T)ns * 4, &ns_name)) return E_FAIL;
    }
    else
    {
        if (ns >= r->namespace_count || !get_u32(r, r->namespaces + (SIZE_T)ns * 8 + 4, &ns_name)) return E_FAIL;
    }
    if (ns_name >= r->string_count) return E_FAIL;
    namespace_text = WindowsGetStringRawBuffer(r->strings[ns_name], &ns_len);
    name_text = WindowsGetStringRawBuffer(r->strings[name], &name_len);
    /* Older XBF files may encode Pivot using the base XAML namespace. */
    if (!(flags & 2) && !wcscmp(namespace_text, L"Windows.UI.Xaml"))
    {
        if (!wcscmp(name_text, L"Pivot")) return WindowsCreateString(L"Windows.UI.Xaml.Controls.Pivot", 30, out);
        if (!wcscmp(name_text, L"PivotItem")) return WindowsCreateString(L"Windows.UI.Xaml.Controls.PivotItem", 34, out);
    }
    if (ns_len >= 6 && !wcsncmp(namespace_text, L"using:", 6)) { namespace_text += 6; ns_len -= 6; }
    else if (flags & 2)
    {
        UINT32 i;
        if (wcscmp(namespace_text, L"http://schemas.microsoft.com/client/2007") &&
            wcscmp(namespace_text, L"http://schemas.microsoft.com/winfx/2006/xaml/presentation")) return E_NOTIMPL;
        /* Pivot is a framework control whose type can be used as a template
         * target even when its activation factory is unavailable. */
        if (!wcscmp(name_text, L"Pivot"))
            return WindowsCreateString(L"Windows.UI.Xaml.Controls.Pivot", 30, out);
        if (!wcscmp(name_text, L"RevealBrush"))
        {
            static const WCHAR full_name[] = L"Windows.UI.Xaml.Media.RevealBrush";
            return WindowsCreateString(full_name, ARRAY_SIZE(full_name) - 1, out);
        }
        if (!wcscmp(name_text, L"PivotHeaderItem"))
        {
            static const WCHAR full_name[] = L"Windows.UI.Xaml.Controls.Primitives.PivotHeaderItem";
            return WindowsCreateString(full_name, ARRAY_SIZE(full_name) - 1, out);
        }
        for (i = 0; i < ARRAY_SIZE(presentation_namespaces); ++i)
        {
            IActivationFactory *factory = NULL;
            IXamlType *type = NULL;
            HSTRING candidate = NULL;
            SIZE_T len = wcslen(presentation_namespaces[i]);
            if (!(full = malloc((len + name_len + 2) * sizeof(*full)))) return E_OUTOFMEMORY;
            memcpy(full, presentation_namespaces[i], len * sizeof(*full)); full[len] = '.';
            memcpy(full + len + 1, name_text, name_len * sizeof(*full)); full[len + name_len + 1] = 0;
            hr = WindowsCreateString(full, len + name_len + 1, &candidate);
            free(full);
            if (FAILED(hr)) return hr;
            if (r->metadata) IXamlMetadataProvider_GetXamlTypeByFullName(r->metadata, candidate, &type);
            if (!type) RoGetActivationFactory(candidate, &IID_IActivationFactory, (void **)&factory);
            if (!type && !factory)
            {
                UINT32 known;
                for (known = 0; known < ARRAY_SIZE(xbf_known_types); ++known)
                    if (xbf_known_types[known] && !wcscmp(xbf_known_types[known], WindowsGetStringRawBuffer(candidate, NULL))) break;
                if (known < ARRAY_SIZE(xbf_known_types)) { *out = candidate; return S_OK; }
            }
            if (type || factory)
            {
                if (type) IXamlType_Release(type);
                if (factory) IActivationFactory_Release(factory);
                *out = candidate;
                return S_OK;
            }
            WindowsDeleteString(candidate);
        }
        return E_NOTIMPL;
    }
    if (ns_len > 32767 || name_len > 32767 || !(full = malloc(((SIZE_T)ns_len + name_len + 2) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    memcpy(full, namespace_text, ns_len * sizeof(WCHAR)); full[ns_len] = '.';
    memcpy(full + ns_len + 1, name_text, name_len * sizeof(WCHAR)); full[ns_len + name_len + 1] = 0;
    hr = WindowsCreateString(full, ns_len + name_len + 1, out); free(full); return hr;
}
HRESULT xaml_xbf_type_name(const BYTE *data, UINT32 size, UINT16 id, HSTRING *out)
{
    struct xbf_reader reader = {0};
    HRESULT hr;
    if (!data || !out) return E_INVALIDARG;
    *out = NULL;
    reader.data = data; reader.size = size;
    if (SUCCEEDED(hr = read_tables(&reader))) hr = type_name(&reader, id, out);
    free_tables(&reader);
    return hr;
}
static HRESULT property_name(struct xbf_reader *r, UINT16 id, HSTRING *owner, HSTRING *name)
{
    UINT32 type, index;
    HRESULT hr;
    *owner = *name = NULL;
    if (id & 0x8000)
    {
        const struct xbf_known_property *property;
        id &= 0x7fff;
        if (id >= ARRAY_SIZE(xbf_known_properties) || !(property = &xbf_known_properties[id])->owner) return E_NOTIMPL;
        if (FAILED(hr = WindowsCreateString(property->owner, wcslen(property->owner), owner))) return hr;
        hr = WindowsCreateString(property->name, wcslen(property->name), name);
    }
    else
    {
        if (id >= r->property_count || !get_u32(r, r->properties + (SIZE_T)id * 12 + 4, &type) || type > 0xffff ||
            !get_u32(r, r->properties + (SIZE_T)id * 12 + 8, &index) || index >= r->string_count) return E_FAIL;
        if (FAILED(hr = type_name(r, type, owner))) return hr;
        hr = WindowsDuplicateString(r->strings[index], name);
    }
    if (FAILED(hr)) { WindowsDeleteString(*owner); *owner = NULL; }
    return hr;
}
static HRESULT get_property_value(struct xbf_reader *r, IInspectable **out)
{
    IPropertyValueStatics *statics;
    HSTRING class_name;
    UINT16 index;
    UINT32 value;
    HSTRING inline_string = NULL;
    BYTE kind;
    float f;
    HRESULT hr;
    *out = NULL;
    if (r->node >= r->end) return E_FAIL;
    kind = r->data[r->node++];
    if (FAILED(hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &class_name))) return hr;
    hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&statics);
    WindowsDeleteString(class_name);
    if (FAILED(hr)) return hr;
    switch (kind)
    {
        case 1: case 2: hr = IPropertyValueStatics_CreateBoolean(statics, kind == 2, out); break;
        case 3:
            if (r->end - r->node < 4 || !get_u32(r, r->node, &value)) { hr = E_FAIL; break; }
            r->node += 4; memcpy(&f, &value, sizeof(f)); hr = IPropertyValueStatics_CreateSingle(statics, f, out); break;
        case 4:
            if (r->end - r->node < 4 || !get_u32(r, r->node, &value)) { hr = E_FAIL; break; }
            r->node += 4; hr = IPropertyValueStatics_CreateInt32(statics, value, out); break;
        case 5:
            if (r->end - r->node < 2 || !get_u16(r, r->node, &index) || index >= r->string_count) { hr = E_FAIL; break; }
            r->node += 2; hr = IPropertyValueStatics_CreateString(statics, r->strings[index], out); break;
        case 6:
        {
            __x_ABI_CWine_CXaml_CXamlThickness thickness;
            float sides[4];
            unsigned int i;
            if (r->end - r->node < 16) { hr = E_FAIL; break; }
            for (i = 0; i < ARRAY_SIZE(sides); ++i)
            {
                get_u32(r, r->node + i * 4, &value);
                memcpy(&sides[i], &value, sizeof(float));
            }
            r->node += 16;
            thickness.left = sides[0]; thickness.top = sides[1];
            thickness.right = sides[2]; thickness.bottom = sides[3];
            hr = xaml_box_thickness(thickness, out);
            break;
        }
        case 7:
        {
            __x_ABI_CWine_CXaml_CXamlGridLength length;
            UINT32 unit;
            if (r->end - r->node < 8 || !get_u32(r, r->node, &unit) ||
                !get_u32(r, r->node + 4, &value)) { hr = E_FAIL; break; }
            r->node += 8;
            memcpy(&f, &value, sizeof(f));
            if (unit > 2 || !isfinite(f) || f < 0) { hr = E_INVALIDARG; break; }
            length.value = f; length.unit = unit;
            hr = xaml_box_grid_length(length, out);
            break;
        }
        case 8:
        {
            __x_ABI_CWine_CXaml_CXamlColor color;
            if (r->end - r->node < 4) { hr = E_FAIL; break; }
            color.b = r->data[r->node++]; color.g = r->data[r->node++];
            color.r = r->data[r->node++]; color.a = r->data[r->node++];
            hr = xaml_box_color(color, out);
            break;
        }
        case 9:
            if (r->end - r->node < 4 || !get_u32(r, r->node, &value) || value > (r->end - r->node - 4) / 2) { hr = E_FAIL; break; }
            r->node += 4;
            hr = WindowsCreateString((const WCHAR *)(r->data + r->node), value, &inline_string);
            r->node += (SIZE_T)value * 2;
            if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, inline_string, out);
            WindowsDeleteString(inline_string);
            break;
        case 10: hr = IPropertyValueStatics_CreateString(statics, NULL, out); break;
        case 11:
            if (r->end - r->node < 6 || !get_u32(r, r->node + 2, &value)) { hr = E_FAIL; break; }
            r->node += 6; hr = IPropertyValueStatics_CreateInt32(statics, value, out); break;
        default: TRACE("XBF value kind %#x not yet supported\n", kind); hr = E_NOTIMPL;
    }
    IPropertyValueStatics_Release(statics); return hr;
}
static HRESULT set_named_property(struct xbf_reader *r, HSTRING property_owner, HSTRING property_name_value,
                                  IInspectable *target, IInspectable *value)
{
    IXamlType *type = NULL;
    IXamlType *value_type = NULL;
    IXamlMember *member = NULL;
    IPropertyValue *boxed = NULL;
    IPropertyValueStatics *statics = NULL;
    IInspectable *converted = NULL;
    HSTRING owner = NULL, name = NULL;
    HSTRING value_type_name = NULL, property_value_name = NULL, literal_string = NULL;
    PropertyType boxed_type = PropertyType_Empty;
    float single;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(property_owner, &owner))) return hr;
    if (FAILED(hr = WindowsDuplicateString(property_name_value, &name))) { WindowsDeleteString(owner); return hr; }
    TRACE("XBF property %s.%s\n", debugstr_hstring(owner), debugstr_hstring(name));
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Data.TemplateBinding") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Property"))
    {
        IXamlTemplateBinding *binding = NULL; IPropertyValue *property = NULL; HSTRING path = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IXamlTemplateBinding, (void **)&binding);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &path);
        if (SUCCEEDED(hr)) hr = IXamlTemplateBinding_put_Property(binding, path);
        WindowsDeleteString(path); if (property) IPropertyValue_Release(property); if (binding) IXamlTemplateBinding_Release(binding);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Padding"))
    {
        ITextBlock *block = NULL; IThicknessReference *reference = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness padding;
        hr = IInspectable_QueryInterface(target, &IID_ITextBlock, (void **)&block);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &padding);
        if (SUCCEEDED(hr)) hr = ITextBlock_put_Padding(block, padding);
        if (reference) IThicknessReference_Release(reference); if (block) ITextBlock_Release(block);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsHitTestVisible"))
    {
        IInspectable *ui = NULL; IPropertyValue *property = NULL; struct xaml_element *element; boolean enabled;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(property, &enabled);
        element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
        if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
        if (SUCCEEDED(hr)) element->hit_test_visible = !!enabled;
        if (property) IPropertyValue_Release(property); if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ScrollViewer"))
    {
        IScrollViewer *viewer = NULL; IPropertyValue *property = NULL; HSTRING text = NULL;
        PropertyType type; INT32 setting = 0; const WCHAR *literal, *member = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IScrollViewer, (void **)&viewer);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_get_Type(property, &type);
        if (SUCCEEDED(hr) && type == PropertyType_String)
        {
            hr = IPropertyValue_GetString(property, &text); literal = WindowsGetStringRawBuffer(text, NULL);
            if (SUCCEEDED(hr))
            {
                if (!wcscmp(literal, L"Disabled")) setting = 0;
                else if (!wcscmp(literal, L"Enabled")) setting = 1;
                else if (!wcscmp(literal, L"Auto")) setting = wcsstr(member, L"BarVisibility") ? 1 : 2;
                else if (!wcscmp(literal, L"Hidden") && wcsstr(member, L"BarVisibility")) setting = 2;
                else if (!wcscmp(literal, L"Visible") && wcsstr(member, L"BarVisibility")) setting = 3;
                else hr = E_INVALIDARG;
            }
        }
        else if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &setting);
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(member, L"HorizontalScrollMode")) hr = IScrollViewer_put_HorizontalScrollMode(viewer, setting);
            else if (!wcscmp(member, L"VerticalScrollMode")) hr = IScrollViewer_put_VerticalScrollMode(viewer, setting);
            else if (!wcscmp(member, L"HorizontalScrollBarVisibility")) hr = IScrollViewer_put_HorizontalScrollBarVisibility(viewer, setting);
            else if (!wcscmp(member, L"VerticalScrollBarVisibility")) hr = IScrollViewer_put_VerticalScrollBarVisibility(viewer, setting);
            else if (!wcscmp(member, L"ZoomMode")) hr = IScrollViewer_put_ZoomMode(viewer, setting);
            else hr = E_NOTIMPL;
        }
        WindowsDeleteString(text); if (property) IPropertyValue_Release(property); if (viewer) IScrollViewer_Release(viewer);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"XYFocusKeyboardNavigation"))
    {
        IInspectable *ui = NULL;
        IPropertyValue *property = NULL;
        struct xaml_element *element;
        INT32 mode;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &mode);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            if (element) element->xy_focus_keyboard_navigation = mode;
            else hr = E_NOINTERFACE;
        }
        if (property) IPropertyValue_Release(property);
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RenderTransform") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RenderTransformOrigin")))
    {
        IInspectable *ui = NULL;
        IPropertyValue *property = NULL;
        ITransform *transform = NULL;
        struct xaml_element *element;
        HSTRING point_text = NULL;
        const WCHAR *start;
        WCHAR *end;
        DOUBLE x, y;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
        if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RenderTransform"))
        {
            if (value) hr = IInspectable_QueryInterface(value, &IID_ITransform, (void **)&transform);
            if (SUCCEEDED(hr))
            { if (value) IInspectable_AddRef(value); if (element->render_transform) IInspectable_Release(element->render_transform); element->render_transform = value; }
        }
        else if (SUCCEEDED(hr))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &point_text);
            if (SUCCEEDED(hr))
            {
                start = WindowsGetStringRawBuffer(point_text, NULL); x = wcstod(start, &end);
                if (end == start || *end != ',') hr = E_INVALIDARG;
                else { start = end + 1; y = wcstod(start, &end); if (end == start || *end || !isfinite(x) || !isfinite(y)) hr = E_INVALIDARG; else { element->transform_origin_x = x; element->transform_origin_y = y; } }
            }
        }
        WindowsDeleteString(point_text);
        if (transform) ITransform_Release(transform);
        if (property) IPropertyValue_Release(property);
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ExitDisplayModeOnAccessKeyInvoked"))
    {
        IInspectable *ui = NULL;
        IPropertyValue *property = NULL;
        struct xaml_element *element;
        boolean flag;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(property, &flag);
        if (SUCCEEDED(hr)) { element = xaml_element_from_interface(ui); if (element) element->exit_access_key_display = flag; else hr = E_NOINTERFACE; }
        if (property) IPropertyValue_Release(property);
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Tag"))
    {
        IFrameworkElement *element = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&element);
        if (SUCCEEDED(hr)) { hr = IFrameworkElement_put_Tag(element, value); IFrameworkElement_Release(element); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Resources"))
    {
        IFrameworkElement *element = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&element);
        if (SUCCEEDED(hr)) { hr = IFrameworkElement_put_Resources(element, value); IFrameworkElement_Release(element); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FlowDirection"))
    {
        IFrameworkElement *element = NULL;
        IPropertyValue *property = NULL;
        INT32 direction;
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&element);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &direction);
        if (SUCCEEDED(hr)) hr = IFrameworkElement_put_FlowDirection(element, direction);
        if (property) IPropertyValue_Release(property);
        if (element) IFrameworkElement_Release(element);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Style"))
    {
        IFrameworkElement *framework = NULL;
        IXamlBinding *binding = NULL;
        IInspectable *ui = NULL;
        struct xaml_element *element;
        if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
            element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
            if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
            if (SUCCEEDED(hr))
            { if (element->style_binding) IXamlBinding_Release(element->style_binding); element->style_binding = binding; binding = NULL; }
            if (binding) IXamlBinding_Release(binding);
            if (ui) IInspectable_Release(ui);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&framework);
        if (SUCCEEDED(hr)) hr = IFrameworkElement_put_Style(framework, value);
        if (framework) IFrameworkElement_Release(framework);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if ((!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.AcrylicBrush") &&
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TintColor")) ||
        (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.XamlCompositionBrushBase") &&
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FallbackColor")))
    {
        IColorReference *reference = NULL;
        IAcrylicBrush *acrylic = NULL;
        IXamlCompositionBrushBase *composition = NULL;
        __x_ABI_CWine_CXaml_CXamlColor color;
        hr = value ? IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IColorReference_get_Value(reference, &color);
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TintColor"))
        {
            hr = IInspectable_QueryInterface(target, &IID_IAcrylicBrush, (void **)&acrylic);
            if (SUCCEEDED(hr)) hr = IAcrylicBrush_put_TintColor(acrylic, color);
        }
        else if (SUCCEEDED(hr))
        {
            hr = IInspectable_QueryInterface(target, &IID_IXamlCompositionBrushBase, (void **)&composition);
            if (SUCCEEDED(hr)) hr = IXamlCompositionBrushBase_put_FallbackColor(composition, color);
        }
        if (composition) IXamlCompositionBrushBase_Release(composition);
        if (acrylic) IAcrylicBrush_Release(acrylic);
        if (reference) IColorReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.AcrylicBrush") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TintOpacity") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BackgroundSource")))
    {
        IAcrylicBrush *acrylic = NULL;
        IPropertyValue *boxed = NULL;
        HSTRING source = NULL;
        FLOAT single;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IAcrylicBrush, (void **)&acrylic);
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TintOpacity"))
        {
            hr = IPropertyValue_GetSingle(boxed, &single);
            if (SUCCEEDED(hr)) hr = IAcrylicBrush_put_TintOpacity(acrylic, single);
        }
        else if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetString(boxed, &source);
            if (SUCCEEDED(hr))
            {
                const WCHAR *text = WindowsGetStringRawBuffer(source, NULL);
                if (!wcscmp(text, L"HostBackdrop")) hr = IAcrylicBrush_put_BackgroundSource(acrylic, 0);
                else if (!wcscmp(text, L"Backdrop")) hr = IAcrylicBrush_put_BackgroundSource(acrylic, 1);
                else hr = E_INVALIDARG;
            }
        }
        WindowsDeleteString(source);
        if (acrylic) IAcrylicBrush_Release(acrylic);
        if (boxed) IPropertyValue_Release(boxed);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"UseLayoutRounding"))
    {
        IPropertyValue *boxed = NULL; IInspectable *ui = NULL; struct xaml_element *element; boolean enabled;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(boxed, &enabled);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) { element = xaml_element_from_interface(ui); if (element) { element->use_layout_rounding = !!enabled; xaml_element_invalidate(element); } else hr = E_NOINTERFACE; }
        if (ui) IInspectable_Release(ui); if (boxed) IPropertyValue_Release(boxed);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"AccessKey"))
    {
        IPropertyValue *boxed = NULL;
        IInspectable *ui = NULL;
        struct xaml_element *element;
        HSTRING key = NULL;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(boxed, &key);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            hr = element ? xaml_element_set_access_key(element, key) : E_NOINTERFACE;
        }
        if (ui) IInspectable_Release(ui);
        if (boxed) IPropertyValue_Release(boxed);
        WindowsDeleteString(key); WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.ScaleTransform"))
    {
        IScaleTransform *scale = NULL;
        IPropertyValue *property = NULL;
        DOUBLE number;
        FLOAT single;
        hr = IInspectable_QueryInterface(target, &IID_IScaleTransform, (void **)&scale);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &number);
        if (FAILED(hr) && property && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) number = single;
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"CenterX")) hr = IScaleTransform_put_CenterX(scale, number);
            else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"CenterY")) hr = IScaleTransform_put_CenterY(scale, number);
            else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ScaleX")) hr = IScaleTransform_put_ScaleX(scale, number);
            else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ScaleY")) hr = IScaleTransform_put_ScaleY(scale, number);
            else hr = E_NOTIMPL;
        }
        if (property) IPropertyValue_Release(property);
        if (scale) IScaleTransform_Release(scale);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if ((!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Shapes.Shape") &&
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"StrokeThickness")) ||
        (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Shapes.Rectangle") &&
         (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RadiusX") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RadiusY"))))
    {
        IPropertyValue *property = NULL;
        IShape *shape = NULL;
        IRectangle *rect = NULL;
        DOUBLE number;
        FLOAT single;
        PropertyType type;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_get_Type(property, &type);
        if (SUCCEEDED(hr) && type == PropertyType_Single)
        { hr = IPropertyValue_GetSingle(property, &single); if (SUCCEEDED(hr)) number = single; }
        else if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &number);
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"StrokeThickness"))
        {
            hr = IInspectable_QueryInterface(target, &IID_IShape, (void **)&shape);
            if (SUCCEEDED(hr)) hr = IShape_put_StrokeThickness(shape, number);
        }
        else if (SUCCEEDED(hr))
        {
            hr = IInspectable_QueryInterface(target, &IID_IRectangle, (void **)&rect);
            if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RadiusX") ?
                    IRectangle_put_RadiusX(rect, number) : IRectangle_put_RadiusY(rect, number);
        }
        if (shape) IShape_Release(shape);
        if (rect) IRectangle_Release(rect);
        if (property) IPropertyValue_Release(property);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.StackPanel") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Orientation"))
    {
        IStackPanel *stack = NULL;
        IPropertyValue *boxed = NULL;
        INT32 orientation;
        hr = IInspectable_QueryInterface(target, &IID_IStackPanel, (void **)&stack);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &orientation);
        if (SUCCEEDED(hr)) hr = IStackPanel_put_Orientation(stack, orientation);
        if (boxed) IPropertyValue_Release(boxed);
        if (stack) IStackPanel_Release(stack);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Shapes.Shape") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Fill") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Stroke")))
    {
        IShape *shape = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IShape, (void **)&shape);
        if (SUCCEEDED(hr))
        {
            hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Fill") ? IShape_put_Fill(shape, value) : IShape_put_Stroke(shape, value);
            IShape_Release(shape);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Opacity"))
    {
        IPropertyValue *property = NULL;
        DOUBLE opacity;
        FLOAT single;
        PropertyType type;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_get_Type(property, &type);
        if (SUCCEEDED(hr) && type == PropertyType_Single)
        { hr = IPropertyValue_GetSingle(property, &single); if (SUCCEEDED(hr)) opacity = single; }
        else if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &opacity);
        if (SUCCEEDED(hr)) hr = xaml_element_set_opacity(target, opacity);
        if (property) IPropertyValue_Release(property);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Brush") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Opacity"))
    {
        IBrush *brush = NULL;
        IPropertyValue *property = NULL;
        DOUBLE opacity;
        FLOAT opacity_single;
        PropertyType type;
        hr = IInspectable_QueryInterface(target, &IID_IBrush, (void **)&brush);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_get_Type(property, &type);
        if (SUCCEEDED(hr) && type == PropertyType_Single)
        { hr = IPropertyValue_GetSingle(property, &opacity_single); if (SUCCEEDED(hr)) opacity = opacity_single; }
        else if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &opacity);
        if (SUCCEEDED(hr)) hr = IBrush_put_Opacity(brush, opacity);
        if (property) IPropertyValue_Release(property);
        if (brush) IBrush_Release(brush);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Brush") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Transform") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"RelativeTransform")))
    {
        IBrush *brush = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IBrush, (void **)&brush);
        if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Transform") ?
                IBrush_put_Transform(brush, value) : IBrush_put_RelativeTransform(brush, value);
        if (brush) IBrush_Release(brush);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.LinearGradientBrush"))
    {
        ILinearGradientBrush *gradient = NULL;
        IPropertyValue *property = NULL;
        HSTRING point_text = NULL;
        __x_ABI_CWindows_CFoundation_CPoint point;
        const WCHAR *start;
        WCHAR *end;
        DOUBLE x, y;
        hr = IInspectable_QueryInterface(target, &IID_ILinearGradientBrush, (void **)&gradient);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &point_text);
        if (SUCCEEDED(hr))
        {
            start = WindowsGetStringRawBuffer(point_text, NULL);
            x = wcstod(start, &end);
            if (end == start || *end != ',') hr = E_INVALIDARG;
            else
            {
                start = end + 1; y = wcstod(start, &end);
                if (end == start || *end || !isfinite(x) || !isfinite(y) || fabs(x) > FLT_MAX || fabs(y) > FLT_MAX) hr = E_INVALIDARG;
                else
                {
                    point.X = x; point.Y = y;
                    if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"StartPoint")) hr = ILinearGradientBrush_put_StartPoint(gradient, point);
                    else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"EndPoint")) hr = ILinearGradientBrush_put_EndPoint(gradient, point);
                    else hr = E_NOTIMPL;
                }
            }
        }
        WindowsDeleteString(point_text);
        if (property) IPropertyValue_Release(property);
        if (gradient) ILinearGradientBrush_Release(gradient);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.MenuFlyoutItem"))
    {
        IMenuFlyoutItem *item = NULL;
        IMenuFlyoutItem2 *item2 = NULL;
        IPropertyValue *property = NULL;
        IInspectable *icon = NULL;
        HSTRING text = NULL;
        INT32 symbol;
        const WCHAR *member_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IMenuFlyoutItem, (void **)&item);
        if (SUCCEEDED(hr) && !wcscmp(member_name, L"Icon"))
        {
            IIconElement *existing_icon = NULL;
            if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IIconElement, (void **)&existing_icon)))
            {
                hr = IInspectable_QueryInterface(target, &IID_IMenuFlyoutItem2, (void **)&item2);
                if (SUCCEEDED(hr)) hr = IMenuFlyoutItem2_put_Icon(item2, (IInspectable *)existing_icon);
                IIconElement_Release(existing_icon);
                if (item2) IMenuFlyoutItem2_Release(item2);
                if (item) IMenuFlyoutItem_Release(item);
                WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
            }
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(property, &symbol);
                if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetString(property, &text)))
                {
                    if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Copy")) symbol = 57711;
                    else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Paste")) symbol = 57709;
                    else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Delete")) symbol = 57607;
                    else { TRACE("unsupported symbol icon %s\n", debugstr_hstring(text)); hr = E_NOTIMPL; }
                }
            }
            if (SUCCEEDED(hr)) hr = xaml_create_symbol_icon(symbol, &icon);
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IMenuFlyoutItem2, (void **)&item2);
            if (SUCCEEDED(hr)) hr = IMenuFlyoutItem2_put_Icon(item2, icon);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Command")) hr = IMenuFlyoutItem_put_Command(item, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"CommandParameter")) hr = IMenuFlyoutItem_put_CommandParameter(item, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Text"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) hr = IMenuFlyoutItem_put_Text(item, text);
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        WindowsDeleteString(text);
        if (icon) IInspectable_Release(icon);
        if (property) IPropertyValue_Release(property);
        if (item2) IMenuFlyoutItem2_Release(item2);
        if (item) IMenuFlyoutItem_Release(item);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.PivotItem") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Header"))
    {
        IPivotItem *item = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IPivotItem, (void **)&item);
        if (SUCCEEDED(hr)) { hr = IPivotItem_put_Header(item, value); IPivotItem_Release(item); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Data.RelativeSource") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Mode"))
    {
        IRelativeSource *relative = NULL;
        IPropertyValue *property = NULL;
        INT32 mode;
        hr = IInspectable_QueryInterface(target, &IID_IRelativeSource, (void **)&relative);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &mode);
        if (SUCCEEDED(hr)) hr = IRelativeSource_put_Mode(relative, mode);
        if (property) IPropertyValue_Release(property);
        if (relative) IRelativeSource_Release(relative);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Data.Binding"))
    {
        IXamlBinding *binding = NULL;
        IPropertyValue *property = NULL;
        IInspectable *path = NULL;
        HSTRING text = NULL;
        INT32 mode;
        const WCHAR *member_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IXamlBinding, (void **)&binding);
        if (SUCCEEDED(hr) && !wcscmp(member_name, L"Path"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) TRACE("XBF binding path %s\n", debugstr_hstring(text));
            if (SUCCEEDED(hr)) hr = xaml_create_property_path(text, &path);
            if (SUCCEEDED(hr)) hr = IXamlBinding_put_Path(binding, path);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Mode"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &mode);
            if (SUCCEEDED(hr)) hr = IXamlBinding_put_Mode(binding, mode);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Source")) hr = IXamlBinding_put_Source(binding, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"RelativeSource")) hr = IXamlBinding_put_RelativeSource(binding, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"ElementName"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) hr = IXamlBinding_put_ElementName(binding, text);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Converter")) hr = IXamlBinding_put_Converter(binding, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"ConverterParameter")) hr = IXamlBinding_put_ConverterParameter(binding, value);
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (path) IInspectable_Release(path);
        WindowsDeleteString(text);
        if (property) IPropertyValue_Release(property);
        if (binding) IXamlBinding_Release(binding);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Flyout"))
    {
        IFlyout *flyout = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IFlyout, (void **)&flyout);
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Content")) hr = IFlyout_put_Content(flyout, value);
        else if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FlyoutPresenterStyle")) hr = IFlyout_put_FlyoutPresenterStyle(flyout, value);
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (flyout) IFlyout_Release(flyout);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Primitives.FlyoutBase"))
    {
        if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Placement"))
        {
            IFlyoutBase *base = NULL;
            IPropertyValue *property = NULL;
            INT32 placement;
            hr = IInspectable_QueryInterface(target, &IID_IFlyoutBase, (void **)&base);
            if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &placement);
            if (SUCCEEDED(hr)) hr = IFlyoutBase_put_Placement(base, placement);
            if (property) IPropertyValue_Release(property);
            if (base) IFlyoutBase_Release(base);
        }
        else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"AttachedFlyout"))
        {
            IInspectable *ui = NULL;
            IFlyoutBase *base = NULL;
            struct xaml_element *element;
            hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
            if (SUCCEEDED(hr) && value) hr = IInspectable_QueryInterface(value, &IID_IFlyoutBase, (void **)&base);
            if (SUCCEEDED(hr))
            {
                element = xaml_element_from_interface(ui);
                if (!element) hr = E_NOINTERFACE;
                else { if (value) IInspectable_AddRef(value); if (element->attached_flyout) IInspectable_Release(element->attached_flyout); element->attached_flyout = value; }
            }
            if (base) IFlyoutBase_Release(base);
            if (ui) IInspectable_Release(ui);
        }
        else hr = E_NOTIMPL;
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.ExponentialEase") ||
        !wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.EasingFunctionBase"))
    {
        IPropertyValue *property = NULL;
        IExponentialEase *ease = NULL;
        IEasingFunctionBase *base = NULL;
        DOUBLE number;
        FLOAT single_value;
        INT32 integer;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Exponent"))
        {
            hr = IPropertyValue_GetDouble(property, &number);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single_value))) number = single_value;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IExponentialEase, (void **)&ease);
            if (SUCCEEDED(hr)) hr = IExponentialEase_put_Exponent(ease, number);
        }
        else if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"EasingMode"))
        {
            hr = IPropertyValue_GetInt32(property, &integer);
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IEasingFunctionBase, (void **)&base);
            if (SUCCEEDED(hr)) hr = IEasingFunctionBase_put_EasingMode(base, integer);
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (base) IEasingFunctionBase_Release(base);
        if (ease) IExponentialEase_Release(ease);
        if (property) IPropertyValue_Release(property);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.RevealBrush"))
    {
        IRevealBrush *reveal = NULL; IColorReference *reference = NULL; IPropertyValue *boxed = NULL;
        __x_ABI_CWine_CXaml_CXamlColor color; boolean fallback; INT32 theme;
        const WCHAR *member = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IRevealBrush, (void **)&reveal);
        if (SUCCEEDED(hr) && !wcscmp(member, L"Color"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&reference) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IColorReference_get_Value(reference, &color);
            if (SUCCEEDED(hr)) hr = IRevealBrush_put_Color(reveal, color);
        }
        else if (SUCCEEDED(hr) && (!wcscmp(member, L"AlwaysUseFallback") || !wcscmp(member, L"TargetTheme")))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
            if (SUCCEEDED(hr) && !wcscmp(member, L"AlwaysUseFallback"))
            { hr = IPropertyValue_GetBoolean(boxed, &fallback); if (SUCCEEDED(hr)) hr = IRevealBrush_put_AlwaysUseFallback(reveal, fallback); }
            else if (SUCCEEDED(hr))
            { hr = IPropertyValue_GetInt32(boxed, &theme); if (SUCCEEDED(hr)) hr = IRevealBrush_put_TargetTheme(reveal, theme); }
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (boxed) IPropertyValue_Release(boxed); if (reference) IColorReference_Release(reference); if (reveal) IRevealBrush_Release(reveal);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.FontIcon"))
    {
        IFontIcon *font = NULL; IPropertyValue *property = NULL; HSTRING text = NULL;
        DOUBLE size; FLOAT single;
        const WCHAR *member_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IFontIcon, (void **)&font);
        if (SUCCEEDED(hr) && !wcscmp(member_name, L"FontFamily")) hr = IFontIcon_put_FontFamily(font, value);
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"Glyph"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) hr = IFontIcon_put_Glyph(font, text);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"FontSize"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &size);
            if (FAILED(hr) && property && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) size = single;
            if (SUCCEEDED(hr)) hr = IFontIcon_put_FontSize(font, size);
        }
        else if (SUCCEEDED(hr) && !wcscmp(member_name, L"IsTextScaleFactorEnabled"))
        {
            boolean enabled;
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(property, &enabled);
            if (SUCCEEDED(hr)) hr = xaml_font_icon_set_text_scale(font, enabled);
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        WindowsDeleteString(text); if (property) IPropertyValue_Release(property); if (font) IFontIcon_Release(font);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.BrushTransition") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Duration"))
    {
        IBrushTransition *transition = NULL;
        IPropertyValue *property = NULL;
        HSTRING text = NULL;
        const WCHAR *start;
        WCHAR *end;
        DOUBLE number = 0, hours, minutes;
        FLOAT single;
        INT32 integer;
        hr = IInspectable_QueryInterface(target, &IID_IBrushTransition, (void **)&transition);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr))
            {
                start = WindowsGetStringRawBuffer(text, NULL); number = wcstod(start, &end);
                if (end == start) hr = E_INVALIDARG;
                else if (*end == ':')
                {
                    hours = number; start = end + 1; minutes = wcstod(start, &end);
                    if (end == start || *end != ':') hr = E_INVALIDARG;
                    else { start = end + 1; number = wcstod(start, &end); if (end == start || *end) hr = E_INVALIDARG; else number += hours * 3600 + minutes * 60; }
                }
                else if (*end) hr = E_INVALIDARG;
            }
            else if (SUCCEEDED(hr = IPropertyValue_GetDouble(property, &number))) { }
            else if (SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) number = single;
            else if (SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
            if (SUCCEEDED(hr)) hr = !isfinite(number) || number < 0 || number > 922337203685.0 ? E_INVALIDARG : IBrushTransition_put_Duration(transition, (INT64)(number * 10000000.0));
        }
        WindowsDeleteString(text); if (property) IPropertyValue_Release(property); if (transition) IBrushTransition_Release(transition);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.DoubleKeyFrame"))
    {
        IDoubleKeyFrame *frame = NULL;
        IPropertyValue *property = NULL;
        __x_ABI_CWine_CXaml_CXamlKeyTime key_time;
        HSTRING text = NULL;
        const WCHAR *start;
        WCHAR *end;
        DOUBLE number, hours, minutes;
        FLOAT single_value;
        INT32 integer;
        hr = IInspectable_QueryInterface(target, &IID_IDoubleKeyFrame, (void **)&frame);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Value"))
        {
            hr = IPropertyValue_GetDouble(property, &number);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single_value))) number = single_value;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
            if (SUCCEEDED(hr)) hr = IDoubleKeyFrame_put_Value(frame, number);
        }
        else if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"KeyTime"))
        {
            hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr))
            {
                start = WindowsGetStringRawBuffer(text, NULL);
                number = wcstod(start, &end);
                if (end == start) hr = E_INVALIDARG;
                else if (*end == ':')
                {
                    hours = number; start = end + 1; minutes = wcstod(start, &end);
                    if (end == start || *end != ':') hr = E_INVALIDARG;
                    else { start = end + 1; number = wcstod(start, &end); if (end == start || *end) hr = E_INVALIDARG; else number += hours * 3600 + minutes * 60; }
                }
                else if (*end) hr = E_INVALIDARG;
            }
            else if (SUCCEEDED(hr = IPropertyValue_GetDouble(property, &number))) { }
            else if (SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single_value))) number = single_value;
            else if (SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
            if (SUCCEEDED(hr))
            {
                if (!isfinite(number) || number < 0 || number > 922337203685.0) hr = E_INVALIDARG;
                else { key_time.duration = (INT64)(number * 10000000.0); hr = IDoubleKeyFrame_put_KeyTime(frame, key_time); }
            }
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        WindowsDeleteString(text);
        if (property) IPropertyValue_Release(property);
        if (frame) IDoubleKeyFrame_Release(frame);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.EasingDoubleKeyFrame") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"EasingFunction"))
    {
        IEasingDoubleKeyFrame *frame = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IEasingDoubleKeyFrame, (void **)&frame);
        if (SUCCEEDED(hr)) { hr = IEasingDoubleKeyFrame_put_EasingFunction(frame, value); IEasingDoubleKeyFrame_Release(frame); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.Storyboard") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TargetName") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TargetProperty")))
    {
        IPropertyValue *property = NULL;
        HSTRING text = NULL;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
        if (SUCCEEDED(hr)) hr = xaml_keyframe_animation_set_target(target,
                !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TargetProperty"), text);
        WindowsDeleteString(text);
        if (property) IPropertyValue_Release(property);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.EntranceThemeTransition"))
    {
        IEntranceThemeTransition *transition = NULL;
        IPropertyValue *property = NULL;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        DOUBLE offset;
        FLOAT single;
        boolean flag;
        hr = IInspectable_QueryInterface(target, &IID_IEntranceThemeTransition, (void **)&transition);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"IsStaggeringEnabled"))
        { hr = IPropertyValue_GetBoolean(property, &flag); if (SUCCEEDED(hr)) hr = IEntranceThemeTransition_put_IsStaggeringEnabled(transition, flag); }
        else if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetDouble(property, &offset);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) offset = single;
            if (SUCCEEDED(hr) && !wcscmp(property_name, L"FromHorizontalOffset")) hr = IEntranceThemeTransition_put_FromHorizontalOffset(transition, offset);
            else if (SUCCEEDED(hr) && !wcscmp(property_name, L"FromVerticalOffset")) hr = IEntranceThemeTransition_put_FromVerticalOffset(transition, offset);
            else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        }
        if (property) IPropertyValue_Release(property);
        if (transition) IEntranceThemeTransition_Release(transition);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Primitives.Popup"))
    {
        IPopup *popup = NULL;
        IPropertyValue *property = NULL;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        DOUBLE offset;
        FLOAT single;
        INT32 mode;
        boolean flag;
        hr = IInspectable_QueryInterface(target, &IID_IPopup, (void **)&popup);
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"Child")) hr = IPopup_put_Child(popup, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ChildTransitions")) hr = IPopup_put_ChildTransitions(popup, value);
        else if (SUCCEEDED(hr))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr) && (!wcscmp(property_name, L"HorizontalOffset") || !wcscmp(property_name, L"VerticalOffset")))
            {
                hr = IPropertyValue_GetDouble(property, &offset);
                if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) offset = single;
                if (SUCCEEDED(hr)) hr = !wcscmp(property_name, L"HorizontalOffset") ? IPopup_put_HorizontalOffset(popup, offset) : IPopup_put_VerticalOffset(popup, offset);
            }
            else if (SUCCEEDED(hr) && !wcscmp(property_name, L"LightDismissOverlayMode"))
            { hr = IPropertyValue_GetInt32(property, &mode); if (SUCCEEDED(hr)) hr = xaml_popup_set_overlay_mode(popup, mode); }
            else if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetBoolean(property, &flag);
                if (SUCCEEDED(hr) && !wcscmp(property_name, L"IsOpen")) hr = IPopup_put_IsOpen(popup, flag);
                else if (SUCCEEDED(hr) && !wcscmp(property_name, L"IsLightDismissEnabled")) hr = IPopup_put_IsLightDismissEnabled(popup, flag);
                else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
            }
        }
        if (property) IPropertyValue_Release(property);
        if (popup) IPopup_Release(popup);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Input.KeyboardAccelerator"))
    {
        IKeyboardAccelerator *accelerator = NULL;
        IPropertyValue *property = NULL;
        INT32 number;
        boolean enabled;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IKeyboardAccelerator, (void **)&accelerator);
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"ScopeOwner")) hr = IKeyboardAccelerator_put_ScopeOwner(accelerator, value);
        else if (SUCCEEDED(hr))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr) && !wcscmp(property_name, L"IsEnabled"))
            { hr = IPropertyValue_GetBoolean(property, &enabled); if (SUCCEEDED(hr)) hr = IKeyboardAccelerator_put_IsEnabled(accelerator, enabled); }
            else if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(property, &number);
                if (SUCCEEDED(hr) && !wcscmp(property_name, L"Key")) hr = IKeyboardAccelerator_put_Key(accelerator, number);
                else if (SUCCEEDED(hr) && !wcscmp(property_name, L"Modifiers")) hr = IKeyboardAccelerator_put_Modifiers(accelerator, number);
                else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
            }
        }
        if (property) IPropertyValue_Release(property);
        if (accelerator) IKeyboardAccelerator_Release(accelerator);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.GradientBrush"))
    {
        IGradientBrush *gradient = NULL;
        IPropertyValue *property = NULL;
        INT32 number;
        hr = IInspectable_QueryInterface(target, &IID_IGradientBrush, (void **)&gradient);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(property, &number);
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MappingMode")) hr = IGradientBrush_put_MappingMode(gradient, number);
            else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"SpreadMethod")) hr = IGradientBrush_put_SpreadMethod(gradient, number);
            else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ColorInterpolationMode")) hr = IGradientBrush_put_ColorInterpolationMode(gradient, number);
            else hr = E_NOTIMPL;
        }
        if (property) IPropertyValue_Release(property);
        if (gradient) IGradientBrush_Release(gradient);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.GradientStop"))
    {
        IGradientStop *stop = NULL;
        IColorReference *reference = NULL;
        IPropertyValue *property = NULL;
        __x_ABI_CWine_CXaml_CXamlColor color;
        DOUBLE offset;
        FLOAT number;
        hr = IInspectable_QueryInterface(target, &IID_IGradientStop, (void **)&stop);
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Color"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&reference) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IColorReference_get_Value(reference, &color);
            if (SUCCEEDED(hr)) hr = IGradientStop_put_Color(stop, color);
        }
        else if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Offset"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &offset);
            if (FAILED(hr) && property && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &number))) offset = number;
            if (SUCCEEDED(hr)) hr = IGradientStop_put_Offset(stop, offset);
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (property) IPropertyValue_Release(property);
        if (reference) IColorReference_Release(reference);
        if (stop) IGradientStop_Release(stop);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.SolidColorBrush") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Color"))
    {
        IColorReference *reference = NULL;
        ISolidColorBrush *brush = NULL;
        __x_ABI_CWine_CXaml_CXamlColor color;
        hr = value ? IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IColorReference_get_Value(reference, &color);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_ISolidColorBrush, (void **)&brush);
        if (SUCCEEDED(hr)) hr = ISolidColorBrush_put_Color(brush, color);
        if (brush) ISolidColorBrush_Release(brush);
        if (reference) IColorReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.ResourceDictionary") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Source"))
    {
        IResourceDictionary *dictionary = NULL;
        IUriRuntimeClassFactory *factory = NULL;
        IUriRuntimeClass *uri = NULL;
        IPropertyValue *boxed = NULL;
        HSTRING raw = NULL, classid = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IResourceDictionary, (void **)&dictionary);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IUriRuntimeClass, (void **)&uri) : E_INVALIDARG;
        if (dictionary && hr == E_NOINTERFACE)
        {
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(boxed, &raw);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                    ARRAY_SIZE(RuntimeClass_Windows_Foundation_Uri) - 1, &classid);
            if (SUCCEEDED(hr)) hr = RoGetActivationFactory(classid, &IID_IUriRuntimeClassFactory, (void **)&factory);
            if (SUCCEEDED(hr)) hr = IUriRuntimeClassFactory_CreateUri(factory, raw, &uri);
        }
        if (SUCCEEDED(hr)) hr = IResourceDictionary_put_Source(dictionary, (IInspectable *)uri);
        if (uri) IUriRuntimeClass_Release(uri);
        if (factory) IUriRuntimeClassFactory_Release(factory);
        if (boxed) IPropertyValue_Release(boxed);
        if (dictionary) IResourceDictionary_Release(dictionary);
        WindowsDeleteString(raw); WindowsDeleteString(classid);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Style") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BasedOn"))
    {
        IStyle *style = NULL, *base = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IStyle, (void **)&style);
        if (SUCCEEDED(hr) && value) hr = IInspectable_QueryInterface(value, &IID_IStyle, (void **)&base);
        if (SUCCEEDED(hr)) hr = IStyle_put_BasedOn(style, base);
        if (base) IStyle_Release(base);
        if (style) IStyle_Release(style);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Margin"))
    {
        IThicknessReference *reference = NULL;
        IFrameworkElement *element = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness margin;
        hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &margin);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&element);
        if (SUCCEEDED(hr)) hr = IFrameworkElement_put_Margin(element, margin);
        if (element) IFrameworkElement_Release(element);
        if (reference) IThicknessReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FocusVisualMargin"))
    {
        IThicknessReference *reference = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness margin;
        hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &margin);
        if (SUCCEEDED(hr))
        {
            IInspectable *ui = NULL;
            struct xaml_element *element;
            hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
            element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
            if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
            if (SUCCEEDED(hr)) { element->focus_visual_margin = margin; element->has_local_focus_visual_margin = TRUE; }
            if (ui) IInspectable_Release(ui);
        }
        if (reference) IThicknessReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontWeight"))
    {
        IControl *control = NULL;
        IPropertyValue *property = NULL;
        HSTRING text = NULL;
        __x_ABI_CWine_CXaml_CXamlFontWeight weight;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
        if (SUCCEEDED(hr)) hr = xaml_parse_font_weight(text, &weight.weight);
        if (SUCCEEDED(hr)) hr = IControl_put_FontWeight(control, weight);
        WindowsDeleteString(text);
        if (property) IPropertyValue_Release(property);
        if (control) IControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Padding") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BorderThickness")))
    {
        IThicknessReference *reference = NULL;
        IControl *control = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness padding;
        hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &padding);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Padding") ?
            IControl_put_Padding(control, padding) : IControl_put_BorderThickness(control, padding);
        if (control) IControl_Release(control);
        if (reference) IThicknessReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if ((!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ColumnDefinition") &&
         (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MaxWidth") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MinWidth"))) ||
        (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.RowDefinition") &&
         (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MaxHeight") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MinHeight"))))
    {
        IPropertyValue *property = NULL;
        IColumnDefinition *column = NULL;
        IRowDefinition *row = NULL;
        DOUBLE number;
        FLOAT single_value;
        INT32 integer;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        BOOL is_column = !wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ColumnDefinition");
        BOOL is_max = !wcsncmp(property_name, L"Max", 3);
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetDouble(property, &number);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single_value))) number = single_value;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
        }
        if (SUCCEEDED(hr) && is_column)
        {
            hr = IInspectable_QueryInterface(target, &IID_IColumnDefinition, (void **)&column);
            if (SUCCEEDED(hr)) hr = is_max ? IColumnDefinition_put_MaxWidth(column, number) : IColumnDefinition_put_MinWidth(column, number);
        }
        else if (SUCCEEDED(hr))
        {
            hr = IInspectable_QueryInterface(target, &IID_IRowDefinition, (void **)&row);
            if (SUCCEEDED(hr)) hr = is_max ? IRowDefinition_put_MaxHeight(row, number) : IRowDefinition_put_MinHeight(row, number);
        }
        if (column) IColumnDefinition_Release(column);
        if (row) IRowDefinition_Release(row);
        if (property) IPropertyValue_Release(property);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if ((!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ColumnDefinition") &&
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Width")) ||
        (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.RowDefinition") &&
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Height")))
    {
        IGridLengthReference *reference = NULL;
        IXamlBinding *binding = NULL;
        IPropertyValue *number = NULL;
        IColumnDefinition *column = NULL;
        IRowDefinition *row = NULL;
        __x_ABI_CWine_CXaml_CXamlGridLength length;
        if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            hr = xaml_definition_bind_length(target, binding);
            IXamlBinding_Release(binding); WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        hr = value ? IInspectable_QueryInterface(value, &IID_IGridLengthReference, (void **)&reference) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IGridLengthReference_get_Value(reference, &length);
        else if (value && SUCCEEDED(hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&number)))
        {
            FLOAT single;
            hr = IPropertyValue_GetDouble(number, &length.value);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(number, &single))) length.value = single;
            length.unit = 1;
        }
        if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Width"))
        {
            hr = IInspectable_QueryInterface(target, &IID_IColumnDefinition, (void **)&column);
            if (SUCCEEDED(hr)) hr = IColumnDefinition_put_Width(column, length);
        }
        else if (SUCCEEDED(hr))
        {
            hr = IInspectable_QueryInterface(target, &IID_IRowDefinition, (void **)&row);
            if (SUCCEEDED(hr)) hr = IRowDefinition_put_Height(row, length);
        }
        if (row) IRowDefinition_Release(row);
        if (column) IColumnDefinition_Release(column);
        if (number) IPropertyValue_Release(number);
        if (reference) IGridLengthReference_Release(reference);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsTabStop") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsEnabled")))
    {
        IPropertyValue *property = NULL;
        IControl *control = NULL;
        IXamlBinding *binding = NULL;
        IInspectable *ui = NULL;
        struct xaml_element *element;
        boolean flag;
        if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsEnabled") && value &&
            SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
            element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
            if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
            if (SUCCEEDED(hr))
            { if (element->enabled_binding) IXamlBinding_Release(element->enabled_binding); element->enabled_binding = binding; binding = NULL; }
            if (binding) IXamlBinding_Release(binding);
            if (ui) IInspectable_Release(ui);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(property, &flag);
        if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsTabStop") ?
                IControl_put_IsTabStop(control, flag) : IControl_put_IsEnabled(control, flag);
        if (property) IPropertyValue_Release(property);
        if (control) IControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Primitives.ButtonBase") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Command") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"CommandParameter")))
    {
        IButtonBase *button = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IButtonBase, (void **)&button);
        if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Command") ?
                IButtonBase_put_Command(button, value) : IButtonBase_put_CommandParameter(button, value);
        if (button) IButtonBase_Release(button);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Template"))
    {
        IControl *control = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = IControl_put_Template(control, value);
        if (control) IControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontFamily"))
    {
        IControl *control = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = IControl_put_FontFamily(control, value);
        if (control) IControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontSize"))
    {
        IPropertyValue *property = NULL;
        IControl *control = NULL;
        DOUBLE number;
        FLOAT single_value;
        INT32 integer;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr))
        {
            hr = IPropertyValue_GetDouble(property, &number);
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single_value))) number = single_value;
            if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetInt32(property, &integer))) number = integer;
        }
        if (SUCCEEDED(hr)) hr = IControl_put_FontSize(control, number);
        if (property) IPropertyValue_Release(property);
        if (control) IControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TabIndex"))
    {
        IPropertyValue *boxed = NULL;
        IControl *control = NULL;
        INT32 index_value;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &index_value);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = IControl_put_TabIndex(control, index_value);
        if (control) IControl_Release(control);
        if (boxed) IPropertyValue_Release(boxed);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"UseSystemFocusVisuals"))
    {
        IPropertyValue *boxed = NULL;
        IControl3 *control = NULL;
        boolean enabled;
        hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(boxed, &enabled);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(target, &IID_IControl3, (void **)&control);
        if (SUCCEEDED(hr)) hr = IControl3_put_UseSystemFocusVisuals(control, enabled);
        if (control) IControl3_Release(control);
        if (boxed) IPropertyValue_Release(boxed);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.UserControl") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Content"))
    {
        IUserControl *control;
        IContentControl *content = NULL;
        IInspectable *ui = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IUserControl, (void **)&control);
        if (SUCCEEDED(hr))
        {
            if (value) hr = IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&ui);
            if (SUCCEEDED(hr)) hr = IUserControl_put_Content(control, ui);
            TRACE("UserControl content target %p value %p ui %p result %#lx\n", target, value, ui, hr);
            if (ui) IInspectable_Release(ui);
            IUserControl_Release(control);
        }
        else if (hr == E_NOINTERFACE && SUCCEEDED(hr = IInspectable_QueryInterface(target, &IID_IContentControl, (void **)&content)))
        {
            if (value) hr = IInspectable_QueryInterface(value, &xaml_iid_ui_element, (void **)&ui);
            if (SUCCEEDED(hr)) hr = IContentControl_put_Content(content, ui);
            if (ui) IInspectable_Release(ui);
            IContentControl_Release(content);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ContentPresenter") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BorderBrush") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Background")))
    {
        IContentPresenter4 *presenter = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IContentPresenter4, (void **)&presenter);
        if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BorderBrush") ?
                IContentPresenter4_put_BorderBrush(presenter, value) : IContentPresenter4_put_Background(presenter, value);
        if (presenter) IContentPresenter4_Release(presenter);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ContentPresenter") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BackgroundTransition"))
    {
        IContentPresenter5 *presenter = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IContentPresenter5, (void **)&presenter);
        if (SUCCEEDED(hr)) hr = IContentPresenter5_put_BackgroundTransition(presenter, value);
        if (presenter) IContentPresenter5_Release(presenter);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Border"))
    {
        IBorder *border = NULL;
        IThicknessReference *reference = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness thickness;
        __x_ABI_CWine_CXaml_CXamlCornerRadius corner;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IBorder, (void **)&border);
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"Child")) hr = IBorder_put_Child(border, value);
        else if (SUCCEEDED(hr) && (!wcscmp(property_name, L"Background") || !wcscmp(property_name, L"BorderBrush")))
        {
            IColorReference *color_ref = NULL;
            IInspectable *brush = value;
            __x_ABI_CWine_CXaml_CXamlColor color;
            if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IColorReference, (void **)&color_ref)))
            {
                hr = IColorReference_get_Value(color_ref, &color);
                if (SUCCEEDED(hr)) hr = xaml_create_solid_color_brush(color, &brush);
                IColorReference_Release(color_ref);
            }
            if (SUCCEEDED(hr)) hr = !wcscmp(property_name, L"Background") ? IBorder_put_Background(border, brush) : IBorder_put_BorderBrush(border, brush);
            if (brush && brush != value) IInspectable_Release(brush);
        }
        else if (SUCCEEDED(hr) && (!wcscmp(property_name, L"Padding") || !wcscmp(property_name, L"BorderThickness") || !wcscmp(property_name, L"CornerRadius")))
        {
            ICornerRadiusReference *corner_ref = NULL;
            if (!wcscmp(property_name, L"CornerRadius") && value &&
                SUCCEEDED(IInspectable_QueryInterface(value, &IID_ICornerRadiusReference, (void **)&corner_ref)))
            {
                hr = ICornerRadiusReference_get_Value(corner_ref, &corner);
                if (SUCCEEDED(hr)) hr = IBorder_put_CornerRadius(border, corner);
                ICornerRadiusReference_Release(corner_ref);
                if (border) IBorder_Release(border);
                WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
            }
            hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&reference) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(reference, &thickness);
            if (SUCCEEDED(hr) && !wcscmp(property_name, L"Padding")) hr = IBorder_put_Padding(border, thickness);
            else if (SUCCEEDED(hr) && !wcscmp(property_name, L"BorderThickness")) hr = IBorder_put_BorderThickness(border, thickness);
            else if (SUCCEEDED(hr))
            {
                corner.top_left = thickness.left; corner.top_right = thickness.top;
                corner.bottom_right = thickness.right; corner.bottom_left = thickness.bottom;
                hr = IBorder_put_CornerRadius(border, corner);
            }
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (reference) IThicknessReference_Release(reference);
        if (border) IBorder_Release(border);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ListViewBase"))
    {
        IListViewBase *list = NULL;
        IPropertyValue *boxed = NULL;
        HSTRING text = NULL;
        boolean flag;
        INT32 mode;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IListViewBase, (void **)&list);
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"IsItemClickEnabled"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetBoolean(boxed, &flag);
            if (SUCCEEDED(hr)) hr = IListViewBase_put_IsItemClickEnabled(list, flag);
        }
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"SelectionMode"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &mode);
            if (FAILED(hr) && boxed && SUCCEEDED(hr = IPropertyValue_GetString(boxed, &text)))
            {
                if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"None")) mode = 0;
                else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Single")) mode = 1;
                else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Multiple")) mode = 2;
                else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Extended")) mode = 3;
                else hr = E_INVALIDARG;
            }
            if (SUCCEEDED(hr)) hr = IListViewBase_put_SelectionMode(list, mode);
        }
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        WindowsDeleteString(text); if (boxed) IPropertyValue_Release(boxed); if (list) IListViewBase_Release(list);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ItemsControl"))
    {
        IItemsControl *items = NULL;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IItemsControl, (void **)&items);
        if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemTemplate")) hr = IItemsControl_put_ItemTemplate(items, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemTemplateSelector")) hr = IItemsControl_put_ItemTemplateSelector(items, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemsPanel")) hr = IItemsControl_put_ItemsPanel(items, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemContainerStyle")) hr = IItemsControl_put_ItemContainerStyle(items, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemsSource")) hr = IItemsControl_put_ItemsSource(items, value);
        else if (SUCCEEDED(hr) && !wcscmp(property_name, L"ItemContainerTransitions")) hr = IItemsControl_put_ItemContainerTransitions(items, value);
        else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
        if (items) IItemsControl_Release(items);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontSize") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Text") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextAlignment") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextTrimming") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextWrapping") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"OpticalMarginAlignment") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsTextSelectionEnabled") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontWeight") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontFamily") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Foreground")))
    {
        ITextBlock *block;
        IPropertyValue *boxed;
        float single;
        DOUBLE number;
        INT32 trimming;
        HSTRING string = NULL;
        hr = IInspectable_QueryInterface(target, &IID_ITextBlock, (void **)&block);
        if (SUCCEEDED(hr))
        {
            IXamlBinding *binding = NULL;
            if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Text") && value &&
                SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
            {
                IInspectable *ui = NULL; struct xaml_element *element;
                hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
                element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
                if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
                if (SUCCEEDED(hr))
                { if (element->text_binding) IXamlBinding_Release(element->text_binding); element->text_binding = binding; binding = NULL; }
                if (binding) IXamlBinding_Release(binding); if (ui) IInspectable_Release(ui); ITextBlock_Release(block);
                WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
            }
            if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Foreground"))
            {
                hr = ITextBlock_put_Foreground(block, value);
                ITextBlock_Release(block);
                WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
            }
            if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontFamily") && value &&
                SUCCEEDED(IInspectable_QueryInterface(value, &IID_IFontFamily, (void **)&converted)))
            {
                hr = ITextBlock_put_FontFamily(block, converted);
                IInspectable_Release(converted); ITextBlock_Release(block);
                WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
            }
            hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed) : E_INVALIDARG;
            if (SUCCEEDED(hr))
            {
                if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Text"))
                { hr = IPropertyValue_GetString(boxed, &string); if (SUCCEEDED(hr)) hr = ITextBlock_put_Text(block, string); WindowsDeleteString(string); }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextAlignment"))
                { hr = IPropertyValue_GetInt32(boxed, &trimming); if (SUCCEEDED(hr)) hr = ITextBlock_put_TextAlignment(block, trimming); }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextTrimming"))
                { hr = IPropertyValue_GetInt32(boxed, &trimming); if (SUCCEEDED(hr)) hr = ITextBlock_put_TextTrimming(block, trimming); }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"TextWrapping"))
                { hr = IPropertyValue_GetInt32(boxed, &trimming); if (SUCCEEDED(hr)) hr = ITextBlock_put_TextWrapping(block, trimming); }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"IsTextSelectionEnabled"))
                { boolean enabled; hr = IPropertyValue_GetBoolean(boxed, &enabled); if (SUCCEEDED(hr)) hr = ITextBlock_put_IsTextSelectionEnabled(block, enabled); }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"OpticalMarginAlignment"))
                {
                    ITextBlock2 *block2 = NULL;
                    hr = IPropertyValue_GetInt32(boxed, &trimming);
                    if (SUCCEEDED(hr)) hr = ITextBlock_QueryInterface(block, &IID_ITextBlock2, (void **)&block2);
                    if (SUCCEEDED(hr)) hr = ITextBlock2_put_OpticalMarginAlignment(block2, trimming);
                    if (block2) ITextBlock2_Release(block2);
                }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontWeight"))
                {
                    UINT16 weight;
                    hr = IPropertyValue_GetString(boxed, &string);
                    if (SUCCEEDED(hr)) hr = xaml_parse_font_weight(string, &weight);
                    if (SUCCEEDED(hr)) hr = ITextBlock_put_FontWeight(block, weight);
                    WindowsDeleteString(string);
                }
                else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"FontFamily"))
                {
                    hr = IPropertyValue_GetString(boxed, &string);
                    if (SUCCEEDED(hr)) hr = xaml_create_xaml_font_family(string, &converted);
                    if (SUCCEEDED(hr)) hr = ITextBlock_put_FontFamily(block, converted);
                    if (converted) { IInspectable_Release(converted); converted = NULL; }
                    WindowsDeleteString(string);
                }
                else
                { hr = IPropertyValue_GetDouble(boxed, &number); if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(boxed, &single))) number = single; if (SUCCEEDED(hr)) hr = ITextBlock_put_FontSize(block, number); }
                IPropertyValue_Release(boxed);
            }
            ITextBlock_Release(block);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Automation.AutomationProperties") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"AutomationId") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Name")))
    {
        IInspectable *ui = NULL;
        IPropertyValue *property = NULL;
        struct xaml_element *element;
        HSTRING id = NULL;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (FAILED(hr))
        {
            IFlyout *flyout = NULL;
            hr = IInspectable_QueryInterface(target, &IID_IFlyout, (void **)&flyout);
            if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &id);
            if (SUCCEEDED(hr)) hr = xaml_flyout_set_automation(flyout, !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"AutomationId"), id);
            if (flyout) IFlyout_Release(flyout);
            WindowsDeleteString(id); if (property) IPropertyValue_Release(property);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &id);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            if (!element) hr = E_NOINTERFACE;
            else
            {
                HSTRING *slot = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Name") ? &element->automation_name : &element->automation_id;
                WindowsDeleteString(*slot); *slot = id; id = NULL;
            }
        }
        WindowsDeleteString(id);
        if (property) IPropertyValue_Release(property);
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Automation.AutomationProperties") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"AccessibilityView") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"LandmarkType") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HeadingLevel")))
    {
        IInspectable *ui;
        IPropertyValue *boxed;
        struct xaml_element *element;
        INT32 accessibility;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(boxed, &accessibility);
                if (SUCCEEDED(hr))
                {
                    BOOL landmark = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"LandmarkType");
                    BOOL heading = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HeadingLevel");
                    if (!element || accessibility < 0 || accessibility > (landmark ? 5 : heading ? 9 : 2)) hr = E_INVALIDARG;
                    else if (landmark) element->automation_landmark = accessibility;
                    else if (heading) element->automation_heading = accessibility;
                    else element->automation_view = accessibility;
                }
                IPropertyValue_Release(boxed);
            }
            IInspectable_Release(ui);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Image") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Source"))
    {
        IPropertyValue *boxed;
        HSTRING uri = NULL;
        hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
        if (SUCCEEDED(hr)) { hr = IPropertyValue_GetString(boxed, &uri); IPropertyValue_Release(boxed); }
        if (SUCCEEDED(hr) && r->base_uri)
        {
            const WCHAR *raw = WindowsGetStringRawBuffer(uri, NULL);
            if (!wcschr(raw, ':'))
            {
                const WCHAR *base = WindowsGetStringRawBuffer(r->base_uri, NULL), *slash;
                WCHAR *combined;
                SIZE_T prefix, length = wcslen(raw);
                HSTRING absolute = NULL;
                slash = raw[0] == '/' ? base + 10 : wcsrchr(base, '/');
                if (!slash || slash < base + 10) hr = E_INVALIDARG;
                else
                {
                    prefix = slash - base + 1;
                    if (raw[0] == '/') { ++raw; --length; }
                    if (!(combined = malloc((prefix + length + 1) * sizeof(*combined)))) hr = E_OUTOFMEMORY;
                    else
                    {
                        memcpy(combined, base, prefix * sizeof(*combined));
                        memcpy(combined + prefix, raw, (length + 1) * sizeof(*combined));
                        hr = WindowsCreateString(combined, prefix + length, &absolute);
                        free(combined);
                        if (SUCCEEDED(hr)) { WindowsDeleteString(uri); uri = absolute; }
                    }
                }
            }
        }
        if (SUCCEEDED(hr)) hr = xaml_image_set_uri(target, uri);
        WindowsDeleteString(uri); WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Panel") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Background"))
    {
        IPanel *panel;
        hr = IInspectable_QueryInterface(target, &IID_IPanel, (void **)&panel);
        if (SUCCEEDED(hr)) { hr = IPanel_put_Background(panel, value); IPanel_Release(panel); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ToolTipService") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ToolTip"))
    {
        IInspectable *ui = NULL;
        struct xaml_element *element;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            if (!element) hr = E_NOINTERFACE;
            else { if (value) IInspectable_AddRef(value); if (element->tooltip) IInspectable_Release(element->tooltip); element->tooltip = value; }
        }
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ContentControl") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Content"))
    {
        IContentControl *control = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IContentControl, (void **)&control);
        if (SUCCEEDED(hr)) hr = IContentControl_put_Content(control, value);
        if (control) IContentControl_Release(control);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Background") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Foreground")))
    {
        IControl *control;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr)) { hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Background") ? IControl_put_Background(control, value) : IControl_put_Foreground(control, value); IControl_Release(control); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HorizontalContentAlignment") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"VerticalContentAlignment")))
    {
        IControl *control;
        IPropertyValue *boxed;
        INT32 alignment;
        hr = IInspectable_QueryInterface(target, &IID_IControl, (void **)&control);
        if (SUCCEEDED(hr))
        {
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(boxed, &alignment);
                if (SUCCEEDED(hr))
                    hr = !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HorizontalContentAlignment") ?
                        IControl_put_HorizontalContentAlignment(control, alignment) : IControl_put_VerticalContentAlignment(control, alignment);
                IPropertyValue_Release(boxed);
            }
            IControl_Release(control);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Transitions"))
    {
        IInspectable *ui;
        struct xaml_element *element;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            if (!element) hr = E_NOINTERFACE;
            else { if (value) IInspectable_AddRef(value); if (element->transitions) IInspectable_Release(element->transitions); element->transitions = value; }
            IInspectable_Release(ui);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HorizontalAlignment") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"VerticalAlignment")))
    {
        IInspectable *ui;
        IPropertyValue *boxed;
        struct xaml_element *element;
        INT32 alignment;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(boxed, &alignment);
                if (SUCCEEDED(hr))
                {
                    if (!element || alignment < 0 || alignment > 3) hr = E_INVALIDARG;
                    else { if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"HorizontalAlignment")) element->horizontal_alignment = alignment; else element->vertical_alignment = alignment; xaml_element_invalidate(element); }
                }
                IPropertyValue_Release(boxed);
            }
            IInspectable_Release(ui);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Width") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Height") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MinWidth") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MinHeight") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MaxWidth") || !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MaxHeight")))
    {
        IFrameworkElement *framework = NULL;
        IPropertyValue *property = NULL;
        DOUBLE number;
        FLOAT single;
        const WCHAR *property_name = WindowsGetStringRawBuffer(name, NULL);
        IXamlBinding *binding = NULL;
        IInspectable *ui = NULL;
        struct xaml_element *element;
        if (value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
            element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
            if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
            if (SUCCEEDED(hr))
            {
                IXamlBinding **slot = !wcscmp(property_name, L"Width") ? &element->width_binding :
                        !wcscmp(property_name, L"Height") ? &element->height_binding :
                        !wcscmp(property_name, L"MinWidth") ? &element->min_width_binding :
                        !wcscmp(property_name, L"MinHeight") ? &element->min_height_binding :
                        !wcscmp(property_name, L"MaxWidth") ? &element->max_width_binding : &element->max_height_binding;
                if (*slot) IXamlBinding_Release(*slot);
                *slot = binding; binding = NULL;
            }
            if (binding) IXamlBinding_Release(binding);
            if (ui) IInspectable_Release(ui);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&framework);
        if (SUCCEEDED(hr)) hr = value ? IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property) : E_INVALIDARG;
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetDouble(property, &number);
        if (FAILED(hr) && property && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) number = single;
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(property_name, L"Width")) hr = IFrameworkElement_put_Width(framework, number);
            else if (!wcscmp(property_name, L"Height")) hr = IFrameworkElement_put_Height(framework, number);
            else if (!wcscmp(property_name, L"MinWidth")) hr = IFrameworkElement_put_MinWidth(framework, number);
            else if (!wcscmp(property_name, L"MinHeight")) hr = IFrameworkElement_put_MinHeight(framework, number);
            else if (!wcscmp(property_name, L"MaxWidth")) hr = IFrameworkElement_put_MaxWidth(framework, number);
            else hr = IFrameworkElement_put_MaxHeight(framework, number);
        }
        if (property) IPropertyValue_Release(property);
        if (framework) IFrameworkElement_Release(framework);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Visibility"))
    {
        IInspectable *ui;
        IPropertyValue *boxed;
        IXamlBinding *binding = NULL;
        struct xaml_element *element;
        INT32 visibility;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr) && value && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            element = xaml_element_from_interface(ui);
            if (!element) { IXamlBinding_Release(binding); hr = E_NOINTERFACE; }
            else { if (element->visibility_binding) IXamlBinding_Release(element->visibility_binding); element->visibility_binding = binding; }
            IInspectable_Release(ui);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(boxed, &visibility);
                if (SUCCEEDED(hr))
                {
                    if (!element || (visibility != 0 && visibility != 1)) hr = E_INVALIDARG;
                    else xaml_element_set_local_visibility(element, visibility);
                }
                IPropertyValue_Release(boxed);
            }
            IInspectable_Release(ui);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Grid") &&
        (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BorderBrush") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"BorderThickness") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"CornerRadius") ||
         !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Padding")))
    {
        IGrid2 *grid = NULL;
        IThicknessReference *thickness = NULL;
        ICornerRadiusReference *radius = NULL;
        __x_ABI_CWine_CXaml_CXamlThickness thickness_value;
        __x_ABI_CWine_CXaml_CXamlCornerRadius radius_value;
        const WCHAR *property = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IGrid2, (void **)&grid);
        if (SUCCEEDED(hr) && !wcscmp(property, L"BorderBrush")) hr = IGrid2_put_BorderBrush(grid, value);
        else if (SUCCEEDED(hr) && !wcscmp(property, L"CornerRadius"))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_ICornerRadiusReference, (void **)&radius) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = ICornerRadiusReference_get_Value(radius, &radius_value);
            if (SUCCEEDED(hr)) hr = IGrid2_put_CornerRadius(grid, radius_value);
        }
        else if (SUCCEEDED(hr))
        {
            hr = value ? IInspectable_QueryInterface(value, &IID_IThicknessReference, (void **)&thickness) : E_INVALIDARG;
            if (SUCCEEDED(hr)) hr = IThicknessReference_get_Value(thickness, &thickness_value);
            if (SUCCEEDED(hr)) hr = !wcscmp(property, L"Padding") ? IGrid2_put_Padding(grid, thickness_value) : IGrid2_put_BorderThickness(grid, thickness_value);
        }
        if (radius) ICornerRadiusReference_Release(radius);
        if (thickness) IThicknessReference_Release(thickness);
        if (grid) IGrid2_Release(grid);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Canvas") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ZIndex"))
    {
        IInspectable *ui = NULL;
        IPropertyValue *boxed = NULL;
        struct xaml_element *element;
        INT32 number;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
        if (SUCCEEDED(hr)) hr = IPropertyValue_GetInt32(boxed, &number);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            if (!element) hr = E_NOINTERFACE;
            else { element->z_index = number; xaml_element_invalidate(element); }
        }
        if (boxed) IPropertyValue_Release(boxed);
        if (ui) IInspectable_Release(ui);
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Grid"))
    {
        IInspectable *ui;
        IPropertyValue *boxed;
        struct xaml_element *element;
        const WCHAR *property = WindowsGetStringRawBuffer(name, NULL);
        INT32 number;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr))
        {
            element = xaml_element_from_interface(ui);
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
            if (SUCCEEDED(hr))
            {
                hr = IPropertyValue_GetInt32(boxed, &number);
                if (SUCCEEDED(hr) && element)
                {
                    if (!wcscmp(property, L"Row") && number >= 0) element->local_grid_row = element->grid_row = number;
                    else if (!wcscmp(property, L"Column") && number >= 0) element->local_grid_column = element->grid_column = number;
                    else if (!wcscmp(property, L"RowSpan") && number > 0) element->local_grid_row_span = element->grid_row_span = number;
                    else if (!wcscmp(property, L"ColumnSpan") && number > 0) element->local_grid_column_span = element->grid_column_span = number;
                    else hr = E_INVALIDARG;
                    if (SUCCEEDED(hr)) xaml_element_invalidate(element);
                }
                IPropertyValue_Release(boxed);
            }
            IInspectable_Release(ui);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (value)
    {
        IXamlBinding *binding = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlBinding, (void **)&binding)))
        {
            hr = xaml_element_bind_member(target, owner, name, binding);
            IXamlBinding_Release(binding);
            WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
        }
    }
    if (!r->metadata) { WindowsDeleteString(owner); WindowsDeleteString(name); return E_NOTIMPL; }
    hr = IXamlMetadataProvider_GetXamlTypeByFullName(r->metadata, owner, &type);
    if (SUCCEEDED(hr) && !type) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IXamlType_GetMember(type, name, &member);
    if (SUCCEEDED(hr) && !member) hr = E_NOTIMPL;
    if (SUCCEEDED(hr) && value && SUCCEEDED(IXamlMember_get_Type(member, &value_type)) && value_type &&
        SUCCEEDED(IXamlType_get_FullName(value_type, &value_type_name)))
    {
        TRACE("XBF metadata member type %s\n", debugstr_hstring(value_type_name));
        if (!boxed && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed)) &&
            SUCCEEDED(IPropertyValue_get_Type(boxed, &boxed_type))) TRACE("XBF boxed value type %u\n", boxed_type);
        if (boxed && boxed_type == PropertyType_Int32 &&
            !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Windows.UI.Xaml.Visibility"))
        {
            INT32 visibility;
            hr = IPropertyValue_GetInt32(boxed, &visibility);
            if (SUCCEEDED(hr)) hr = xaml_box_visibility(visibility, &converted);
        }
        else if (boxed && boxed_type == PropertyType_Int32 &&
                 !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Windows.UI.Xaml.Controls.Symbol"))
        {
            INT32 symbol;
            hr = IPropertyValue_GetInt32(boxed, &symbol);
            if (SUCCEEDED(hr)) hr = xaml_box_symbol(symbol, &converted);
        }
        else if ((!wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Double") ||
             !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"System.Double") ||
             !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Windows.Foundation.Double")) &&
            boxed &&
            SUCCEEDED(IPropertyValue_get_Type(boxed, &boxed_type)) && boxed_type == PropertyType_Single)
        {
            hr = IPropertyValue_GetSingle(boxed, &single);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                    ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &property_value_name);
            if (SUCCEEDED(hr)) hr = RoGetActivationFactory(property_value_name, &IID_IPropertyValueStatics, (void **)&statics);
            if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(statics, single, &converted);
        }
        else if (boxed && boxed_type == PropertyType_String &&
                 (!wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Boolean") ||
                  !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"System.Boolean") ||
                  !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Int32") ||
                  !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"System.Int32") ||
                  !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Double") ||
                  !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"System.Double")))
        {
            const WCHAR *literal, *type_name_value = WindowsGetStringRawBuffer(value_type_name, NULL);
            WCHAR *end;
            DOUBLE number;
            hr = IPropertyValue_GetString(boxed, &literal_string);
            literal = WindowsGetStringRawBuffer(literal_string, NULL);
            if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                    ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &property_value_name);
            if (SUCCEEDED(hr)) hr = RoGetActivationFactory(property_value_name, &IID_IPropertyValueStatics, (void **)&statics);
            if (SUCCEEDED(hr) && wcsstr(type_name_value, L"Boolean"))
            {
                if (!wcsicmp(literal, L"true")) hr = IPropertyValueStatics_CreateBoolean(statics, TRUE, &converted);
                else if (!wcsicmp(literal, L"false")) hr = IPropertyValueStatics_CreateBoolean(statics, FALSE, &converted);
                else hr = E_INVALIDARG;
            }
            else if (SUCCEEDED(hr) && wcsstr(type_name_value, L"Int32"))
            {
                LONGLONG integer = _wcstoi64(literal, &end, 10);
                if (end == literal || *end || integer < (-2147483647LL - 1) || integer > 2147483647LL) hr = E_INVALIDARG;
                else hr = IPropertyValueStatics_CreateInt32(statics, (INT32)integer, &converted);
            }
            else if (SUCCEEDED(hr))
            {
                number = wcstod(literal, &end);
                if (end == literal || *end || !isfinite(number)) hr = E_INVALIDARG;
                else hr = IPropertyValueStatics_CreateDouble(statics, number, &converted);
            }
        }
        else if (boxed && boxed_type == PropertyType_String &&
                 !wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Windows.UI.Xaml.Thickness"))
        {
            __x_ABI_CWine_CXaml_CXamlThickness thickness;
            const WCHAR *cursor;
            WCHAR *end;
            DOUBLE parts[4];
            unsigned int count = 0;
            hr = IPropertyValue_GetString(boxed, &literal_string);
            cursor = WindowsGetStringRawBuffer(literal_string, NULL);
            while (SUCCEEDED(hr) && count < ARRAY_SIZE(parts))
            {
                parts[count] = wcstod(cursor, &end);
                if (end == cursor || !isfinite(parts[count])) { hr = E_INVALIDARG; break; }
                ++count;
                while (*end == ' ') ++end;
                if (!*end) break;
                if (*end != ',') { hr = E_INVALIDARG; break; }
                cursor = end + 1;
            }
            if (SUCCEEDED(hr) && (*end || (count != 1 && count != 2 && count != 4))) hr = E_INVALIDARG;
            if (SUCCEEDED(hr))
            {
                thickness.left = parts[0]; thickness.top = parts[count == 1 ? 0 : 1];
                thickness.right = parts[count == 4 ? 2 : 0]; thickness.bottom = parts[count == 4 ? 3 : count == 2 ? 1 : 0];
                hr = xaml_box_thickness(thickness, &converted);
            }
        }
        else if (boxed && boxed_type == PropertyType_String &&
                 wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"String") &&
                 wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"System.String") &&
                 wcscmp(WindowsGetStringRawBuffer(value_type_name, NULL), L"Windows.Foundation.String") &&
                 SUCCEEDED(IPropertyValue_GetString(boxed, &literal_string)))
        {
            HRESULT conversion = IXamlType_CreateFromString(value_type, literal_string, &converted);
            TRACE("XBF string conversion to %s returned %#lx\n", debugstr_hstring(value_type_name), conversion);
            if (FAILED(conversion) && converted) { IInspectable_Release(converted); converted = NULL; }
        }
    }
    if (SUCCEEDED(hr)) hr = IXamlMember_SetValue(member, target, converted ? converted : value);
    if (converted) IInspectable_Release(converted);
    if (statics) IPropertyValueStatics_Release(statics);
    if (boxed) IPropertyValue_Release(boxed);
    if (value_type) IXamlType_Release(value_type);
    WindowsDeleteString(value_type_name); WindowsDeleteString(property_value_name); WindowsDeleteString(literal_string);
    if (member) IXamlMember_Release(member);
    if (type) IXamlType_Release(type);
    WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
}
HRESULT xaml_set_metadata_property(HSTRING owner, HSTRING name, IInspectable *target, IInspectable *value)
{
    struct xbf_reader r = {0};
    IInspectable *application = NULL;
    HRESULT hr = xaml_lifecycle_get_application(&application);
    /* Built-in properties can still be set without an Application metadata
     * provider, for example when a control is used by a standalone host. */
    if (hr == RPC_E_WRONG_THREAD) return set_named_property(&r, owner, name, target, value);
    if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&r.metadata);
    if (SUCCEEDED(hr)) hr = set_named_property(&r, owner, name, target, value);
    if (r.metadata) IXamlMetadataProvider_Release(r.metadata);
    if (application) IInspectable_Release(application);
    return hr;
}
static HRESULT set_property(struct xbf_reader *r, UINT16 index, IInspectable *target, IInspectable *value)
{
    HSTRING owner = NULL, name = NULL;
    HRESULT hr = property_name(r, index, &owner, &name);
    if (SUCCEEDED(hr)) hr = set_named_property(r, owner, name, target, value);
    WindowsDeleteString(owner); WindowsDeleteString(name);
    return hr;
}
static HRESULT get_collection(struct xbf_reader *r, UINT16 index, IInspectable *target,
                              IInspectable **value, IXamlType **collection_type)
{
    IXamlType *owner_type = NULL;
    IXamlMember *member = NULL;
    HSTRING owner = NULL, name = NULL;
    HRESULT hr;
    *value = NULL; *collection_type = NULL;
    if (FAILED(hr = property_name(r, index, &owner, &name))) return hr;
    TRACE("XBF collection %s.%s\n", debugstr_hstring(owner), debugstr_hstring(name));
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.MenuFlyout") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Items"))
    {
        IMenuFlyout *menu = NULL;
        hr = IInspectable_QueryInterface(target, &IID_IMenuFlyout, (void **)&menu);
        if (SUCCEEDED(hr)) { hr = IMenuFlyout_get_Items(menu, value); IMenuFlyout_Release(menu); }
        WindowsDeleteString(owner); WindowsDeleteString(name); return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.ItemsControl") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Items"))
    {
        hr = xaml_pivot_get_children(target, value);
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.DoubleAnimationUsingKeyFrames") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"KeyFrames"))
    {
        IDoubleAnimationUsingKeyFrames *animation;
        hr = IInspectable_QueryInterface(target, &IID_IDoubleAnimationUsingKeyFrames, (void **)&animation);
        if (SUCCEEDED(hr)) { hr = IDoubleAnimationUsingKeyFrames_get_KeyFrames(animation, value); IDoubleAnimationUsingKeyFrames_Release(animation); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.Animation.Storyboard") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Children"))
    {
        IStoryboard *storyboard;
        hr = IInspectable_QueryInterface(target, &IID_IStoryboard, (void **)&storyboard);
        if (SUCCEEDED(hr)) { hr = IStoryboard_get_Children(storyboard, value); IStoryboard_Release(storyboard); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.UIElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"KeyboardAccelerators"))
    {
        IInspectable *ui = NULL;
        hr = IInspectable_QueryInterface(target, &xaml_iid_ui_element, (void **)&ui);
        if (SUCCEEDED(hr)) { hr = xaml_element_get_keyboard_accelerators(xaml_element_from_interface(ui), value); IInspectable_Release(ui); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Media.GradientBrush") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"GradientStops"))
    {
        IGradientBrush *gradient;
        hr = IInspectable_QueryInterface(target, &IID_IGradientBrush, (void **)&gradient);
        if (SUCCEEDED(hr)) { hr = IGradientBrush_get_GradientStops(gradient, value); IGradientBrush_Release(gradient); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.VisualStateManager") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"VisualStateGroups"))
    {
        hr = xaml_visual_state_host(target, TRUE, value);
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.ResourceDictionary") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ThemeDictionaries"))
    {
        IResourceDictionary *dictionary;
        hr = IInspectable_QueryInterface(target, &IID_IResourceDictionary, (void **)&dictionary);
        if (SUCCEEDED(hr)) { hr = IResourceDictionary_get_ThemeDictionaries(dictionary, value); IResourceDictionary_Release(dictionary); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.ResourceDictionary") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"MergedDictionaries"))
    {
        IResourceDictionary *dictionary;
        hr = IInspectable_QueryInterface(target, &IID_IResourceDictionary, (void **)&dictionary);
        if (SUCCEEDED(hr)) { hr = IResourceDictionary_get_MergedDictionaries(dictionary, value); IResourceDictionary_Release(dictionary); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Resources"))
    {
        IFrameworkElement *framework;
        hr = IInspectable_QueryInterface(target, &IID_IFrameworkElement, (void **)&framework);
        if (SUCCEEDED(hr)) { hr = IFrameworkElement_get_Resources(framework, value); IFrameworkElement_Release(framework); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Grid"))
    {
        IGrid *grid;
        const WCHAR *property = WindowsGetStringRawBuffer(name, NULL);
        hr = IInspectable_QueryInterface(target, &IID_IGrid, (void **)&grid);
        if (SUCCEEDED(hr))
        {
            if (!wcscmp(property, L"ColumnDefinitions")) hr = IGrid_get_ColumnDefinitions(grid, value);
            else if (!wcscmp(property, L"RowDefinitions")) hr = IGrid_get_RowDefinitions(grid, value);
            else hr = E_NOTIMPL;
            IGrid_Release(grid);
        }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Controls.Panel") &&
        !wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Children"))
    {
        IPanel *panel;
        hr = IInspectable_QueryInterface(target, &IID_IPanel, (void **)&panel);
        if (SUCCEEDED(hr)) { hr = IPanel_get_Children(panel, value); IPanel_Release(panel); }
        WindowsDeleteString(owner); WindowsDeleteString(name);
        return hr;
    }
    if (!r->metadata) { WindowsDeleteString(owner); WindowsDeleteString(name); return E_NOTIMPL; }
    hr = IXamlMetadataProvider_GetXamlTypeByFullName(r->metadata, owner, &owner_type);
    if (SUCCEEDED(hr) && !owner_type) hr = E_NOTIMPL;
    if (SUCCEEDED(hr)) hr = IXamlType_GetMember(owner_type, name, &member);
    if (SUCCEEDED(hr) && !member) hr = E_NOTIMPL;
    TRACE("collection member %p result %#lx\n", member, hr);
    if (SUCCEEDED(hr)) hr = IXamlMember_get_Type(member, collection_type);
    TRACE("collection type %p result %#lx\n", *collection_type, hr);
    if (SUCCEEDED(hr)) hr = IXamlMember_GetValue(member, target, value);
    TRACE("collection value %p result %#lx\n", *value, hr);
    if (SUCCEEDED(hr) && (!*value || !*collection_type)) hr = E_FAIL;
    if (FAILED(hr)) { if (*value) IInspectable_Release(*value); *value = NULL; if (*collection_type) IXamlType_Release(*collection_type); *collection_type = NULL; }
    if (member) IXamlMember_Release(member);
    if (owner_type) IXamlType_Release(owner_type);
    WindowsDeleteString(owner); WindowsDeleteString(name);
    return hr;
}
static HRESULT skip_conditional_nodes(struct xbf_reader *r)
{
    UINT32 depth = 1;
    IInspectable *value = NULL;
    BYTE op;
    HRESULT hr;
    while (r->node < r->end)
    {
        op = r->data[r->node++];
        if (op == 0x26) { if (r->end - r->node < 4) return E_FAIL; r->node += 4; ++depth; }
        else if (op == 0x27) { if (!--depth) return S_OK; }
        else if (op == 0x1f || op == 0x1c || op == 0x1d) { if (r->end - r->node < 4) return E_FAIL; r->node += 4; }
        else if (op == 0x07 || op == 0x13 || op == 0x14 || op == 0x17 || op == 0x20)
        { if (r->end - r->node < 2) return E_FAIL; r->node += 2; }
        else if (op == 0x1a || op == 0x1b || op == 0x1e || op == 0x24 || op == 0x15 || op == 0x16)
        {
            if (r->end - r->node < 2) return E_FAIL;
            r->node += 2;
            if (FAILED(hr = get_property_value(r, &value))) return hr;
            if (value) IInspectable_Release(value); value = NULL;
        }
        else if (op == 0x0a || op == 0x0c || op == 0x0d || op == 0x0e || op == 0x22 || op == 0x23)
        {
            if (FAILED(hr = get_property_value(r, &value))) return hr;
            if (value) IInspectable_Release(value); value = NULL;
        }
        else if (op != 0x01 && op != 0x02 && op != 0x08 && op != 0x09 && op != 0x21)
        { TRACE("unsupported conditional XAML opcode %#x\n", op); return E_NOTIMPL; }
    }
    return E_FAIL;
}
static HRESULT lookup_scoped_resource(IInspectable **objects, unsigned int depth, IInspectable *application, IInspectable *scope,
                                      IInspectable *key, IInspectable **value);
static HRESULT read_inline_style(struct xbf_reader *r, IInspectable *object, UINT32 section,
                                 IInspectable **objects, UINT32 object_depth, IInspectable *application, IInspectable *scope)
{
    IStyle *style;
    HSTRING owner, name;
    UINT32 count, i, offset;
    UINT16 property, declaring_type;
    IInspectable *value;
    BYTE kind, encoded_kind;
    HRESULT hr;
    if (!get_varint(r, &count) || count > 1024) return E_FAIL;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IStyle, (void **)&style))) return hr;
    for (i = 0; i < count; ++i)
    {
        if (r->node >= r->end) { hr = E_FAIL; break; }
        encoded_kind = r->data[r->node++];
        kind = encoded_kind == 0x01 ? 0x11 : encoded_kind == 0x02 ? 0x12 :
               encoded_kind == 0x08 ? 0x18 : encoded_kind;
        if (kind != 0x30 && kind != 0x20 && kind != 0x11 && kind != 0x12 && kind != 0x18)
        { TRACE("unsupported inline style setter kind %#x at %#Ix\n", kind, r->node - 1); hr = E_NOTIMPL; break; }
        if (r->end - r->node < 2 || !get_u16(r, r->node, &property)) { hr = E_FAIL; break; }
        r->node += 2;
        if (kind == 0x20 || encoded_kind == 0x01 || encoded_kind == 0x02 || encoded_kind == 0x08)
        {
            if (property >= r->string_count || r->end - r->node < 2 || !get_u16(r, r->node, &declaring_type)) { hr = E_FAIL; break; }
            r->node += 2;
            owner = name = NULL;
            if (SUCCEEDED(hr = type_name(r, declaring_type, &owner))) hr = WindowsDuplicateString(r->strings[property], &name);
            if (FAILED(hr)) { WindowsDeleteString(owner); break; }
        }
        else if (FAILED(hr = property_name(r, property, &owner, &name))) break;
        TRACE("inline setter %s.%s kind %#x\n", debugstr_hstring(owner), debugstr_hstring(name), kind);
        if (kind == 0x18)
        {
            SIZE_T start, end;
            if (!get_varint(r, &offset) || !section_bounds(r, section, &start, &end) || offset >= end - start)
                hr = E_FAIL;
            else if (r->data[start + offset] != 0x14 && r->data[start + offset] != 0x17)
                hr = E_NOTIMPL;
            else hr = xaml_style_add_deferred(style, owner, name, r->data, r->size, section, start + offset, end);
            WindowsDeleteString(owner); WindowsDeleteString(name);
            if (FAILED(hr)) break;
            continue;
        }
        value = NULL;
        if (kind == 0x30 || kind == 0x20) hr = get_property_value(r, &value);
        else
        {
            struct xbf_reader ref = *r;
            SIZE_T start, end;
            HSTRING ref_owner = NULL, ref_name = NULL;
            UINT16 ref_property;
            if (!get_varint(r, &offset) || !section_bounds(r, section, &start, &end) || offset >= end - start) hr = E_FAIL;
            else
            {
                ref.node = start + offset; ref.end = end;
                if (ref.end - ref.node < 3 || ref.data[ref.node++] != (kind == 0x11 ? 0x24 : 0x1e) ||
                    !get_u16(&ref, ref.node, &ref_property)) hr = E_NOTIMPL;
                else
                {
                    ref.node += 2;
                    hr = property_name(&ref, ref_property, &ref_owner, &ref_name);
                    if (SUCCEEDED(hr) && (wcscmp(WindowsGetStringRawBuffer(ref_owner, NULL), L"Windows.UI.Xaml.Setter") ||
                            wcscmp(WindowsGetStringRawBuffer(ref_name, NULL), L"Value"))) hr = E_NOTIMPL;
                    if (SUCCEEDED(hr)) hr = get_property_value(&ref, &value);
                }
            }
            WindowsDeleteString(ref_owner); WindowsDeleteString(ref_name);
        }
        if (SUCCEEDED(hr) && kind == 0x12 && application)
        {
            IInspectable *resolved = NULL;
            hr = lookup_scoped_resource(objects, object_depth, application, scope, value, &resolved);
            if (SUCCEEDED(hr)) { IInspectable_Release(value); value = resolved; kind = 0x30; }
            else if (resolved) IInspectable_Release(resolved);
        }
        if (SUCCEEDED(hr)) hr = xaml_style_add_setter(style, owner, name, value, kind != 0x30 && kind != 0x20, kind == 0x11);
        if (value) IInspectable_Release(value);
        WindowsDeleteString(owner); WindowsDeleteString(name);
        if (FAILED(hr)) break;
    }
    IStyle_Release(style);
    return hr;
}
HRESULT xaml_xbf_inspect_style(const BYTE *data, UINT32 size, UINT32 offset, IInspectable **out)
{
    struct xbf_reader r = {0};
    IInspectable *object = NULL;
    HSTRING classid = NULL, type = NULL;
    UINT32 section, kind, i;
    UINT16 index;
    SIZE_T start, end;
    HRESULT hr;
    if (!data || !out) return E_INVALIDARG;
    *out = NULL; r.data = data; r.size = size;
    if (FAILED(hr = read_tables(&r))) goto done;
    for (i = 0; i < r.section_count; ++i)
        if (section_bounds(&r, i, &start, &end) && offset >= start && offset < end) break;
    if (i == r.section_count) { hr = E_INVALIDARG; goto done; }
    r.node = offset; r.end = end;
    if (r.end - r.node < 3 || r.data[r.node++] != 0x14 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; goto done; }
    r.node += 2;
    if (FAILED(hr = type_name(&r, index, &type))) goto done;
    if (wcscmp(WindowsGetStringRawBuffer(type, NULL), L"Windows.UI.Xaml.Style")) { hr = E_INVALIDARG; goto done; }
    if (r.end - r.node < 5 || r.data[r.node++] != 0x1d) { hr = E_NOTIMPL; goto done; }
    r.node += 4;
    if (r.node >= r.end || r.data[r.node++] != 0x0f || !get_varint(&r, &section) ||
        r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index) { hr = E_NOTIMPL; goto done; }
    r.node += 2;
    if (!get_varint(&r, &kind) || (kind != 2 && kind != 8)) { hr = E_NOTIMPL; goto done; }
    if (FAILED(hr = WindowsCreateString(L"Windows.UI.Xaml.Style", 21, &classid))) goto done;
    if (FAILED(hr = RoActivateInstance(classid, &object))) goto done;
    if (FAILED(hr = read_inline_style(&r, object, section, NULL, 0, NULL, NULL))) goto done;
    if (r.node >= r.end || r.data[r.node] != 0x21) { hr = E_NOTIMPL; goto done; }
    *out = object; object = NULL; hr = S_OK;
done:
    if (object) IInspectable_Release(object);
    WindowsDeleteString(type); WindowsDeleteString(classid); free_tables(&r);
    return hr;
}
static BOOL skip_vars(struct xbf_reader *r, UINT32 count)
{
    UINT32 i, value;
    if (count > 4096) return FALSE;
    for (i = 0; i < count; ++i) if (!get_varint(r, &value)) return FALSE;
    return TRUE;
}
static BOOL skip_string_ids(struct xbf_reader *r, UINT32 count)
{
    UINT32 i; UINT16 id;
    if (count > (r->end - r->node) / 2) return FALSE;
    for (i = 0; i < count; ++i) { if (!get_u16(r, r->node, &id) || id >= r->string_count) return FALSE; r->node += 2; }
    return TRUE;
}
static BOOL read_visual_state_metadata(struct xbf_reader *r)
{
    UINT32 states, count, i, j, sub, value;
    if (!get_varint(r, &states) || states > 4096 || !skip_vars(r, states) || !get_varint(r, &count) || count != states) return FALSE;
    for (i = 0; i < states; ++i)
    {
        if (!skip_string_ids(r, 1) || !skip_vars(r, 2) || !get_varint(r, &count) || !skip_vars(r, count) ||
            !get_varint(r, &count) || count > 4096) return FALSE;
        for (j = 0; j < count; ++j) if (!get_varint(r, &sub) || !skip_vars(r, sub)) return FALSE;
        if (!get_varint(r, &count) || !skip_vars(r, count) || !get_varint(r, &count) || !skip_vars(r, count) ||
            !get_varint(r, &value) || value) return FALSE;
    }
    if (!get_varint(r, &count) || count > 4096) return FALSE;
    for (i = 0; i < count; ++i) if (!skip_string_ids(r, 1) || !skip_vars(r, 2)) return FALSE;
    if (!get_varint(r, &count) || count > 4096) return FALSE;
    for (i = 0; i < count; ++i) if (!skip_string_ids(r, 2) || !skip_vars(r, 1)) return FALSE;
    if (!skip_vars(r, 1) || !get_varint(r, &count) || count > 4096 || !skip_vars(r, count * 3) ||
        !get_varint(r, &count) || !skip_vars(r, count) || !skip_vars(r, 1) || !get_varint(r, &count) || !skip_string_ids(r, count)) return FALSE;
    return TRUE;
}

struct named_state_connection { HSTRING name; UINT32 group, connection, storyboard_connection; BOOL is_group, seen; };
static HRESULT named_state_connection(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                      UINT32 ordinal, HSTRING *name, UINT32 *connection, UINT32 *group, BOOL *is_group, UINT32 *storyboard_connection)
{
    struct xbf_reader r = {0}, secondary;
    struct named_state_connection *entries = NULL;
    UINT32 memberships[4096], group_offsets[4096], states = 0, groups = 0, count, i, j, k, n, value, cursor, id;
    UINT32 group_base, entry_count, pending_type, pending_connection, current_state;
    UINT16 index;
    SIZE_T start, end, metadata_start, metadata_end, group_end;
    IInspectable *boxed = NULL;
    IPropertyValue *property = NULL;
    HSTRING node_name = NULL;
    INT32 integer, comparison;
    BYTE op;
    HRESULT hr = E_FAIL;
    if (!data || !name || !connection || !group || !is_group) return E_INVALIDARG;
    *name = NULL; *connection = *group = 0; *is_group = FALSE;
    r.data = data; r.size = size;
    if (FAILED(hr = read_tables(&r))) goto done;
    if (!section_bounds(&r, section, &start, &end)) { hr = E_FAIL; goto done; }
    for (i = 0; i < r.section_count; ++i)
        if (section_bounds(&r, i, &metadata_start, &metadata_end) && metadata_offset >= metadata_start && metadata_offset < metadata_end) break;
    if (i == r.section_count) { hr = E_FAIL; goto done; }
    r.node = metadata_offset; r.end = metadata_end;
    if (!get_varint(&r, &states) || states > ARRAY_SIZE(memberships)) { hr = E_FAIL; goto done; }
    for (i = 0; i < states; ++i) if (!get_varint(&r, &memberships[i])) { hr = E_FAIL; goto done; }
    if (!get_varint(&r, &count) || count != states || !(entries = calloc(states + 4096, sizeof(*entries)))) { hr = E_FAIL; goto done; }
    for (i = 0; i < states; ++i)
    {
        if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; goto done; }
        r.node += 2;
        if (FAILED(hr = WindowsDuplicateString(r.strings[index], &entries[i].name))) goto done;
        entries[i].group = memberships[i]; entries[i].connection = entries[i].storyboard_connection = ~0u;
        if (!skip_vars(&r, 2) || !get_varint(&r, &n) || !skip_vars(&r, n) || !get_varint(&r, &n) || n > 4096) { hr = E_FAIL; goto done; }
        for (j = 0; j < n; ++j)
            if (!get_varint(&r, &count) || !skip_vars(&r, count)) { hr = E_FAIL; goto done; }
        if (!get_varint(&r, &n) || !skip_vars(&r, n)) { hr = E_FAIL; goto done; }
        if (!get_varint(&r, &n) || !skip_vars(&r, n) || !get_varint(&r, &value) || value) { hr = E_FAIL; goto done; }
    }
    if (!get_varint(&r, &groups) || groups > ARRAY_SIZE(group_offsets)) { hr = E_FAIL; goto done; }
    group_base = states; entry_count = states + groups;
    for (i = 0; i < states; ++i) if (memberships[i] >= groups) { hr = E_FAIL; goto done; }
    for (i = 0; i < groups; ++i)
    {
        if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; goto done; }
        r.node += 2;
        if (FAILED(hr = WindowsDuplicateString(r.strings[index], &entries[group_base + i].name))) goto done;
        entries[group_base + i].group = i; entries[group_base + i].connection = entries[group_base + i].storyboard_connection = ~0u; entries[group_base + i].is_group = TRUE;
        if (!get_varint(&r, &value) || !get_varint(&r, &group_offsets[i]) || group_offsets[i] >= end - start ||
            (i && group_offsets[i] <= group_offsets[i - 1])) { hr = E_FAIL; goto done; }
    }
    if (!get_varint(&r, &count)) { hr = E_FAIL; goto done; }
    if (count) { TRACE("visual state metadata contains %u named transition entries\n", count); hr = E_NOTIMPL; goto done; }
    for (i = 0; i < groups; ++i)
    {
        secondary = r; secondary.node = start + group_offsets[i];
        group_end = i + 1 < groups ? start + group_offsets[i + 1] : end;
        secondary.end = group_end; pending_type = pending_connection = current_state = ~0u;
        while (secondary.node < secondary.end)
        {
            op = secondary.data[secondary.node++];
            if (op == 0x14)
            {
                if (secondary.end - secondary.node < 2 || !get_u16(&secondary, secondary.node, &index)) { hr = E_FAIL; goto done; }
                secondary.node += 2; pending_type = index; pending_connection = ~0u;
                if (pending_type == 0x8089) current_state = ~0u;
            }
            else if (op == 0x0c || op == 0x0d)
            {
                if (FAILED(hr = get_property_value(&secondary, &boxed))) goto done;
                hr = IInspectable_QueryInterface(boxed, &IID_IPropertyValue, (void **)&property);
                if (SUCCEEDED(hr) && op == 0x0c)
                {
                    hr = IPropertyValue_GetInt32(property, &integer);
                    if (SUCCEEDED(hr) && integer >= 0)
                    {
                        pending_connection = integer;
                        if (pending_type == 0x8189 && current_state != ~0u) entries[current_state].storyboard_connection = integer;
                    }
                    else if (SUCCEEDED(hr)) hr = E_FAIL;
                }
                else if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &node_name);
                IPropertyValue_Release(property); property = NULL; IInspectable_Release(boxed); boxed = NULL;
                if (FAILED(hr)) goto done;
                if (op == 0x0d && (pending_type == 0x808a || pending_type == 0x8089))
                {
                    for (j = 0; j < entry_count; ++j)
                        if (entries[j].group == i && entries[j].is_group == (pending_type == 0x808a) &&
                            SUCCEEDED(WindowsCompareStringOrdinal(entries[j].name, node_name, &comparison)) && !comparison) break;
                    if (j == entry_count || entries[j].seen) { TRACE("visual state mismatch name %s group %u type %#x connection %u match %u/%u\n", debugstr_hstring(node_name), i, pending_type, pending_connection, j, entry_count); hr = E_FAIL; goto done; }
                    entries[j].seen = TRUE;
                    if (pending_type == 0x8089) current_state = j;
                    entries[j].connection = pending_connection;
                }
                WindowsDeleteString(node_name); node_name = NULL;
            }
            else if (op == 0x07 || op == 0x20)
            {
                if (secondary.end - secondary.node < 2) { hr = E_FAIL; goto done; }
                secondary.node += 2;
            }
            else if (op == 0x1f || op == 0x1c || op == 0x1d)
            {
                if (secondary.end - secondary.node < 4) { hr = E_FAIL; goto done; }
                secondary.node += 4;
            }
            else if (op == 0x13 || op == 0x1a || op == 0x1b || op == 0x1e || op == 0x24)
            {
                if (secondary.end - secondary.node < 2) { hr = E_FAIL; goto done; }
                secondary.node += 2;
                if (op != 0x13)
                { if (FAILED(hr = get_property_value(&secondary, &boxed))) goto done; IInspectable_Release(boxed); boxed = NULL; }
            }
            else if (op != 0x02 && op != 0x08 && op != 0x09 && op != 0x21) { TRACE("visual state connection scan unsupported opcode %#x at %Iu\n", op, secondary.node - 1); hr = E_NOTIMPL; goto done; }
        }
    }
    for (i = 0; i < entry_count; ++i)
        if (!entries[i].seen && !WindowsIsStringEmpty(entries[i].name))
        { TRACE("visual state missing connection for %s group %u\n", debugstr_hstring(entries[i].name), entries[i].group); hr = E_FAIL; goto done; }
    if (ordinal >= entry_count) { hr = HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS); goto done; }
    /* Groups precede their states, matching the order of generated connections. */
    cursor = 0; k = ~0u;
    for (i = 0; i < groups; ++i)
    {
        if (cursor++ == ordinal) { k = group_base + i; break; }
        for (j = 0; j < states; ++j) if (entries[j].group == i && cursor++ == ordinal) { k = j; break; }
        if (k != ~0u) break;
    }
    if (k == ~0u) { hr = E_FAIL; goto done; }
    id = entries[k].connection;
    if (FAILED(hr = WindowsDuplicateString(entries[k].name, name))) goto done;
    *connection = id; *group = entries[k].group; *is_group = entries[k].is_group;
    if (storyboard_connection) *storyboard_connection = entries[k].storyboard_connection;
    hr = S_OK;
done:
    if (property) IPropertyValue_Release(property);
    if (boxed) IInspectable_Release(boxed);
    WindowsDeleteString(node_name);
    if (entries) { for (i = 0; i < states + groups && i < states + 4096; ++i) WindowsDeleteString(entries[i].name); free(entries); }
    free_tables(&r);
    return hr;
}
HRESULT xaml_xbf_named_state_connection(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                         UINT32 ordinal, HSTRING *name, UINT32 *connection, UINT32 *group, BOOL *is_group)
{
    return named_state_connection(data, size, section, metadata_offset, ordinal, name, connection, group, is_group, NULL);
}
HRESULT xaml_xbf_connect_named_states(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                       IInspectable *root, IComponentConnector *connector, IInspectable **groups_out)
{
    struct xaml_name_entry *mark = NULL;
    IInspectable *object = NULL, *groups = NULL, *current_group = NULL;
    HSTRING name = NULL;
    UINT32 ordinal, connection, group, storyboard_connection;
    BOOL is_group, had_scope = FALSE, marked;
    HRESULT hr;
    if (!data || !root || !groups_out) return E_INVALIDARG;
    *groups_out = NULL;
    if (FAILED(hr = xaml_visual_vector_create(TRUE, &groups))) return hr;
    marked = xaml_name_scope_mark(root, &mark, &had_scope) == S_OK;
    for (ordinal = 0; ordinal < 8192; ++ordinal)
    {
        hr = named_state_connection(data, size, section, metadata_offset, ordinal, &name, &connection, &group, &is_group, &storyboard_connection);
        if (hr == HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS)) { hr = S_OK; break; }
        if (!ordinal && hr == E_NOTIMPL) { hr = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED); break; }
        if (FAILED(hr)) break;
        if (connection != ~0u && connection > INT_MAX) { hr = E_FAIL; break; }
        hr = xaml_create_named_visual_object(name, is_group, &object);
        if (SUCCEEDED(hr) && is_group)
        {
            hr = IResourceDictionaryVector_Append((IResourceDictionaryVector *)groups, object);
            if (SUCCEEDED(hr)) { if (current_group) IInspectable_Release(current_group); current_group = object; IInspectable_AddRef(current_group); }
        }
        else if (SUCCEEDED(hr)) hr = current_group ? xaml_visual_group_add_state(current_group, object) : E_FAIL;
        if (SUCCEEDED(hr) && !WindowsIsStringEmpty(name)) hr = xaml_register_name(root, name, object);
        if (SUCCEEDED(hr) && connection != ~0u && connector) hr = IComponentConnector_Connect(connector, connection, object);
        if (SUCCEEDED(hr) && !is_group && storyboard_connection != ~0u && connector)
        {
            IInspectable *storyboard = NULL;
            IVisualState *state = NULL;
            hr = IActivationFactory_ActivateInstance(xaml_storyboard_factory, &storyboard);
            if (SUCCEEDED(hr)) hr = IComponentConnector_Connect(connector, storyboard_connection, storyboard);
            if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(object, &IID_IVisualState, (void **)&state);
            if (SUCCEEDED(hr)) hr = IVisualState_put_Storyboard(state, storyboard);
            if (state) IVisualState_Release(state);
            if (storyboard) IInspectable_Release(storyboard);
        }
        TRACE("connected visual %s id %u group %u result %#lx\n", debugstr_hstring(name), connection, group, hr);
        if (object) { IInspectable_Release(object); object = NULL; }
        WindowsDeleteString(name); name = NULL;
        if (FAILED(hr)) break;
    }
    if (ordinal == 8192 && SUCCEEDED(hr)) hr = E_NOTIMPL;
    if (FAILED(hr) && marked) xaml_name_scope_rollback(root, mark, had_scope);
    if (SUCCEEDED(hr)) { *groups_out = groups; groups = NULL; }
    if (current_group) IInspectable_Release(current_group);
    if (groups) IInspectable_Release(groups);
    if (object) IInspectable_Release(object);
    WindowsDeleteString(name);
    return hr;
}

static HRESULT read_adaptive_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, DOUBLE *min_width, DOUBLE *min_height,
        IComponentConnector *connector, IAdaptiveTrigger **trigger_out, IInspectable **custom_out)
{
    struct xbf_reader r = {0};
    UINT16 stack[128], index;
    UINT32 depth = 0, state_depth = 0, trigger_depth = 0, triggers = 0, collection_depth = 0, trigger_collection = 0;
    IInspectable *boxed = NULL, *resolved = NULL, *objects[1] = {root};
    IPropertyValue *property = NULL;
    HSTRING name = NULL, owner = NULL, member = NULL, trigger_name = NULL;
    IAdaptiveTrigger *trigger = NULL;
    IInspectable *custom = NULL;
    IXamlType *custom_type = NULL;
    IComponentConnector *binding_connector = NULL;
    UINT32 connection = ~0u;
    INT32 connection_value;
    DOUBLE width = 0, height = 0, number;
    FLOAT single;
    INT32 comparison;
    BOOL matching = FALSE;
    BYTE op;
    HRESULT hr;
    SIZE_T start, end;
    if (!data || !state_name || !root || !application || !min_width || !min_height) return E_INVALIDARG;
    if (trigger_out) *trigger_out = NULL;
    *min_width = *min_height = 0;
    r.data = data; r.size = size;
    if (FAILED(hr = read_tables(&r))) goto done;
    if (!section_bounds(&r, section, &start, &end)) { hr = E_FAIL; goto done; }
    r.node = start; r.end = end;
    while (r.node < r.end)
    {
        op = r.data[r.node++];
        if (op == 0x14)
        {
            if (depth == ARRAY_SIZE(stack) || r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; goto done; }
            r.node += 2; stack[depth++] = index;
            if (index == 0x8089) { state_depth = depth; matching = FALSE; triggers = 0; width = height = 0; }
            else if (matching && trigger_collection && depth == state_depth + 1)
            {
                if (index != 0x82f5)
                {
                    HSTRING type = NULL;
                    if (!custom_out) { hr = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED); goto done; }
                    hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&r.metadata);
                    if (SUCCEEDED(hr)) hr = type_name(&r, index, &type);
                    if (SUCCEEDED(hr)) hr = IXamlMetadataProvider_GetXamlTypeByFullName(r.metadata, type, &custom_type);
                    if (SUCCEEDED(hr) && !custom_type) hr = E_NOTIMPL;
                    if (SUCCEEDED(hr)) hr = IXamlType_ActivateInstance(custom_type, &custom);
                    WindowsDeleteString(type);
                    if (FAILED(hr)) goto done;
                }
                if (++triggers > 1) { hr = E_NOTIMPL; goto done; }
                trigger_depth = depth;
            }
        }
        else if (op == 0x0c || op == 0x0d)
        {
            if (FAILED(hr = get_property_value(&r, &boxed))) goto done;
            if (matching && trigger_depth == depth && (op == 0x0c || op == 0x0d))
            {
                hr = IInspectable_QueryInterface(boxed, &IID_IPropertyValue, (void **)&property);
                if (SUCCEEDED(hr) && op == 0x0c)
                {
                    hr = IPropertyValue_GetInt32(property, &connection_value);
                    if (SUCCEEDED(hr) && connection_value >= 0) connection = connection_value;
                    else if (SUCCEEDED(hr)) hr = E_FAIL;
                }
                else if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &trigger_name);
                if (property) { IPropertyValue_Release(property); property = NULL; }
            }
            else if (op == 0x0d && depth && stack[depth - 1] == 0x8089)
            {
                hr = IInspectable_QueryInterface(boxed, &IID_IPropertyValue, (void **)&property);
                if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &name);
                if (SUCCEEDED(hr)) hr = WindowsCompareStringOrdinal(name, state_name, &comparison);
                if (SUCCEEDED(hr)) matching = !comparison;
                if (property) { IPropertyValue_Release(property); property = NULL; }
                WindowsDeleteString(name); name = NULL;
            }
            IInspectable_Release(boxed); boxed = NULL;
            if (FAILED(hr)) goto done;
        }
        else if (op == 0x13 || op == 0x1a || op == 0x1b || op == 0x1e || op == 0x24)
        {
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; goto done; }
            r.node += 2;
            if (op == 0x13)
            {
                ++collection_depth;
                if (matching && depth == state_depth && index == 0x8617) trigger_collection = collection_depth;
                continue;
            }
            if (FAILED(hr = get_property_value(&r, &boxed))) goto done;
            if (matching && trigger_depth == depth)
            {
                if (FAILED(hr = property_name(&r, index, &owner, &member))) goto done;
                if (custom)
                {
                    if (op == 0x1e) hr = lookup_scoped_resource(objects, 1, application, NULL, boxed, &resolved);
                    else if (op != 0x1a) hr = E_NOTIMPL;
                    if (SUCCEEDED(hr)) hr = set_named_property(&r, owner, member, custom, resolved ? resolved : boxed);
                    if (resolved) { IInspectable_Release(resolved); resolved = NULL; }
                    WindowsDeleteString(owner); owner = NULL; WindowsDeleteString(member); member = NULL;
                    IInspectable_Release(boxed); boxed = NULL;
                    if (FAILED(hr)) goto done;
                    continue;
                }
                if (wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.AdaptiveTrigger")) { hr = E_NOTIMPL; goto done; }
                if (op == 0x1e)
                {
                    hr = lookup_scoped_resource(objects, 1, application, NULL, boxed, &resolved);
                    if (FAILED(hr)) goto done;
                }
                else if (op != 0x1a) { hr = E_NOTIMPL; goto done; }
                hr = IInspectable_QueryInterface(resolved ? resolved : boxed, &IID_IPropertyValue, (void **)&property);
                if (SUCCEEDED(hr))
                {
                    hr = IPropertyValue_GetDouble(property, &number);
                    if (FAILED(hr) && SUCCEEDED(hr = IPropertyValue_GetSingle(property, &single))) number = single;
                }
                if (SUCCEEDED(hr) && number < 0) hr = E_INVALIDARG;
                if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(member, NULL), L"MinWindowWidth")) width = number;
                else if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(member, NULL), L"MinWindowHeight")) height = number;
                else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
                if (property) { IPropertyValue_Release(property); property = NULL; }
                if (resolved) { IInspectable_Release(resolved); resolved = NULL; }
                WindowsDeleteString(owner); owner = NULL; WindowsDeleteString(member); member = NULL;
            }
            IInspectable_Release(boxed); boxed = NULL;
            if (FAILED(hr)) goto done;
        }
        else if (op == 0x20)
        {
            if (r.end - r.node < 2) { hr = E_FAIL; goto done; }
            r.node += 2;
            if (!depth) { hr = E_FAIL; goto done; }
            --depth;
        }
        else if (op == 0x1f || op == 0x1c || op == 0x1d)
        {
            if (r.end - r.node < 4) { hr = E_FAIL; goto done; }
            r.node += 4;
        }
        else if (op == 0x08 || op == 0x09 || op == 0x07)
        {
            if (op == 0x07) { if (r.end - r.node < 2) { hr = E_FAIL; goto done; } r.node += 2; }
            if (!depth) { hr = E_FAIL; goto done; }
            if (matching && depth == trigger_depth) trigger_depth = 0;
            if (matching && depth == state_depth)
            {
                if (!triggers) { hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND); goto done; }
                *min_width = width; *min_height = height;
                if (custom)
                {
                    IInspectable *ui = NULL;
                    if (!WindowsIsStringEmpty(trigger_name)) hr = xaml_register_name(root, trigger_name, custom);
                    if (SUCCEEDED(hr) && connection != ~0u && connector) hr = IComponentConnector_Connect(connector, connection, custom);
                    if (SUCCEEDED(hr) && connection != ~0u && SUCCEEDED(IInspectable_QueryInterface(root, &xaml_iid_ui_element, (void **)&ui)))
                    {
                        struct xaml_element *element = xaml_element_from_interface(ui);
                        if (element && element->xbf_binding_connector)
                            IWeakReference_Resolve(element->xbf_binding_connector, &IID_IComponentConnector, (IInspectable **)&binding_connector);
                        IInspectable_Release(ui);
                        if (binding_connector) hr = IComponentConnector_Connect(binding_connector, connection, custom);
                    }
                    if (SUCCEEDED(hr)) { *custom_out = custom; custom = NULL; }
                }
                else if (trigger_out)
                {
                    hr = xaml_adaptive_trigger_create(width, height, &trigger);
                    if (SUCCEEDED(hr) && !WindowsIsStringEmpty(trigger_name)) hr = xaml_register_name(root, trigger_name, (IInspectable *)trigger);
                    if (SUCCEEDED(hr) && connection != ~0u && connector) hr = IComponentConnector_Connect(connector, connection, (IInspectable *)trigger);
                    TRACE("connected adaptive trigger %s id %u result %#lx\n", debugstr_hstring(trigger_name), connection, hr);
                    if (SUCCEEDED(hr)) { *trigger_out = trigger; trigger = NULL; }
                }
                else hr = S_OK;
                goto done;
            }
            --depth;
        }
        else if (op == 0x02)
        {
            if (!collection_depth) { hr = E_FAIL; goto done; }
            if (collection_depth == trigger_collection) trigger_collection = 0;
            --collection_depth;
        }
        else if (op != 0x01 && op != 0x21) { hr = E_NOTIMPL; goto done; }
    }
    hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
done:
    if (property) IPropertyValue_Release(property);
    if (resolved) IInspectable_Release(resolved);
    if (boxed) IInspectable_Release(boxed);
    if (trigger) IAdaptiveTrigger_Release(trigger);
    if (binding_connector) IComponentConnector_Release(binding_connector);
    if (custom) IInspectable_Release(custom);
    if (custom_type) IXamlType_Release(custom_type);
    WindowsDeleteString(name); WindowsDeleteString(owner); WindowsDeleteString(member); WindowsDeleteString(trigger_name);
    free_tables(&r);
    return hr;
}

HRESULT xaml_xbf_read_adaptive_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, DOUBLE *width, DOUBLE *height)
{ return read_adaptive_trigger(data, size, section, state_name, root, application, width, height, NULL, NULL, NULL); }

HRESULT xaml_xbf_connect_adaptive_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, IComponentConnector *connector, IAdaptiveTrigger **trigger)
{ DOUBLE width, height; return read_adaptive_trigger(data, size, section, state_name, root, application, &width, &height, connector, trigger, NULL); }
HRESULT xaml_xbf_connect_custom_trigger(const BYTE *data, UINT32 size, UINT32 section, HSTRING state_name,
        IInspectable *root, IInspectable *application, IComponentConnector *connector, IInspectable **trigger)
{ DOUBLE width, height; *trigger = NULL; return read_adaptive_trigger(data, size, section, state_name, root, application, &width, &height, connector, NULL, trigger); }

/* Locate a state's setter nodes in the associated secondary section. The
 * caller owns the returned offsets; trigger selection is handled separately. */
HRESULT xaml_xbf_find_visual_state(const BYTE *data, UINT32 size, UINT32 section, UINT32 metadata_offset,
                                   HSTRING name, UINT32 *group, UINT32 **setters, UINT32 *setter_count, BOOL *has_transitions)
{
    struct xbf_reader r = {0}, check;
    UINT32 groups[4096], states, count, i, j, n, value, trigger_count;
    UINT32 *found_setters = NULL, found_count = 0, found_group = 0;
    SIZE_T start, end, metadata_start, metadata_end;
    UINT16 id;
    INT32 comparison;
    BOOL found = FALSE;
    HRESULT hr;

    if (!data || !name || !group || !setters || !setter_count || !has_transitions) return E_INVALIDARG;
    *setters = NULL; *setter_count = 0; *group = 0; *has_transitions = FALSE;
    r.data = data; r.size = size;
    if (FAILED(hr = read_tables(&r))) goto done;
    if (!section_bounds(&r, section, &start, &end)) { hr = E_FAIL; goto done; }
    for (i = 0; i < r.section_count; ++i)
        if (section_bounds(&r, i, &metadata_start, &metadata_end) &&
            metadata_offset >= metadata_start && metadata_offset < metadata_end) break;
    if (i == r.section_count) { hr = E_FAIL; goto done; }
    r.end = metadata_end;
    r.node = metadata_offset;
    check = r;
    if (!read_visual_state_metadata(&check) || !get_varint(&r, &states) || states > ARRAY_SIZE(groups))
    { hr = E_FAIL; goto done; }
    for (i = 0; i < states; ++i) if (!get_varint(&r, &groups[i])) { hr = E_FAIL; goto done; }
    if (!get_varint(&r, &count) || count != states) { hr = E_FAIL; goto done; }
    for (i = 0; i < states; ++i)
    {
        BOOL match;
        if (!get_u16(&r, r.node, &id) || id >= r.string_count) { hr = E_FAIL; goto done; }
        r.node += 2;
        if (FAILED(hr = WindowsCompareStringOrdinal(r.strings[id], name, &comparison))) goto done;
        match = !comparison;
        if (match && found) { hr = E_FAIL; goto done; }
        if (!skip_vars(&r, 2) || !get_varint(&r, &n) || n > 4096) { hr = E_FAIL; goto done; }
        if (match && n && !(found_setters = malloc(n * sizeof(*found_setters)))) { hr = E_OUTOFMEMORY; goto done; }
        for (j = 0; j < n; ++j)
        {
            if (!get_varint(&r, &value) || value >= end - start) { hr = E_FAIL; goto done; }
            if (match) found_setters[j] = value;
        }
        if (match) { found = TRUE; found_group = groups[i]; found_count = n; }
        if (!get_varint(&r, &trigger_count)) { hr = E_FAIL; goto done; }
        for (j = 0; j < trigger_count; ++j)
            if (!get_varint(&r, &n) || !skip_vars(&r, n)) { hr = E_FAIL; goto done; }
        if (!get_varint(&r, &trigger_count) || !skip_vars(&r, trigger_count) ||
            !get_varint(&r, &n) || !skip_vars(&r, n) || !get_varint(&r, &value) || value)
        { hr = E_FAIL; goto done; }
    }
    if (!get_varint(&r, &count) || count > 4096) { hr = E_FAIL; goto done; }
    for (i = 0; i < states; ++i) if (groups[i] >= count) { hr = E_FAIL; goto done; }
    for (i = 0; i < count; ++i)
        if (!skip_string_ids(&r, 1) || !skip_vars(&r, 2)) { hr = E_FAIL; goto done; }
    if (!get_varint(&r, &count)) { hr = E_FAIL; goto done; }
    *has_transitions = !!count;
    if (!found) hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    else { *group = found_group; *setters = found_setters; *setter_count = found_count; found_setters = NULL; hr = S_OK; }
done:
    free(found_setters);
    free_tables(&r);
    return hr;
}

HRESULT xaml_xbf_read_visual_setter(const BYTE *data, UINT32 size, UINT32 section, UINT32 offset,
                                    IInspectable *scope, HSTRING *target, IInspectable **value)
{
    struct xbf_reader r = {0};
    SIZE_T start, end;
    HSTRING type = NULL, owner = NULL, name = NULL, path = NULL;
    IInspectable *boxed = NULL, *setter_value = NULL, *application = NULL;
    IPropertyValue *property = NULL;
    UINT16 index;
    BYTE op;
    HRESULT hr;
    BOOL closed = FALSE;
    if (!data || !target || !value) return E_INVALIDARG;
    *target = NULL; *value = NULL;
    r.data = data; r.size = size;
    if (FAILED(hr = read_tables(&r))) goto done;
    if (!section_bounds(&r, section, &start, &end) || offset >= end - start) { hr = E_FAIL; goto done; }
    r.node = start + offset; r.end = end;
    if (r.end - r.node < 3 || r.data[r.node++] != 0x14 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; goto done; }
    r.node += 2;
    if (FAILED(hr = type_name(&r, index, &type))) goto done;
    if (wcscmp(WindowsGetStringRawBuffer(type, NULL), L"Windows.UI.Xaml.Setter")) { hr = E_NOTIMPL; goto done; }
    while (r.node < r.end)
    {
        op = r.data[r.node++];
        if (op == 0x21) { closed = TRUE; break; }
        if ((op != 0x1a && op != 0x1b && op != 0x1e) || r.end - r.node < 2 || !get_u16(&r, r.node, &index))
        { TRACE("unsupported setter opcode %#x after target %s\n", op, debugstr_hstring(path)); hr = E_NOTIMPL; goto done; }
        r.node += 2;
        if (FAILED(hr = property_name(&r, index, &owner, &name))) goto done;
        if (wcscmp(WindowsGetStringRawBuffer(owner, NULL), L"Windows.UI.Xaml.Setter")) { hr = E_NOTIMPL; goto done; }
        if (FAILED(hr = get_property_value(&r, &boxed))) { TRACE("setter value decode failed %#lx for %s.%s target %s\n", hr, debugstr_hstring(owner), debugstr_hstring(name), debugstr_hstring(path)); goto done; }
        if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Target") && !path)
        {
            if (FAILED(hr = IInspectable_QueryInterface(boxed, &IID_IPropertyValue, (void **)&property))) goto done;
            hr = IPropertyValue_GetString(property, &path);
            IPropertyValue_Release(property); property = NULL;
            if (FAILED(hr) || WindowsIsStringEmpty(path)) { if (SUCCEEDED(hr)) hr = E_FAIL; goto done; }
        }
        else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"Value") && !setter_value)
        {
            if (op == 0x1e)
            {
                hr = xaml_lifecycle_get_application(&application);
                if (SUCCEEDED(hr) && !application) hr = E_UNEXPECTED;
                if (SUCCEEDED(hr)) hr = lookup_scoped_resource(NULL, 0, application, scope, boxed, &setter_value);
                if (application) { IInspectable_Release(application); application = NULL; }
                if (FAILED(hr)) goto done;
            }
            else { setter_value = boxed; boxed = NULL; }
        }
        else { hr = E_NOTIMPL; goto done; }
        if (boxed) { IInspectable_Release(boxed); boxed = NULL; }
        WindowsDeleteString(owner); owner = NULL; WindowsDeleteString(name); name = NULL;
    }
    if (!closed || !path || !setter_value) { hr = E_FAIL; goto done; }
    *target = path; path = NULL; *value = setter_value; setter_value = NULL; hr = S_OK;
done:
    if (FAILED(hr)) TRACE("visual setter at %u failed %#lx type %s member %s.%s target %s\n", offset, hr, debugstr_hstring(type), debugstr_hstring(owner), debugstr_hstring(name), debugstr_hstring(path));
    if (boxed) IInspectable_Release(boxed);
    if (setter_value) IInspectable_Release(setter_value);
    if (property) IPropertyValue_Release(property);
    if (application) IInspectable_Release(application);
    WindowsDeleteString(type); WindowsDeleteString(owner); WindowsDeleteString(name); WindowsDeleteString(path);
    free_tables(&r);
    return hr;
}
static HRESULT set_uid(struct xbf_reader *r, IInspectable *object, HSTRING uid)
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    IInspectable *ui = NULL;
    ITextBlock *block = NULL;
    IFlyout *flyout = NULL;
    IPropertyValueStatics *statics = NULL;
    IInspectable *boxed = NULL;
    struct xaml_element *element;
    HMODULE module;
    const WCHAR *name;
    WCHAR *path = NULL, *wide = NULL;
    BYTE *bytes = NULL;
    UINT32 size, kind, length;
    HSTRING copy = NULL, text = NULL, classid = NULL, member = NULL;
    int count;
    HRESULT hr;
    TRACE("XBF uid %s object %p\n", debugstr_hstring(uid), object);
    hr = IInspectable_QueryInterface(object, &xaml_iid_ui_element, (void **)&ui);
    if (SUCCEEDED(hr))
    {
        element = xaml_element_from_interface(ui);
        if (!element || FAILED(hr = WindowsDuplicateString(uid, &copy))) { IInspectable_Release(ui); return element ? hr : E_NOINTERFACE; }
        WindowsDeleteString(element->uid); element->uid = copy;
        IInspectable_Release(ui);
        if (FAILED(IInspectable_QueryInterface(object, &IID_ITextBlock, (void **)&block))) return S_OK;
    }
    else IInspectable_QueryInterface(object, &IID_IFlyout, (void **)&flyout);
    name = WindowsGetStringRawBuffer(uid, &length);
    if (length > 32767 || !(path = malloc(((SIZE_T)length + 80) * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(path, L"Resources/"); wcscat(path, name);
    wcscat(path, flyout ? L"/[using:Windows.UI.Xaml.Automation]AutomationProperties/Name" : L"/Text");
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll"))) { hr = E_FAIL; goto done; }
    read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource");
    hr = read_resource ? read_resource(path, &bytes, &size, &kind) : E_NOTIMPL;
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
    {
        path[10 + length] = 0;
        wcscat(path, flyout ? L".[using:Windows.UI.Xaml.Automation]AutomationProperties.Name" : L".Text");
        hr = read_resource(path, &bytes, &size, &kind);
    }
    if (!flyout && hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) { path[10 + length] = 0; hr = read_resource(path, &bytes, &size, &kind); }
    FreeLibrary(module);
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) { hr = S_OK; goto done; }
    if (FAILED(hr)) goto done;
    if (kind == 0 && !(size % sizeof(WCHAR)))
    { count = size / sizeof(WCHAR); if (count && !((WCHAR *)bytes)[count - 1]) --count; hr = WindowsCreateString((WCHAR *)bytes, count, &text); }
    else if (kind == 3 || kind == 4)
    {
        count = MultiByteToWideChar(kind == 4 ? CP_UTF8 : CP_ACP, 0, (const char *)bytes, size, NULL, 0);
        if (!count || !(wide = malloc((SIZE_T)count * sizeof(WCHAR)))) { hr = E_FAIL; goto done; }
        MultiByteToWideChar(kind == 4 ? CP_UTF8 : CP_ACP, 0, (const char *)bytes, size, wide, count);
        if (count && !wide[count - 1]) --count;
        hr = WindowsCreateString(wide, count, &text);
    }
    else hr = E_NOTIMPL;
    if (SUCCEEDED(hr) && flyout) hr = xaml_flyout_set_automation(flyout, FALSE, text);
    else if (SUCCEEDED(hr) && block) hr = ITextBlock_put_Text(block, text);
    else if (SUCCEEDED(hr))
    {
        static const WCHAR property_value[] = L"Windows.Foundation.PropertyValue";
        hr = IInspectable_GetRuntimeClassName(object, &classid);
        if (SUCCEEDED(hr)) hr = WindowsCreateString(L"Text", 4, &member);
        if (SUCCEEDED(hr))
        {
            HSTRING name = NULL;
            hr = WindowsCreateString(property_value, ARRAY_SIZE(property_value) - 1, &name);
            if (SUCCEEDED(hr)) hr = RoGetActivationFactory(name, &IID_IPropertyValueStatics, (void **)&statics);
            WindowsDeleteString(name);
        }
        if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, text, &boxed);
        if (SUCCEEDED(hr)) hr = set_named_property(r, classid, member, object, boxed);
    }
done:
    if (boxed) IInspectable_Release(boxed); if (statics) IPropertyValueStatics_Release(statics);
    WindowsDeleteString(member); WindowsDeleteString(classid); WindowsDeleteString(text); CoTaskMemFree(bytes); free(wide); free(path); if (block) ITextBlock_Release(block); if (flyout) IFlyout_Release(flyout); return hr;
}
static HRESULT lookup_scoped_resource(IInspectable **objects, unsigned int depth, IInspectable *application, IInspectable *scope,
                                      IInspectable *key, IInspectable **value);
static HRESULT realize_named_resource(IInspectable *dictionary, HSTRING name)
{
    IPropertyValueStatics *statics = NULL;
    IMap_IInspectable_IInspectable *map = NULL;
    IInspectable *key = NULL, *value = NULL;
    HSTRING classid = NULL;
    HRESULT hr;
    static const WCHAR property_value[] = L"Windows.Foundation.PropertyValue";
    if (FAILED(hr = WindowsCreateString(property_value, ARRAY_SIZE(property_value)-1, &classid))) return hr;
    hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
    if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(statics, name, &key);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(dictionary, &IID_IMap_IInspectable_IInspectable, (void **)&map);
    if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Lookup(map, key, &value);
    if (value) IInspectable_Release(value);
    if (map) IMap_IInspectable_IInspectable_Release(map);
    if (key) IInspectable_Release(key);
    if (statics) IPropertyValueStatics_Release(statics);
    WindowsDeleteString(classid);
    return hr;
}
struct binding_scope_frame { struct binding_scope_frame *previous; IUnknown *component; IComponentConnector *connector; };
static INIT_ONCE binding_scope_once = INIT_ONCE_STATIC_INIT;
static DWORD binding_scope_tls = TLS_OUT_OF_INDEXES;
static BOOL CALLBACK init_binding_scope(INIT_ONCE *once, void *param, void **context)
{ binding_scope_tls = TlsAlloc(); return binding_scope_tls != TLS_OUT_OF_INDEXES; }
static HRESULT load_xbf(IInspectable *component, const BYTE *data, UINT32 size, UINT32 template_section, IInspectable **result,
                        BOOL deferred_scope, BOOL resource, IInspectable *resource_scope, UINT32 resource_offset, UINT32 resource_end, HSTRING base_uri)
{
    struct resource_task { SIZE_T node, end; UINT16 key; BYTE state; } tasks[256];
    struct suspended_task { SIZE_T node, end; INT32 task; } suspended[64];
    UINT16 named_resources[256];
    UINT32 named_resource_count = 0;
    struct xbf_reader r = {0};
    IInspectable *application = NULL, *value = NULL;
    IComponentConnector *scope_connector = NULL;
    IInspectable *objects[64] = {0};
    IPropertyValue *property = NULL;
    IFrameworkElement *framework = NULL;
    IInspectable *collections[64] = {0};
    IXamlType *collection_types[64] = {0};
    unsigned int collection_owners[64] = {0};
    IXamlType *object_type = NULL;
    IMap_IInspectable_IInspectable *map;
    IStyle *style;
    IDataTemplate *data_template;
    IControlTemplate *control_template;
    IMarkupExtensionOverrides *markup;
    IElementVector *element_vector;
    ITransitionVector *transition_vector;
    IGradientStopVector *stop_vector;
    IColumnDefinition *column_definition;
    IRowDefinition *row_definition;
    unsigned int collection_depth = 0, object_depth = result ? 0 : 1, task_count = 0, suspended_count = 0;
    INT32 current_task = -1;
    SIZE_T return_node = 0, return_end = 0, section_start, section_end;
    UINT32 section, kind, count, offset, i;
    UINT32 encoded, unit;
    float scalar;
    __x_ABI_CWine_CXaml_CXamlGridLength grid_length;
    __x_ABI_CWine_CXaml_CXamlColor color;
    boolean replaced;
    HSTRING text = NULL;
    UINT32 length, id;
    UINT16 index, type_index;
    TypeName target_type;
    BYTE op = 0;
    SIZE_T op_node = 0;
    BOOL started = !!result, completed = FALSE, incomplete = FALSE;
    BOOL had_scope = FALSE, marked_scope = FALSE;
    struct xaml_name_entry *scope_mark = NULL;
    struct binding_scope_frame frame = {0}, *parent_scope;
    BOOL frame_installed = FALSE;
    HRESULT hr;
    r.data = data; r.size = size; r.root = component; r.base_uri = base_uri;
    if (!InitOnceExecuteOnce(&binding_scope_once, init_binding_scope, NULL, NULL)) return E_OUTOFMEMORY;
    frame.previous = TlsGetValue(binding_scope_tls);
    if (component) IInspectable_QueryInterface(component, &IID_IUnknown, (void **)&frame.component);
    for (parent_scope = frame.previous; parent_scope; parent_scope = parent_scope->previous)
        if (frame.component && parent_scope->component == frame.component && parent_scope->connector)
        { scope_connector = parent_scope->connector; IComponentConnector_AddRef(scope_connector); break; }
    if (!scope_connector && component && result && (resource || deferred_scope))
    {
        IInspectable *ui = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface(component, &xaml_iid_ui_element, (void **)&ui)))
        {
            struct xaml_element *element = xaml_element_from_interface(ui);
            if (element && element->xbf_binding_connector)
                IWeakReference_Resolve(element->xbf_binding_connector, &IID_IComponentConnector, (IInspectable **)&scope_connector);
            IInspectable_Release(ui);
        }
    }
    frame.connector = scope_connector;
    if (!TlsSetValue(binding_scope_tls, &frame)) { if (scope_connector) IComponentConnector_Release(scope_connector); if (frame.component) IUnknown_Release(frame.component); return E_OUTOFMEMORY; }
    frame_installed = TRUE;
    if (result && !resource && !resource_scope && component)
    {
        IInspectable *ui = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface(component, &xaml_iid_ui_element, (void **)&ui)))
        { resource_scope = component; IInspectable_Release(ui); }
    }
    if (result) *result = NULL;
    else objects[0] = component;
    if (component && (!result || deferred_scope))
        marked_scope = xaml_name_scope_mark(component, &scope_mark, &had_scope) == S_OK;
    if (FAILED(hr = read_tables(&r))) goto done;
    if (result && resource)
    {
        for (i = 0; i < r.section_count; ++i)
            if (section_bounds(&r, i, &section_start, &section_end) && resource_offset >= section_start &&
                resource_offset < section_end && resource_end == section_end) break;
        if (i == r.section_count) { hr = E_INVALIDARG; goto done; }
        r.node = resource_offset; r.end = resource_end;
    }
    else if (result && !section_bounds(&r, template_section, &r.node, &r.end)) { hr = E_INVALIDARG; goto done; }
    if (FAILED(hr = xaml_lifecycle_get_application(&application)) || !application) { if (SUCCEEDED(hr)) hr = E_UNEXPECTED; goto done; }
    hr = IInspectable_QueryInterface(application, &IID_IXamlMetadataProvider, (void **)&r.metadata);
    if (FAILED(hr) && !(result && hr == E_NOINTERFACE)) goto done;
    if (component) IInspectable_QueryInterface(component, &IID_IComponentConnector, (void **)&r.connector);
    while (r.node < r.end)
    {
        op_node = r.node;
        op = r.data[r.node++];
        if (result && !object_depth && op != 0x03 && op != 0x0b && op != 0x12 && op != 0x14 && op != 0x17 &&
            (!resource || (op != 0x15 && op != 0x16 && op != 0x22 && op != 0x23))) { hr = E_NOTIMPL; break; }
        if (op == 0x03 || op == 0x12)
        {
            if (r.end - r.node < 6 || !get_u32(&r, r.node + 2, &length)) { hr = E_FAIL; break; }
            r.node += 6;
            if (length > (r.end - r.node) / 2) { hr = E_FAIL; break; }
            r.node += (SIZE_T)length * 2;
        }
        else if (op == 0x17 && !started)
        {
            if (r.end - r.node < 2) { hr = E_FAIL; break; }
            r.node += 2; started = TRUE;
        }
        else if (op == 0x0b)
        {
            if (r.end - r.node < 4 || !get_u32(&r, r.node, &length)) { hr = E_FAIL; break; }
            r.node += 4;
            if (length > (r.end - r.node) / 2) { hr = E_FAIL; break; }
            r.node += (SIZE_T)length * 2;
        }
        else if (started && op == 0x04 && object_depth == 1 && !collection_depth && !result)
        {
            /* The root object is supplied by generated code; this value records its x:Class. */
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) TRACE("XBF root class %s\n", debugstr_hstring(text));
            if (text) { WindowsDeleteString(text); text = NULL; }
            if (property) { IPropertyValue_Release(property); property = NULL; }
            if (value) { IInspectable_Release(value); value = NULL; }
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x0c)
        {
            IComponentConnector2 *connector2 = NULL;
            IComponentConnector *binding_connector = NULL;
            if (r.end - r.node < 5 || r.data[r.node++] != 4 || !get_u32(&r, r.node, &id)) { hr = E_FAIL; break; }
            r.node += 4;
            if (!r.connector) { hr = E_NOTIMPL; break; }
            hr = IComponentConnector_Connect(r.connector, id, objects[object_depth - 1]);
            TRACE("XBF connection %u result %#lx\n", id, hr);
            if (SUCCEEDED(hr) && SUCCEEDED(IComponentConnector_QueryInterface(r.connector, &IID_IComponentConnector2, (void **)&connector2)))
            {
                HRESULT binding_hr = IComponentConnector2_GetBindingConnector(connector2, id, objects[object_depth - 1], &binding_connector);
                TRACE("XBF binding connector id %u result %#lx connector %p\n", id, binding_hr, binding_connector);
                if (binding_connector)
                {
                    if (component && object_depth == 1 && !result)
                    {
                        IWeakReferenceSource *source = NULL; IWeakReference *weak = NULL; IInspectable *ui = NULL;
                        HRESULT weak_hr = IComponentConnector_QueryInterface(binding_connector, &IID_IWeakReferenceSource, (void **)&source);
                        if (SUCCEEDED(weak_hr)) weak_hr = IWeakReferenceSource_GetWeakReference(source, &weak);
                        if (source) IWeakReferenceSource_Release(source);
                        if (SUCCEEDED(weak_hr) && SUCCEEDED(IInspectable_QueryInterface(component, &xaml_iid_ui_element, (void **)&ui)))
                        {
                            struct xaml_element *element = xaml_element_from_interface(ui);
                            if (element) { if (element->xbf_binding_connector) IWeakReference_Release(element->xbf_binding_connector); element->xbf_binding_connector = weak; weak = NULL; }
                            IInspectable_Release(ui);
                        }
                        TRACE("cached binding connector weak reference result %#lx\n", weak_hr);
                        if (weak) IWeakReference_Release(weak);
                    }
                    if (scope_connector) IComponentConnector_Release(scope_connector);
                    scope_connector = binding_connector;
                    frame.connector = scope_connector;
                }
                IComponentConnector2_Release(connector2);
                if (FAILED(binding_hr) && binding_hr != E_NOINTERFACE && binding_hr != E_NOTIMPL) hr = binding_hr;
            }
            if (SUCCEEDED(hr) && scope_connector)
            {
                HRESULT binding_hr = IComponentConnector_Connect(scope_connector, id, objects[object_depth - 1]);
                TRACE("XBF binding connect id %u result %#lx\n", id, binding_hr);
                if (FAILED(binding_hr)) hr = binding_hr;
            }
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x0d)
        {
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr))
            {
                TRACE("XBF name %s object %p\n", debugstr_hstring(text), objects[object_depth - 1]);
                hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFrameworkElement, (void **)&framework);
                if (hr == E_NOINTERFACE && result && resource && component)
                    hr = xaml_register_name(component, text, objects[object_depth - 1]);
                else if (hr == E_NOINTERFACE && object_depth > 1 && collection_depth)
                    hr = xaml_register_name((deferred_scope || (result && resource)) ? component : objects[0], text, objects[object_depth - 1]);
                else if (SUCCEEDED(hr))
                {
                    hr = IFrameworkElement_put_Name(framework, text);
                    if (SUCCEEDED(hr) && (!deferred_scope || object_depth > 1))
                        hr = xaml_register_name((deferred_scope || (result && resource)) ? component : objects[0], text, objects[object_depth - 1]);
                }
            }
            if (framework) { IFrameworkElement_Release(framework); framework = NULL; }
            if (property) { IPropertyValue_Release(property); property = NULL; }
            WindowsDeleteString(text); text = NULL; IInspectable_Release(value); value = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x0e)
        {
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (SUCCEEDED(hr)) hr = set_uid(&r, objects[object_depth - 1], text);
            if (property) { IPropertyValue_Release(property); property = NULL; }
            WindowsDeleteString(text); text = NULL; IInspectable_Release(value); value = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && (op == 0x1a || op == 0x1b))
        {
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (r.node < r.end && r.data[r.node] == 6)
            {
                __x_ABI_CWine_CXaml_CXamlThickness thickness;
                float sides[4];
                if (r.end - r.node < 17) { hr = E_FAIL; break; }
                for (i = 0; i < 4; ++i) { get_u32(&r, r.node + 1 + i * 4, &encoded); memcpy(&sides[i], &encoded, sizeof(float)); }
                r.node += 17;
                thickness.left = sides[0]; thickness.top = sides[1]; thickness.right = sides[2]; thickness.bottom = sides[3];
                hr = xaml_box_thickness(thickness, &value);
                if (SUCCEEDED(hr)) hr = set_property(&r, index, objects[object_depth - 1], value);
                if (value) { IInspectable_Release(value); value = NULL; }
                if (FAILED(hr)) break;
                continue;
            }
            if (op == 0x1a && r.node < r.end && r.data[r.node] == 8)
            {
                if (r.end - r.node < 5) { hr = E_FAIL; break; }
                color.b = r.data[r.node + 1]; color.g = r.data[r.node + 2]; color.r = r.data[r.node + 3]; color.a = r.data[r.node + 4]; r.node += 5;
                hr = xaml_box_color(color, &value);
                if (SUCCEEDED(hr)) hr = set_property(&r, index, objects[object_depth - 1], value);
                if (value) { IInspectable_Release(value); value = NULL; }
                if (FAILED(hr)) break;
                continue;
            }
            if (op == 0x1b && r.node < r.end && r.data[r.node] == 8)
            {
                HSTRING owner_name, property;
                if (r.end - r.node < 5) { hr = E_FAIL; break; }
                if (FAILED(hr = property_name(&r, index, &owner_name, &property))) break;
                if (wcscmp(WindowsGetStringRawBuffer(property, NULL), L"Background")) hr = E_NOTIMPL;
                WindowsDeleteString(owner_name); WindowsDeleteString(property);
                if (FAILED(hr)) break;
                color.b = r.data[r.node + 1]; color.g = r.data[r.node + 2]; color.r = r.data[r.node + 3]; color.a = r.data[r.node + 4]; r.node += 5;
                if (FAILED(hr = xaml_create_solid_color_brush(color, &value))) break;
                hr = set_property(&r, index, objects[object_depth - 1], value);
                IInspectable_Release(value); value = NULL;
                if (FAILED(hr)) break;
                continue;
            }
            if (r.node < r.end && r.data[r.node] == 7)
            {
                if (r.end - r.node < 9 || !get_u32(&r, r.node + 1, &unit) || !get_u32(&r, r.node + 5, &encoded)) { hr = E_FAIL; break; }
                r.node += 9; memcpy(&scalar, &encoded, sizeof(scalar)); grid_length.value = scalar; grid_length.unit = unit;
                hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IColumnDefinition, (void **)&column_definition);
                if (SUCCEEDED(hr)) { hr = IColumnDefinition_put_Width(column_definition, grid_length); IColumnDefinition_Release(column_definition); }
                else if (SUCCEEDED(hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IRowDefinition, (void **)&row_definition)))
                { hr = IRowDefinition_put_Height(row_definition, grid_length); IRowDefinition_Release(row_definition); }
                if (FAILED(hr)) break;
                continue;
            }
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = set_property(&r, index, objects[object_depth - 1], value);
            IInspectable_Release(value); value = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x13)
        {
            if (collection_depth == ARRAY_SIZE(collections) || r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (FAILED(hr = get_collection(&r, index, objects[object_depth - 1], &collections[collection_depth], &collection_types[collection_depth]))) break;
            collection_owners[collection_depth] = object_depth;
            ++collection_depth;
        }
        else if (started && op == 0x02)
        {
            if (!collection_depth) { hr = E_FAIL; break; }
            --collection_depth;
            IInspectable_Release(collections[collection_depth]);
            if (collection_types[collection_depth]) IXamlType_Release(collection_types[collection_depth]);
        }
        else if (started && resource && (op == 0x22 || op == 0x23) && !object_depth)
        {
            /* A dictionary entry can itself be a StaticResource or ThemeResource
             * expression. The next node belongs to the containing dictionary. */
            IInspectable *found = NULL;
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = lookup_scoped_resource(NULL, 0, application, resource_scope, value, &found);
            IInspectable_Release(value); value = NULL;
            if (SUCCEEDED(hr)) { objects[0] = found; object_depth = 1; completed = TRUE; }
            else if (found) IInspectable_Release(found);
            break;
        }
        else if (started && resource && op == 0x16 && !object_depth)
        {
            IPropertyValue *property = NULL;
            HSTRING literal = NULL;
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (FAILED(hr = type_name(&r, index, &text))) break;
            if (wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Windows.UI.Xaml.Media.FontFamily") &&
                wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Windows.UI.Xaml.CornerRadius")) hr = E_NOTIMPL;
            else if (SUCCEEDED(hr = get_property_value(&r, &value)))
            {
                hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
                if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &literal);
                if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Windows.UI.Xaml.Media.FontFamily"))
                    hr = xaml_create_xaml_font_family(literal, &objects[0]);
                else if (SUCCEEDED(hr))
                {
                    __x_ABI_CWine_CXaml_CXamlCornerRadius radius;
                    DOUBLE parts[4];
                    const WCHAR *start = WindowsGetStringRawBuffer(literal, NULL);
                    WCHAR *end;
                    unsigned int part_count = 0;
                    do
                    {
                        if (part_count == 4) { hr = E_INVALIDARG; break; }
                        parts[part_count] = wcstod(start, &end);
                        if (end == start || !isfinite(parts[part_count]) || parts[part_count] < 0) { hr = E_INVALIDARG; break; }
                        ++part_count;
                        if (!*end) break;
                        if (*end != ',') { hr = E_INVALIDARG; break; }
                        start = end + 1;
                    } while (TRUE);
                    if (SUCCEEDED(hr) && part_count != 1 && part_count != 4) hr = E_INVALIDARG;
                    if (SUCCEEDED(hr))
                    {
                        radius.top_left = parts[0]; radius.top_right = parts[part_count == 1 ? 0 : 1];
                        radius.bottom_right = parts[part_count == 1 ? 0 : 2]; radius.bottom_left = parts[part_count == 1 ? 0 : 3];
                        hr = xaml_box_corner_radius(radius, &objects[0]);
                    }
                }
                if (SUCCEEDED(hr)) object_depth = 1;
            }
            if (property) IPropertyValue_Release(property);
            if (value) { IInspectable_Release(value); value = NULL; }
            WindowsDeleteString(literal);
            WindowsDeleteString(text); text = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x15 && ((resource && !object_depth) || current_task >= 0))
        {
            IPropertyValueStatics *statics = NULL;
            IPropertyValue *boxed = NULL;
            HSTRING classid = NULL;
            const WCHAR *type;
            BYTE literal_kind;
            if (object_depth == ARRAY_SIZE(objects)) { hr = E_FAIL; break; }
            if (r.end - r.node < 3 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (FAILED(hr = type_name(&r, index, &text))) break;
            type = WindowsGetStringRawBuffer(text, NULL);
            literal_kind = r.data[r.node];
            TRACE("XBF resource literal %s kind %#x\n", debugstr_hstring(text), literal_kind);
            if (!wcscmp(type, L"Windows.UI.Color") && literal_kind == 8)
            {
                if (r.end - r.node < 5) hr = E_FAIL;
                else
                {
                    color.b = r.data[r.node + 1]; color.g = r.data[r.node + 2];
                    color.r = r.data[r.node + 3]; color.a = r.data[r.node + 4]; r.node += 5;
                    hr = xaml_box_color(color, &value);
                    if (SUCCEEDED(hr)) { objects[object_depth++] = value; value = NULL; }
                }
            }
            else if (!wcscmp(type, L"Windows.UI.Xaml.Thickness") && literal_kind == 6)
            {
                __x_ABI_CWine_CXaml_CXamlThickness thickness;
                float sides[4];
                if (r.end - r.node < 17) hr = E_FAIL;
                else
                {
                    for (i = 0; i < 4; ++i) { get_u32(&r, r.node + 1 + i * 4, &encoded); memcpy(&sides[i], &encoded, sizeof(float)); }
                    thickness.left = sides[0]; thickness.top = sides[1]; thickness.right = sides[2]; thickness.bottom = sides[3];
                    r.node += 17;
                    hr = xaml_box_thickness(thickness, &value);
                    if (SUCCEEDED(hr)) { objects[object_depth++] = value; value = NULL; }
                }
            }
            else if ((!wcscmp(type, L"Windows.UI.Xaml.GridLength") && literal_kind == 7) ||
                (!wcscmp(type, L"Windows.Foundation.Double") && literal_kind == 3) ||
                (!wcscmp(type, L"Windows.Foundation.Single") && literal_kind == 3) ||
                (!wcscmp(type, L"Windows.Foundation.Int32") && (literal_kind == 4 || literal_kind == 11)) ||
                (!wcscmp(type, L"Windows.Foundation.Boolean") && (literal_kind == 1 || literal_kind == 2)) ||
                (!wcscmp(type, L"Windows.Foundation.String") && (literal_kind == 5 || literal_kind == 9 || literal_kind == 10)))
            {
                BOOL make_double = !wcscmp(type, L"Windows.Foundation.Double");
                hr = get_property_value(&r, &value);
                if (SUCCEEDED(hr) && make_double)
                {
                    hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&boxed);
                    if (SUCCEEDED(hr)) hr = IPropertyValue_GetSingle(boxed, &scalar);
                    if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                            ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid);
                    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
                    if (SUCCEEDED(hr)) { IInspectable_Release(value); value = NULL; hr = IPropertyValueStatics_CreateDouble(statics, scalar, &value); }
                    if (statics) IPropertyValueStatics_Release(statics);
                    if (boxed) IPropertyValue_Release(boxed);
                    WindowsDeleteString(classid);
                }
                if (SUCCEEDED(hr)) { objects[object_depth++] = value; value = NULL; }
            }
            else hr = E_NOTIMPL;
            WindowsDeleteString(text); text = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && (op == 0x14 || op == 0x17))
        {
            if (object_depth == ARRAY_SIZE(objects) || r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (FAILED(hr = type_name(&r, index, &text))) break;
            TRACE("XBF object %s\n", debugstr_hstring(text));
            if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Windows.UI.Xaml.Internal.DeferredElement"))
            {
                hr = xaml_deferred_create(&objects[object_depth]);
            }
            else if (!wcscmp(WindowsGetStringRawBuffer(text, NULL), L"Windows.UI.Xaml.Data.TemplateBinding"))
                hr = xaml_template_binding_create(&objects[object_depth]);
            else
            {
                hr = r.metadata ? IXamlMetadataProvider_GetXamlTypeByFullName(r.metadata, text, &object_type) : E_NOTIMPL;
                if (SUCCEEDED(hr) && object_type) hr = IXamlType_ActivateInstance(object_type, &objects[object_depth]);
                else hr = E_NOTIMPL;
                if (SUCCEEDED(hr) && !objects[object_depth]) hr = E_NOTIMPL;
                if (hr == E_NOTIMPL)
                {
                    HRESULT activation_hr = RoActivateInstance(text, &objects[object_depth]);
                    /* A metadata provider may recognize an application type
                     * even when it is not an independently registered WinRT
                     * class. Preserve its failure in that case. */
                    if (activation_hr != REGDB_E_CLASSNOTREG || !object_type) hr = activation_hr;
                }
            }
            TRACE("XBF activation %s result %#lx object %p\n", debugstr_hstring(text), hr, objects[object_depth]);
            WindowsDeleteString(text); text = NULL;
            if (object_type) { IXamlType_Release(object_type); object_type = NULL; }
            if (FAILED(hr)) break;
            if (!objects[object_depth]) { hr = E_FAIL; break; }
            ++object_depth;
        }
        else if (started && op == 0x21)
        {
            if (object_depth <= 1)
            {
                for (i = 0; i < task_count && tasks[i].state == 2; ++i) ;
                if (object_depth == 1 && (resource || r.node == r.end) && !collection_depth && i == task_count && !incomplete)
                { completed = TRUE; hr = S_OK; }
                else { TRACE("XBF end blocked depth %u collections %u tasks %u incomplete %u node %Iu end %Iu\n", object_depth, collection_depth, task_count, incomplete, r.node, r.end); hr = E_NOTIMPL; }
                break;
            }
        }
        else if (started && op == 0x1f)
        {
            HSTRING target_owner = NULL, target_name = NULL, source_owner = NULL, source_name = NULL;
            if (r.end - r.node < 4 || !get_u16(&r, r.node, &index) || !get_u16(&r, r.node + 2, &type_index)) { hr = E_FAIL; break; }
            r.node += 4;
            hr = property_name(&r, index, &target_owner, &target_name);
            if (SUCCEEDED(hr)) hr = property_name(&r, type_index, &source_owner, &source_name);
            if (SUCCEEDED(hr)) TRACE("template binding %s.%s <- %s.%s\n", debugstr_hstring(target_owner), debugstr_hstring(target_name),
                    debugstr_hstring(source_owner), debugstr_hstring(source_name));
            if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.ContentPresenter") &&
                (!wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") ||
                 !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.ContentControl")))
                hr = xaml_content_presenter_bind(objects[object_depth - 1], r.root, target_name, source_name);
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.FontIcon") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Glyph") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
                !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"Tag"))
            {
                IFrameworkElement *element = NULL; IFontIcon *icon = NULL;
                IInspectable *tag = NULL; IPropertyValue *boxed = NULL; HSTRING glyph = NULL;
                hr = IInspectable_QueryInterface(r.root, &IID_IFrameworkElement, (void **)&element);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFontIcon, (void **)&icon);
                if (SUCCEEDED(hr)) hr = IFrameworkElement_get_Tag(element, &tag);
                if (SUCCEEDED(hr) && tag) hr = IInspectable_QueryInterface(tag, &IID_IPropertyValue, (void **)&boxed);
                if (SUCCEEDED(hr) && boxed) hr = IPropertyValue_GetString(boxed, &glyph);
                if (SUCCEEDED(hr)) hr = IFontIcon_put_Glyph(icon, glyph);
                WindowsDeleteString(glyph); if (boxed) IPropertyValue_Release(boxed); if (tag) IInspectable_Release(tag);
                if (icon) IFontIcon_Release(icon); if (element) IFrameworkElement_Release(element);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.FontIcon") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"FontSize") &&
                !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"FontSize"))
            {
                IControl *control = NULL; IFontIcon *icon = NULL; DOUBLE size;
                hr = IInspectable_QueryInterface(r.root, &IID_IControl, (void **)&control);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFontIcon, (void **)&icon);
                if (SUCCEEDED(hr)) hr = IControl_get_FontSize(control, &size);
                if (SUCCEEDED(hr)) hr = IFontIcon_put_FontSize(icon, size);
                if (icon) IFontIcon_Release(icon); if (control) IControl_Release(control);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Margin") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"Padding"))
            {
                IControl *control = NULL; IFrameworkElement *element = NULL; __x_ABI_CWine_CXaml_CXamlThickness margin;
                hr = IInspectable_QueryInterface(r.root, &IID_IControl, (void **)&control);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFrameworkElement, (void **)&element);
                if (SUCCEEDED(hr)) hr = IControl_get_Padding(control, &margin);
                if (SUCCEEDED(hr)) hr = IFrameworkElement_put_Margin(element, margin);
                if (element) IFrameworkElement_Release(element); if (control) IControl_Release(control);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), WindowsGetStringRawBuffer(source_name, NULL)) &&
                (!wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"HorizontalAlignment") || !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalAlignment")))
            {
                IFrameworkElement *source = NULL, *target = NULL; INT32 alignment;
                BOOL horizontal = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"HorizontalAlignment");
                hr = IInspectable_QueryInterface(r.root, &IID_IFrameworkElement, (void **)&source);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFrameworkElement, (void **)&target);
                if (SUCCEEDED(hr)) hr = horizontal ? IFrameworkElement_get_HorizontalAlignment(source, &alignment) : IFrameworkElement_get_VerticalAlignment(source, &alignment);
                if (SUCCEEDED(hr)) hr = horizontal ? IFrameworkElement_put_HorizontalAlignment(target, alignment) : IFrameworkElement_put_VerticalAlignment(target, alignment);
                if (target) IFrameworkElement_Release(target); if (source) IFrameworkElement_Release(source);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.Panel") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Background") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"Background"))
                hr = xaml_grid_bind_background(objects[object_depth - 1], r.root);
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"TextAlignment") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"HorizontalContentAlignment"))
            {
                IControl *control = NULL; ITextBlock *block = NULL; INT32 alignment;
                hr = IInspectable_QueryInterface(r.root, &IID_IControl, (void **)&control);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_ITextBlock, (void **)&block);
                if (SUCCEEDED(hr)) hr = IControl_get_HorizontalContentAlignment(control, &alignment);
                if (SUCCEEDED(hr)) hr = ITextBlock_put_TextAlignment(block, alignment == 1 ? 0 : alignment == 2 ? 2 : 1);
                if (block) ITextBlock_Release(block); if (control) IControl_Release(control);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), WindowsGetStringRawBuffer(source_name, NULL)))
            {
                IControl *control = NULL; ITextBlock *block = NULL; IInspectable *object = NULL;
                DOUBLE font_size; __x_ABI_CWine_CXaml_CXamlFontWeight weight;
                const WCHAR *member = WindowsGetStringRawBuffer(target_name, NULL);
                hr = IInspectable_QueryInterface(r.root, &IID_IControl, (void **)&control);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_ITextBlock, (void **)&block);
                if (SUCCEEDED(hr) && !wcscmp(member, L"Foreground"))
                { hr = IControl_get_Foreground(control, &object); if (SUCCEEDED(hr)) hr = ITextBlock_put_Foreground(block, object); }
                else if (SUCCEEDED(hr) && !wcscmp(member, L"FontFamily"))
                { hr = IControl_get_FontFamily(control, &object); if (SUCCEEDED(hr)) hr = ITextBlock_put_FontFamily(block, object); }
                else if (SUCCEEDED(hr) && !wcscmp(member, L"FontSize"))
                { hr = IControl_get_FontSize(control, &font_size); if (SUCCEEDED(hr)) hr = ITextBlock_put_FontSize(block, font_size); }
                else if (SUCCEEDED(hr) && !wcscmp(member, L"FontWeight"))
                { hr = IControl_get_FontWeight(control, &weight); if (SUCCEEDED(hr)) hr = ITextBlock_put_FontWeight(block, weight.weight); }
                else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
                if (object) IInspectable_Release(object); if (block) ITextBlock_Release(block); if (control) IControl_Release(control);
            }
            else if (SUCCEEDED(hr) && r.root && object_depth &&
                !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.FrameworkElement") &&
                (!wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalAlignment") ||
                 !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"HorizontalAlignment")) &&
                !wcscmp(WindowsGetStringRawBuffer(source_owner, NULL), L"Windows.UI.Xaml.Controls.Control") &&
                ((!wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalAlignment") &&
                  !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"VerticalContentAlignment")) ||
                 (!wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"HorizontalAlignment") &&
                  !wcscmp(WindowsGetStringRawBuffer(source_name, NULL), L"HorizontalContentAlignment"))))
            {
                IControl *control = NULL; IFrameworkElement *element = NULL; INT32 alignment;
                hr = IInspectable_QueryInterface(r.root, &IID_IControl, (void **)&control);
                if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IFrameworkElement, (void **)&element);
                if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalAlignment") ?
                    IControl_get_VerticalContentAlignment(control, &alignment) : IControl_get_HorizontalContentAlignment(control, &alignment);
                if (SUCCEEDED(hr)) hr = !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"VerticalAlignment") ?
                    IFrameworkElement_put_VerticalAlignment(element, alignment) : IFrameworkElement_put_HorizontalAlignment(element, alignment);
                if (element) IFrameworkElement_Release(element);
                if (control) IControl_Release(control);
            }
            else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
            WindowsDeleteString(target_owner); WindowsDeleteString(target_name);
            WindowsDeleteString(source_owner); WindowsDeleteString(source_name);
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x26)
        {
            UINT16 predicate, argument;
            HMODULE module;
            HRESULT (WINAPI *evaluate)(UINT16, const WCHAR *, BOOL *);
            BOOL matches;
            if (r.end - r.node < 4 || !get_u16(&r, r.node, &predicate) || !get_u16(&r, r.node + 2, &argument) || argument >= r.string_count) { hr = E_FAIL; break; }
            TRACE("conditional XAML predicate %#x argument %s\n", predicate, debugstr_hstring(r.strings[argument]));
            r.node += 4;
            module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll");
            evaluate = module ? (void *)GetProcAddress(module, "__wine_xbf_contract_predicate") : NULL;
            hr = evaluate ? evaluate(predicate, WindowsGetStringRawBuffer(r.strings[argument], NULL), &matches) : E_NOTIMPL;
            if (module) FreeLibrary(module);
            if (SUCCEEDED(hr) && !matches) hr = skip_conditional_nodes(&r);
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x27) continue;
        else if (started && op == 0x1d)
        {
            if (r.end - r.node < 4 || !get_u16(&r, r.node, &index) || !get_u16(&r, r.node + 2, &type_index)) { hr = E_FAIL; break; }
            r.node += 4;
            if (FAILED(hr = type_name(&r, type_index, &target_type.Name))) break;
            target_type.Kind = TypeKind_Metadata;
            hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IStyle, (void **)&style);
            if (SUCCEEDED(hr)) { hr = IStyle_put_TargetType(style, target_type); IStyle_Release(style); }
            else if (SUCCEEDED(hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IControlTemplate, (void **)&control_template)))
            { hr = IControlTemplate_put_TargetType(control_template, target_type); IControlTemplate_Release(control_template); }
            WindowsDeleteString(target_type.Name);
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x11)
        {
            UINT32 static_count, theme_count;
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (!get_varint(&r, &section) || !section_bounds(&r, section, &section_start, &section_end) ||
                !get_varint(&r, &static_count) || !get_varint(&r, &theme_count) ||
                static_count > (r.end - r.node) / 2 || theme_count > (r.end - r.node) / 2 - static_count)
            { hr = E_FAIL; break; }
            for (i = 0; i < static_count + theme_count; ++i)
            { if (!get_u16(&r, r.node, &index) || index >= r.string_count) break; r.node += 2; }
            if (i != static_count + theme_count) { hr = E_FAIL; break; }
            hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IControlTemplate, (void **)&control_template);
            if (SUCCEEDED(hr))
            {
                hr = xaml_control_template_set_xbf(control_template, r.data, r.size, section, static_count || theme_count);
                IControlTemplate_Release(control_template);
            }
            else
            {
                IItemsPanelTemplate *panel_template = NULL;
                hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IItemsPanelTemplate, (void **)&panel_template);
                if (SUCCEEDED(hr))
                { hr = xaml_items_panel_template_set_xbf(panel_template, component, r.data, r.size, section, static_count || theme_count); IItemsPanelTemplate_Release(panel_template); }
                else
                {
                    TRACE("XBF storing deferred data template\n");
                    hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IDataTemplate, (void **)&data_template);
                    if (SUCCEEDED(hr)) { hr = xaml_data_template_set_xbf(data_template, component, r.data, r.size, section, static_count || theme_count); IDataTemplate_Release(data_template); }
                }
            }
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x0a)
        {
            if (object_depth <= 1) { hr = E_FAIL; break; }
            if (xaml_deferred_is_unconfigured(objects[object_depth - 1])) incomplete = TRUE;
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = E_NOINTERFACE;
            if (!collection_depth || object_depth - 1 > collection_owners[collection_depth - 1])
                hr = IInspectable_QueryInterface(objects[object_depth - 2], &IID_IMap_IInspectable_IInspectable, (void **)&map);
            if (FAILED(hr) && collection_depth)
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IMap_IInspectable_IInspectable, (void **)&map);
            if (SUCCEEDED(hr)) { hr = IMap_IInspectable_IInspectable_Insert(map, value, objects[object_depth - 1], &replaced); IMap_IInspectable_IInspectable_Release(map); }
            IInspectable_Release(value); value = NULL;
            IInspectable_Release(objects[--object_depth]); objects[object_depth] = NULL;
            if (FAILED(hr)) break;
            if (current_task >= 0) tasks[current_task].state = 2;
            if (suspended_count)
            {
                --suspended_count; r.node = suspended[suspended_count].node; r.end = suspended[suspended_count].end;
                current_task = suspended[suspended_count].task;
            }
            else
            {
                for (i = 0; i < task_count && tasks[i].state; ++i) ;
                if (i < task_count) { current_task = i; tasks[i].state = 1; r.node = tasks[i].node; r.end = tasks[i].end; }
                else if (return_node) { r.node = return_node; r.end = return_end; return_node = 0; current_task = -1; }
            }
        }
        else if (started && (op == 0x08 || op == 0x09))
        {
            IResourceDictionaryVector *dictionary_vector = NULL;
            if (object_depth <= 1) { hr = E_FAIL; break; }
            if (!collection_depth)
            {
                IXamlType *collection_type = NULL;
                HSTRING class_name = NULL;
                if (op != 0x08) { hr = E_NOTIMPL; break; }
                if (!r.metadata) { hr = E_NOTIMPL; break; }
                hr = IInspectable_GetRuntimeClassName(objects[object_depth - 2], &class_name);
                if (SUCCEEDED(hr)) hr = IXamlMetadataProvider_GetXamlTypeByFullName(r.metadata, class_name, &collection_type);
                if (SUCCEEDED(hr) && !collection_type) hr = E_NOINTERFACE;
                if (SUCCEEDED(hr)) hr = IXamlType_AddToVector(collection_type, objects[object_depth - 2], objects[object_depth - 1]);
                TRACE("XBF append to collection object %s result %#lx\n", debugstr_hstring(class_name), hr);
                if (collection_type) IXamlType_Release(collection_type);
                WindowsDeleteString(class_name);
                if (FAILED(hr)) break;
                IInspectable_Release(objects[--object_depth]); objects[object_depth] = NULL;
                continue;
            }
            if (xaml_deferred_is_unconfigured(objects[object_depth - 1])) incomplete = TRUE;
            hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IResourceDictionaryVector, (void **)&dictionary_vector);
            if (SUCCEEDED(hr)) { hr = IResourceDictionaryVector_Append(dictionary_vector, objects[object_depth - 1]); IResourceDictionaryVector_Release(dictionary_vector); }
            /* An implicit style can belong to a nested dictionary even while an
             * enclosing collection remains active. */
            else if (op == 0x09 &&
                     ((object_depth - 1 > collection_owners[collection_depth - 1] &&
                       SUCCEEDED(IInspectable_QueryInterface(objects[object_depth - 2], &IID_IMap_IInspectable_IInspectable, (void **)&map))) ||
                      SUCCEEDED(IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IMap_IInspectable_IInspectable, (void **)&map))))
            {
                IStyle *implicit_style = NULL;
                IPropertyValueStatics *property_statics = NULL;
                HSTRING class_name = NULL;
                TypeName implicit_type = {0};
                hr = IInspectable_QueryInterface(objects[object_depth - 1], &IID_IStyle, (void **)&implicit_style);
                if (SUCCEEDED(hr)) hr = IStyle_get_TargetType(implicit_style, &implicit_type);
                if (SUCCEEDED(hr) && !implicit_type.Name) hr = E_INVALIDARG;
                if (SUCCEEDED(hr)) hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                        ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &class_name);
                if (SUCCEEDED(hr)) hr = RoGetActivationFactory(class_name, &IID_IPropertyValueStatics, (void **)&property_statics);
                if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateString(property_statics, implicit_type.Name, &value);
                if (SUCCEEDED(hr)) hr = IMap_IInspectable_IInspectable_Insert(map, value, objects[object_depth - 1], &replaced);
                if (value) { IInspectable_Release(value); value = NULL; }
                if (property_statics) IPropertyValueStatics_Release(property_statics);
                WindowsDeleteString(class_name); WindowsDeleteString(implicit_type.Name);
                if (implicit_style) IStyle_Release(implicit_style);
                IMap_IInspectable_IInspectable_Release(map); map = NULL;
            }
            else
            {
                hr = IInspectable_QueryInterface(objects[object_depth - 2], &IID_ITransitionVector, (void **)&transition_vector);
                if (SUCCEEDED(hr)) { hr = ITransitionVector_Append(transition_vector, objects[object_depth - 1]); ITransitionVector_Release(transition_vector); }
                else hr = xaml_grid_add_definition(collections[collection_depth - 1], objects[object_depth - 1]);
            }
            if (hr == E_NOINTERFACE)
            {
                IMenuFlyoutItemVector *items;
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IMenuFlyoutItemVector, (void **)&items);
                if (SUCCEEDED(hr)) { hr = IMenuFlyoutItemVector_Append(items, objects[object_depth - 1]); IMenuFlyoutItemVector_Release(items); }
            }
            if (hr == E_NOINTERFACE)
            {
                ITimelineVector *timelines;
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_ITimelineVector, (void **)&timelines);
                if (SUCCEEDED(hr)) { hr = ITimelineVector_Append(timelines, objects[object_depth - 1]); ITimelineVector_Release(timelines); }
            }
            if (hr == E_NOINTERFACE)
            {
                IDoubleKeyFrameVector *frames;
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IDoubleKeyFrameVector, (void **)&frames);
                if (SUCCEEDED(hr)) { hr = IDoubleKeyFrameVector_Append(frames, objects[object_depth - 1]); IDoubleKeyFrameVector_Release(frames); }
            }
            if (hr == E_NOINTERFACE)
            {
                IKeyboardAcceleratorVector *accelerators;
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IKeyboardAcceleratorVector, (void **)&accelerators);
                if (SUCCEEDED(hr)) { hr = IKeyboardAcceleratorVector_Append(accelerators, objects[object_depth - 1]); IKeyboardAcceleratorVector_Release(accelerators); }
            }
            if (hr == E_NOINTERFACE)
            {
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IGradientStopVector, (void **)&stop_vector);
                if (SUCCEEDED(hr)) { hr = IGradientStopVector_Append(stop_vector, objects[object_depth - 1]); IGradientStopVector_Release(stop_vector); }
            }
            if (hr == E_NOINTERFACE)
            {
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IElementVector, (void **)&element_vector);
                if (SUCCEEDED(hr))
                {
                    hr = IInspectable_QueryInterface(objects[object_depth - 1], &xaml_iid_ui_element, (void **)&value);
                    if (SUCCEEDED(hr)) { hr = IElementVector_Append(element_vector, value); IInspectable_Release(value); value = NULL; }
                    IElementVector_Release(element_vector);
                }
            }
            if (FAILED(hr)) break;
            IInspectable_Release(objects[--object_depth]); objects[object_depth] = NULL;
        }
        else if (started && (op == 0x07 || op == 0x20))
        {
            if (object_depth <= 1 || r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            if (xaml_deferred_is_unconfigured(objects[object_depth - 1])) incomplete = TRUE;
            r.node += 2;
            value = objects[object_depth - 1]; IInspectable_AddRef(value);
            if (op == 0x20 && SUCCEEDED(IInspectable_QueryInterface(value, &IID_IMarkupExtensionOverrides, (void **)&markup)))
            {
                IInspectable_Release(value); value = NULL;
                hr = IMarkupExtensionOverrides_ProvideValue(markup, &value); IMarkupExtensionOverrides_Release(markup);
                if (FAILED(hr)) break;
            }
            if (op == 0x20 && r.root)
            {
                IXamlTemplateBinding *template_binding = NULL;
                if (SUCCEEDED(IInspectable_QueryInterface(value, &IID_IXamlTemplateBinding, (void **)&template_binding)))
                {
                    IInspectable *binding_object = NULL, *path = NULL, *ui = NULL, *resolved = NULL;
                    IXamlBinding *binding = NULL; HSTRING source_name = NULL, target_owner = NULL, target_name = NULL; struct xaml_element *element;
                    hr = IXamlTemplateBinding_get_Property(template_binding, &source_name);
                    if (SUCCEEDED(hr)) hr = xaml_create_property_path(source_name, &path);
                    if (SUCCEEDED(hr)) hr = IActivationFactory_ActivateInstance(xaml_binding_factory, &binding_object);
                    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(binding_object, &IID_IXamlBinding, (void **)&binding);
                    if (SUCCEEDED(hr)) hr = xaml_binding_set_weak_source(binding, r.root);
                    if (SUCCEEDED(hr)) hr = IXamlBinding_put_Path(binding, path);
                    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(objects[object_depth - 2], &xaml_iid_ui_element, (void **)&ui);
                    element = SUCCEEDED(hr) ? xaml_element_from_interface(ui) : NULL;
                    if (SUCCEEDED(hr) && !element) hr = E_NOINTERFACE;
                    if (SUCCEEDED(hr)) hr = xaml_binding_resolve(element, binding, &resolved);
                    TRACE("template binding object source %s result %#lx value %p\n", debugstr_hstring(source_name), hr, resolved);
                    if (SUCCEEDED(hr)) hr = property_name(&r, index, &target_owner, &target_name);
                    if (SUCCEEDED(hr) && !wcscmp(WindowsGetStringRawBuffer(target_owner, NULL), L"Windows.UI.Xaml.Controls.TextBlock") &&
                        !wcscmp(WindowsGetStringRawBuffer(target_name, NULL), L"Text"))
                    { if (element->text_binding) IXamlBinding_Release(element->text_binding); element->text_binding = binding; IXamlBinding_AddRef(binding); }
                    if (SUCCEEDED(hr)) { IInspectable_Release(value); value = resolved; resolved = NULL; }
                    if (resolved) IInspectable_Release(resolved); if (ui) IInspectable_Release(ui);
                    if (binding) IXamlBinding_Release(binding); if (binding_object) IInspectable_Release(binding_object);
                    if (path) IInspectable_Release(path); WindowsDeleteString(source_name); WindowsDeleteString(target_owner); WindowsDeleteString(target_name); IXamlTemplateBinding_Release(template_binding);
                    if (FAILED(hr)) { IInspectable_Release(value); value = NULL; break; }
                }
            }
            hr = set_property(&r, index, objects[object_depth - 2], value);
            if (value) IInspectable_Release(value); value = NULL;
            if (FAILED(hr)) break;
            IInspectable_Release(objects[--object_depth]); objects[object_depth] = NULL;
        }
        else if (started && op == 0x24)
        {
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            hr = get_property_value(&r, &value);
            if (SUCCEEDED(hr))
            {
                IInspectable *found = NULL;
                hr = lookup_scoped_resource(objects, object_depth, application, resource_scope, value, &found);
                if (SUCCEEDED(hr)) hr = set_property(&r, index, objects[object_depth - 1], found);
                if (found) IInspectable_Release(found);
            }
            if (value) { IInspectable_Release(value); value = NULL; }
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x1e)
        {
            INT32 comparison;
            if (r.end - r.node < 2 || !get_u16(&r, r.node, &index)) { hr = E_FAIL; break; }
            r.node += 2;
            if (FAILED(hr = get_property_value(&r, &value))) break;
            hr = IInspectable_QueryInterface(value, &IID_IPropertyValue, (void **)&property);
            if (SUCCEEDED(hr)) hr = IPropertyValue_GetString(property, &text);
            if (property) { IPropertyValue_Release(property); property = NULL; }
            if (SUCCEEDED(hr) && collection_depth)
            {
                hr = IInspectable_QueryInterface(collections[collection_depth - 1], &IID_IMap_IInspectable_IInspectable, (void **)&map);
                if (SUCCEEDED(hr)) { IInspectable *found = NULL; hr = IMap_IInspectable_IInspectable_Lookup(map, value, &found); IMap_IInspectable_IInspectable_Release(map); if (SUCCEEDED(hr)) { hr = set_property(&r, index, objects[object_depth - 1], found); if (found) IInspectable_Release(found); } }
                else if (hr == E_NOINTERFACE) hr = E_BOUNDS;
            }
            else if (SUCCEEDED(hr)) hr = E_NOTIMPL;
            if (hr == E_BOUNDS && return_node)
            {
                for (i = 0; i < task_count; ++i)
                    if (SUCCEEDED(WindowsCompareStringOrdinal(r.strings[tasks[i].key], text, &comparison)) && !comparison) break;
                if (i == task_count) hr = E_BOUNDS;
                else if (tasks[i].state || suspended_count == ARRAY_SIZE(suspended)) hr = E_FAIL;
                else
                {
                    suspended[suspended_count].node = op_node; suspended[suspended_count].end = r.end;
                    suspended[suspended_count++].task = current_task;
                    current_task = i; tasks[i].state = 1; r.node = tasks[i].node; r.end = tasks[i].end; hr = S_OK;
                }
            }
            if (hr == E_BOUNDS || hr == E_NOTIMPL)
            {
                IInspectable *found = NULL;
                hr = lookup_scoped_resource(objects, object_depth, application, resource_scope, value, &found);
                if (SUCCEEDED(hr)) hr = set_property(&r, index, objects[object_depth - 1], found);
                if (found) IInspectable_Release(found);
            }
            WindowsDeleteString(text); text = NULL; IInspectable_Release(value); value = NULL;
            if (FAILED(hr)) break;
        }
        else if (started && op == 0x0f)
        {
            /* These deferred constructs must be evaluated before a template is usable. */
            if (!get_varint(&r, &section) || r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index) { hr = E_FAIL; break; }
            r.node += 2;
            if (!get_varint(&r, &kind) || !section_bounds(&r, section, &section_start, &section_end)) { hr = E_FAIL; break; }
            TRACE("XBF deferred kind %u section %u node %Iu\n", kind, section, op_node);
            if (kind == 2 || kind == 8)
            {
                if (FAILED(hr = read_inline_style(&r, objects[object_depth - 1], section, objects, object_depth, application, resource_scope))) break;
                continue;
            }
            if (result && kind != 5 && kind != 10) { hr = E_NOTIMPL; break; }
            if (kind == 5)
            {
                SIZE_T metadata_offset = r.node;
                if (!collection_depth || !read_visual_state_metadata(&r)) { hr = E_FAIL; break; }
                hr = xaml_grid_set_visual_states(collections[collection_depth - 1], r.data, r.size, section, metadata_offset);
                if (FAILED(hr)) break;
                if (r.connector || result)
                {
                    IInspectable *groups = NULL;
                    hr = xaml_xbf_connect_named_states(r.data, r.size, section, metadata_offset,
                            deferred_scope ? component : objects[0], r.connector, &groups);
                    TRACE("XBF connect visual states result %#lx\n", hr);
                    if (SUCCEEDED(hr)) hr = xaml_grid_set_named_groups(collections[collection_depth - 1], groups);
                    if (groups) IInspectable_Release(groups);
                    if (SUCCEEDED(hr))
                        hr = xaml_grid_set_adaptive_states(collections[collection_depth - 1], r.data, r.size, section, metadata_offset,
                                deferred_scope ? component : objects[0], application, r.connector);
                    TRACE("XBF adaptive states result %#lx\n", hr);
                    if (SUCCEEDED(hr))
                    {
                        HRESULT validation = xaml_grid_validate_visual_states(collections[collection_depth - 1]);
                        TRACE("XBF validate visual states result %#lx\n", validation);
                        /* Individual states are applied on demand. An unsupported
                         * setter must fail when that state is requested, not while
                         * unrelated states and the rest of the view are loaded. */
                        if (validation != E_NOTIMPL && validation != HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)) hr = validation;
                    }
                    if (hr == E_NOTIMPL || hr == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)) { TRACE("XBF visual state support incomplete\n"); incomplete = TRUE; hr = S_OK; }
                    if (FAILED(hr)) break;
                }
                else incomplete = TRUE;
                TRACE("deferred visual states at %Iu (section %u)\n", metadata_offset, section);
                continue;
            }
            if (kind == 371 || kind == 7)
            {
                IInspectable *dictionary = collection_depth ? collections[collection_depth - 1] : objects[object_depth - 1];
                UINT32 group, j, item_count, section_offset;
                /* Keyed resources followed by implicit styles, each indexed by name and section offset. */
                for (group = 0; group < 2 && SUCCEEDED(hr); ++group)
                {
                    if (!get_varint(&r, &item_count) || item_count > ARRAY_SIZE(tasks)) { hr = E_FAIL; break; }
                    for (j = 0; j < item_count; ++j)
                    {
                        if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count)
                        { hr = E_FAIL; break; }
                        r.node += 2;
                        if (!get_varint(&r, &section_offset) || section_offset >= section_end - section_start)
                        { hr = E_FAIL; break; }
                        hr = xaml_resource_dictionary_defer(dictionary, component, r.data, r.size,
                                r.strings[index], section_start + section_offset, section_end);
                        if (FAILED(hr)) break;
                    }
                    if (!group && SUCCEEDED(hr))
                    {
                        if (!get_varint(&r, &item_count) || item_count > (r.end - r.node) / 2)
                        { hr = E_FAIL; break; }
                        for (j = 0; j < item_count; ++j)
                        {
                            if (!get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; break; }
                            r.node += 2;
                            hr = realize_named_resource(dictionary, r.strings[index]);
                            if (FAILED(hr)) break;
                        }
                    }
                }
                if (FAILED(hr)) break;
                if (kind == 371 && (!get_varint(&r, &count) || count)) { hr = E_NOTIMPL; break; }
                if (!get_varint(&r, &count) || count > (r.end - r.node) / 2) { hr = E_FAIL; break; }
                for (i = 0; i < count; ++i)
                {
                    if (!get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; break; }
                    r.node += 2;
                    hr = realize_named_resource(dictionary, r.strings[index]);
                    if (FAILED(hr)) break;
                }
                if (FAILED(hr)) break;
                continue;
            }
            if (kind == 9)
            {
                BYTE realize;
                if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; break; }
                r.node += 2;
                if (!get_varint(&r, &count) || count > 4096) { hr = E_FAIL; break; }
                if (count) { TRACE("XBF deferred element has %u layout properties\n", count); incomplete = TRUE; } /* Non-deferred layout properties are not applied yet. */
                /* These values are also present in the deferred section.  Read
                 * them here to advance past the placeholder metadata; the
                 * section applies them when the element is realized. */
                for (i = 0; i < count; ++i)
                {
                    UINT16 property_index;
                    HSTRING owner = NULL, name = NULL;
                    IInspectable *property_value = NULL;
                    if (r.end - r.node < 2 || !get_u16(&r, r.node, &property_index)) { hr = E_FAIL; break; }
                    r.node += 2;
                    hr = property_name(&r, property_index, &owner, &name);
                    if (SUCCEEDED(hr)) hr = get_property_value(&r, &property_value);
                    WindowsDeleteString(owner); WindowsDeleteString(name);
                    if (property_value) IInspectable_Release(property_value);
                    if (FAILED(hr)) break;
                }
                if (FAILED(hr)) break;
                if (r.node >= r.end || ((realize = r.data[r.node++]) != 1 && realize != 2)) { hr = E_FAIL; break; }
                if (realize == 2) { TRACE("XBF deferred element requires eager realization\n"); incomplete = TRUE; } /* Eager realization requires attachment first. */
                if (section_end - section_start < 3 || r.data[section_start] != 0x14 ||
                    !get_u16(&r, section_start + 1, &type_index)) { hr = E_FAIL; break; }
                if (FAILED(hr = type_name(&r, type_index, &text))) break;
                WindowsDeleteString(text); text = NULL;
                hr = xaml_deferred_set(objects[object_depth - 1], r.data, r.size, section, r.strings[index]);
                if (SUCCEEDED(hr)) hr = xaml_register_name(deferred_scope ? component : objects[0], r.strings[index], objects[object_depth - 1]);
                if (FAILED(hr)) break;
                TRACE("deferred element %s (section %u)\n", debugstr_hstring(r.strings[index]), section);
                continue;
            }
            if (return_node || kind != 10 || !get_varint(&r, &count)) { hr = E_NOTIMPL; break; }
            TRACE("XBF resource tasks %u capacity %Iu\n", count, ARRAY_SIZE(tasks));
            if (count > ARRAY_SIZE(tasks)) { hr = E_NOTIMPL; break; }
            task_count = count;
            for (i = 0; i < count; ++i)
            {
                if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count) { TRACE("invalid resource task %u index %#x strings %u node %Iu\n", i, index, r.string_count, r.node); hr = E_FAIL; break; }
                r.node += 2;
                if (!get_varint(&r, &offset) || offset >= section_end - section_start) { TRACE("invalid resource task %u offset %u section size %Iu\n", i, offset, section_end - section_start); hr = E_FAIL; break; }
                tasks[i].key = index; tasks[i].node = section_start + offset; tasks[i].end = section_end; tasks[i].state = 0;
            }
            if (FAILED(hr)) break;
            if (!get_varint(&r, &count) || count > (r.end - r.node) / 2) { TRACE("invalid named resource count %u\n", count); hr = E_FAIL; break; }
            if (count > ARRAY_SIZE(named_resources)) { hr = E_NOTIMPL; break; }
            TRACE("XBF named resources count %u\n", count);
            named_resource_count = count;
            for (i = 0; i < count; ++i)
            {
                if (!get_u16(&r, r.node, &named_resources[i]) || named_resources[i] >= r.string_count) { TRACE("invalid named resource %u index %#x strings %u\n", i, named_resources[i], r.string_count); hr = E_FAIL; break; }
                r.node += 2;
            }
            if (FAILED(hr)) break;
            if (!get_varint(&r, &count) || count) { TRACE("XBF resource metadata first count %u\n", count); hr = E_NOTIMPL; break; }
            {
                struct conditional_task { UINT16 key; UINT32 offset; BOOL seen, matches; } candidates[256];
                UINT32 candidate_count = 0, group, j, k, tokens, token, predicate_count;
                HRESULT (WINAPI *evaluate)(UINT16, const WCHAR *, BOOL *);
                HMODULE module = NULL;
                for (group = 0; group < 2 && SUCCEEDED(hr); ++group)
                {
                    if (!get_varint(&r, &count) || count > 4096) { hr = E_FAIL; break; }
                    for (j = 0; j < count && SUCCEEDED(hr); ++j)
                    {
                        if (r.end - r.node < 2 || !get_u16(&r, r.node, &index) || index >= r.string_count) { hr = E_FAIL; break; }
                        r.node += 2;
                        if (!get_varint(&r, &tokens) || tokens > ARRAY_SIZE(candidates) - candidate_count) { hr = E_FAIL; break; }
                        if (group && tokens) { hr = E_NOTIMPL; break; } /* Implicit conditional keys need type keys. */
                        while (tokens--)
                        {
                            if (!get_varint(&r, &token) || token >= section_end - section_start) { hr = E_FAIL; break; }
                            candidates[candidate_count++] = (struct conditional_task){index, token, FALSE, TRUE};
                        }
                    }
                }
                if (SUCCEEDED(hr) && (!get_varint(&r, &count) || count > 4096)) hr = E_FAIL;
                if (SUCCEEDED(hr) && candidate_count)
                {
                    module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll");
                    evaluate = module ? (void *)GetProcAddress(module, "__wine_xbf_contract_predicate") : NULL;
                    if (!evaluate) hr = E_NOTIMPL;
                }
                else evaluate = NULL;
                for (j = 0; j < count && SUCCEEDED(hr); ++j)
                {
                    if (!get_varint(&r, &token) || !get_varint(&r, &predicate_count) || predicate_count > 128) { hr = E_FAIL; break; }
                    for (k = 0; k < predicate_count; ++k)
                    {
                        UINT16 predicate, argument;
                        UINT32 c;
                        BOOL matches;
                        if (r.end - r.node < 4 || !get_u16(&r, r.node, &predicate) || !get_u16(&r, r.node + 2, &argument) || argument >= r.string_count) { hr = E_FAIL; break; }
                        r.node += 4;
                        for (c = 0; c < candidate_count; ++c) if (candidates[c].offset == token)
                        {
                            if (FAILED(hr = evaluate(predicate, WindowsGetStringRawBuffer(r.strings[argument], NULL), &matches))) break;
                            candidates[c].seen = TRUE; candidates[c].matches &= matches;
                        }
                    }
                }
                if (module) FreeLibrary(module);
                for (j = 0; j < candidate_count && SUCCEEDED(hr); ++j)
                {
                    if (!candidates[j].seen) { hr = E_NOTIMPL; break; }
                    if (!candidates[j].matches) continue;
                    if (task_count == ARRAY_SIZE(tasks)) { hr = E_NOTIMPL; break; }
                    tasks[task_count].key = candidates[j].key;
                    tasks[task_count].node = section_start + candidates[j].offset;
                    tasks[task_count].end = section_end;
                    tasks[task_count++].state = 0;
                }
            }
            if (FAILED(hr)) break;
            /* A dictionary can contain deferred entries directly, without an
             * active collection frame (for example in page resources). */
            for (i = 0; i < task_count; ++i)
                if (FAILED(hr = xaml_resource_dictionary_defer(collection_depth ? collections[collection_depth - 1] : objects[object_depth - 1], component, r.data,
                        r.size, r.strings[tasks[i].key], tasks[i].node, tasks[i].end))) break;
            if (FAILED(hr)) break;
            task_count = 0;
            for (i = 0; i < named_resource_count; ++i)
                if (FAILED(hr = realize_named_resource(collection_depth ? collections[collection_depth - 1] : objects[object_depth - 1], r.strings[named_resources[i]]))) break;
            named_resource_count = 0;
            if (FAILED(hr)) break;
        }
        else { TRACE("XBF node %#x not yet supported\n", op); hr = E_NOTIMPL; break; }
    }
    if (FAILED(hr)) TRACE("XBF failed %#lx at node %Iu opcode %#x, depth %u collections %u\n", hr, op_node, op, object_depth, collection_depth);
    if (SUCCEEDED(hr) && !completed)
    {
        TRACE("XBF unfinished depth %u collections %u tasks %u incomplete %u node %Iu end %Iu\n", object_depth, collection_depth, task_count, incomplete, r.node, r.end);
        hr = E_NOTIMPL; /* A complete object tree is required. */
    }
done:
    if (frame_installed) TlsSetValue(binding_scope_tls, frame.previous);
    if (FAILED(hr) && marked_scope) xaml_name_scope_rollback(component, scope_mark, had_scope);
    if (result && completed) { *result = objects[0]; objects[0] = NULL; }
    while (object_depth > (result ? 0 : 1)) if (objects[--object_depth]) IInspectable_Release(objects[object_depth]);
    while (collection_depth) { --collection_depth; IInspectable_Release(collections[collection_depth]); if (collection_types[collection_depth]) IXamlType_Release(collection_types[collection_depth]); }
    if (value) IInspectable_Release(value);
    if (application) IInspectable_Release(application);
    if (scope_connector) IComponentConnector_Release(scope_connector);
    if (frame.component) IUnknown_Release(frame.component);
    free_tables(&r);
    return hr;
}

static HRESULT lookup_resource(IInspectable *dictionary, IInspectable *key, IInspectable **value)
{
    IMap_IInspectable_IInspectable *map;
    HRESULT hr;
    *value = NULL;
    if (!dictionary) return E_BOUNDS;
    if (FAILED(hr = IInspectable_QueryInterface(dictionary, &IID_IMap_IInspectable_IInspectable, (void **)&map))) return hr;
    hr = IMap_IInspectable_IInspectable_Lookup(map, key, value);
    IMap_IInspectable_IInspectable_Release(map);
    return hr;
}

static HRESULT lookup_system_color(IInspectable *key, IInspectable **value)
{
    static const GUID ui_settings3_iid = {0x03021be4,0x5254,0x4781,{0x81,0x94,0x51,0x68,0xf7,0xd0,0x6d,0x7b}};
    static const struct { const WCHAR *name; UIColorType type; } colors[] = {
        {L"SystemAltHighColor", UIColorType_Background},
        {L"SystemBaseHighColor", UIColorType_Foreground},
        {L"SystemBaseLowColor", UIColorType_Foreground},
        {L"SystemBaseMediumLowColor", UIColorType_Foreground},
        {L"SystemBaseMediumColor", UIColorType_Foreground},
        {L"SystemBaseMediumHighColor", UIColorType_Foreground},
        {L"SystemAltLowColor", UIColorType_Background},
        {L"SystemAltMediumLowColor", UIColorType_Background},
        {L"SystemAltMediumColor", UIColorType_Background},
        {L"SystemAltMediumHighColor", UIColorType_Background},
        {L"SystemListLowColor", UIColorType_Foreground},
        {L"SystemListMediumColor", UIColorType_Foreground},
        {L"SystemChromeMediumColor", UIColorType_Background},
        {L"SystemChromeLowColor", UIColorType_Background},
        {L"SystemChromeMediumLowColor", UIColorType_Background},
        {L"SystemChromeHighColor", UIColorType_Background},
        {L"SystemChromeDisabledHighColor", UIColorType_Background},
        {L"SystemChromeDisabledLowColor", UIColorType_Background},
        {L"SystemAccentColor", UIColorType_Accent},
        {L"SystemAccentColorDark1", UIColorType_AccentDark1},
        {L"SystemAccentColorDark2", UIColorType_AccentDark2},
        {L"SystemAccentColorDark3", UIColorType_AccentDark3},
        {L"SystemAccentColorLight1", UIColorType_AccentLight1},
        {L"SystemAccentColorLight2", UIColorType_AccentLight2},
        {L"SystemAccentColorLight3", UIColorType_AccentLight3}
    };
    IPropertyValue *property = NULL;
    IInspectable *settings = NULL;
    IUISettings3 *settings3 = NULL;
    HSTRING name = NULL, classid = NULL;
    Color color;
    __x_ABI_CWine_CXaml_CXamlColor boxed_color;
    UINT32 i;
    HRESULT hr;
    if (FAILED(IInspectable_QueryInterface(key, &IID_IPropertyValue, (void **)&property))) return E_BOUNDS;
    hr = IPropertyValue_GetString(property, &name);
    IPropertyValue_Release(property);
    if (FAILED(hr)) return E_BOUNDS;
    for (i = 0; i < ARRAY_SIZE(colors); ++i)
        if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), colors[i].name)) break;
    WindowsDeleteString(name);
    if (i == ARRAY_SIZE(colors)) return E_BOUNDS;
    hr = WindowsCreateString(RuntimeClass_Windows_UI_ViewManagement_UISettings,
                             ARRAY_SIZE(RuntimeClass_Windows_UI_ViewManagement_UISettings) - 1, &classid);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(classid, &settings);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(settings, &ui_settings3_iid, (void **)&settings3);
    if (SUCCEEDED(hr)) hr = IUISettings3_GetColorValue(settings3, colors[i].type, &color);
    if (SUCCEEDED(hr))
    {
        boxed_color.a = color.A; boxed_color.r = color.R; boxed_color.g = color.G; boxed_color.b = color.B;
        if (wcsstr(colors[i].name, L"SystemBase") || wcsstr(colors[i].name, L"SystemAlt"))
        {
            if (wcsstr(colors[i].name, L"MediumLow")) boxed_color.a = 0x66;
            else if (wcsstr(colors[i].name, L"MediumHigh")) boxed_color.a = 0xcc;
            else if (wcsstr(colors[i].name, L"Medium")) boxed_color.a = 0x99;
            else if (wcsstr(colors[i].name, L"Low")) boxed_color.a = 0x33;
        }
        else if (wcsstr(colors[i].name, L"SystemList")) boxed_color.a = wcsstr(colors[i].name, L"Medium") ? 0x33 : 0x19;
        else if (wcsstr(colors[i].name, L"SystemChrome"))
        {
            BYTE shade;
            BOOL dark = color.R < 128;
            if (wcsstr(colors[i].name, L"DisabledHigh")) shade = dark ? 0x33 : 0xcc;
            else if (wcsstr(colors[i].name, L"DisabledLow")) shade = dark ? 0x85 : 0x7a;
            else if (wcsstr(colors[i].name, L"MediumLow")) shade = dark ? 0x2b : 0xf2;
            else if (wcsstr(colors[i].name, L"Medium")) shade = dark ? 0x1f : 0xe6;
            else if (wcsstr(colors[i].name, L"High")) shade = dark ? 0x76 : 0xcc;
            else shade = dark ? 0x17 : 0xf2;
            boxed_color.a = 255; boxed_color.r = boxed_color.g = boxed_color.b = shade;
        }
        hr = xaml_box_color(boxed_color, value);
    }
    if (settings3) IUISettings3_Release(settings3);
    if (settings) IInspectable_Release(settings);
    WindowsDeleteString(classid);
    return hr;
}

/* Values defined by the platform XAML theme and resolved only after local,
 * application and merged dictionaries have had a chance to override them. */
static HRESULT lookup_system_typography(IInspectable *key, IInspectable **value)
{
    IPropertyValue *property = NULL;
    IPropertyValueStatics *statics = NULL;
    HSTRING name = NULL, literal = NULL, classid = NULL;
    HRESULT hr;
    if (FAILED(IInspectable_QueryInterface(key, &IID_IPropertyValue, (void **)&property))) return E_BOUNDS;
    hr = IPropertyValue_GetString(property, &name);
    IPropertyValue_Release(property);
    if (FAILED(hr)) return E_BOUNDS;
    if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ContentControlThemeFontFamily"))
    {
        hr = WindowsCreateString(L"XamlAutoFontFamily", 18, &literal);
        if (SUCCEEDED(hr)) hr = xaml_create_xaml_font_family(literal, value);
    }
    else if (!wcscmp(WindowsGetStringRawBuffer(name, NULL), L"ControlContentThemeFontSize"))
    {
        hr = WindowsCreateString(RuntimeClass_Windows_Foundation_PropertyValue,
                ARRAY_SIZE(RuntimeClass_Windows_Foundation_PropertyValue) - 1, &classid);
        if (SUCCEEDED(hr)) hr = RoGetActivationFactory(classid, &IID_IPropertyValueStatics, (void **)&statics);
        if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateDouble(statics, 14.0, value);
    }
    else hr = E_BOUNDS;
    if (statics) IPropertyValueStatics_Release(statics);
    WindowsDeleteString(classid); WindowsDeleteString(literal); WindowsDeleteString(name);
    return hr;
}
static HRESULT lookup_scoped_resource(IInspectable **objects, unsigned int depth, IInspectable *application, IInspectable *scope,
                                      IInspectable *key, IInspectable **value)
{
    IFrameworkElement *element;
    IApplication *app;
    IInspectable *dictionary;
    HRESULT hr, scope_hr = E_BOUNDS;
    while (depth--)
    {
        if (FAILED(IInspectable_QueryInterface(objects[depth], &IID_IFrameworkElement, (void **)&element))) continue;
        dictionary = NULL;
        hr = IFrameworkElement_get_Resources(element, &dictionary);
        IFrameworkElement_Release(element);
        if (SUCCEEDED(hr)) hr = lookup_resource(dictionary, key, value);
        if (dictionary) IInspectable_Release(dictionary);
        if (SUCCEEDED(hr) || (hr != E_BOUNDS && hr != E_NOTIMPL)) return hr;
    }
    if (scope)
    {
        IInspectable *ui = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface(scope, &xaml_iid_ui_element, (void **)&ui)))
        {
            struct xaml_element *ancestor = xaml_element_from_interface(ui);
            for (; ancestor; ancestor = ancestor->parent)
            {
                if (FAILED(IInspectable_QueryInterface(ancestor->owner, &IID_IFrameworkElement, (void **)&element))) continue;
                dictionary = NULL; scope_hr = IFrameworkElement_get_Resources(element, &dictionary); IFrameworkElement_Release(element);
                if (SUCCEEDED(scope_hr)) scope_hr = lookup_resource(dictionary, key, value);
                if (dictionary) IInspectable_Release(dictionary);
                if (SUCCEEDED(scope_hr) || (scope_hr != E_BOUNDS && scope_hr != E_NOTIMPL)) break;
            }
            IInspectable_Release(ui);
        }
        else scope_hr = lookup_resource(scope, key, value);
        if (SUCCEEDED(scope_hr) || (scope_hr != E_BOUNDS && scope_hr != E_NOTIMPL)) return scope_hr;
    }
    if (FAILED(IInspectable_QueryInterface(application, &IID_IApplication, (void **)&app))) return E_BOUNDS;
    dictionary = NULL;
    hr = IApplication_get_Resources(app, &dictionary);
    IApplication_Release(app);
    if (SUCCEEDED(hr)) hr = lookup_resource(dictionary, key, value);
    if (dictionary) IInspectable_Release(dictionary);
    if (hr == E_BOUNDS || hr == E_NOTIMPL)
    {
        HRESULT color_hr = lookup_system_color(key, value);
        if (color_hr != E_BOUNDS) return color_hr;
        color_hr = lookup_system_typography(key, value);
        if (color_hr != E_BOUNDS) return color_hr;
    }
    return hr == E_BOUNDS && scope_hr == E_NOTIMPL ? E_NOTIMPL : hr;
}
HRESULT xaml_style_resolve_resource(IInspectable *target, IInspectable *key, IInspectable **value)
{
    IInspectable *application = NULL, *objects[1] = {target};
    HRESULT hr;
    if (!target || !key || !value) return E_INVALIDARG;
    *value = NULL;
    hr = xaml_lifecycle_get_application(&application);
    if (SUCCEEDED(hr) && application) hr = lookup_scoped_resource(objects, 1, application, NULL, key, value);
    else if (SUCCEEDED(hr)) hr = E_UNEXPECTED;
    if (application) IInspectable_Release(application);
    return hr;
}
HRESULT xaml_load_xbf(IInspectable *component, const BYTE *data, UINT32 size, HSTRING base_uri)
{ return load_xbf(component, data, size, 0, NULL, FALSE, FALSE, NULL, 0, 0, base_uri); }
HRESULT xaml_load_xbf_section(IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return load_xbf(component, data, size, section, out, FALSE, FALSE, NULL, 0, 0, NULL); }
HRESULT xaml_load_xbf_deferred(IInspectable *component, const BYTE *data, UINT32 size, UINT32 section, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; if (!component) return E_INVALIDARG; return load_xbf(component, data, size, section, out, TRUE, FALSE, NULL, 0, 0, NULL); }
HRESULT xaml_load_xbf_resource(IInspectable *component, IInspectable *scope, const BYTE *data, UINT32 size, UINT32 offset, UINT32 end, IInspectable **out)
{ if (!out) return E_POINTER; *out = NULL; return load_xbf(component, data, size, 0, out, FALSE, TRUE, scope, offset, end, NULL); }
