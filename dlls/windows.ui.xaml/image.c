/* XAML Image backed by Wine's Windows Imaging Component. */
#include "private.h"
WINE_DEFAULT_DEBUG_CHANNEL(xaml);
#include "weakref.h"
#include "appmodel.h"
#include "initguid.h"
#include "wincodec.h"
#include <stdlib.h>
#include <wchar.h>

typedef __x_ABI_CWine_CXaml_CXamlThickness XamlThickness;
struct image { IImage iface; struct xaml_element element; struct weak_reference_source weak_source; IInspectable *framework_inner, *framework, *dependency, *source; HBITMAP bitmap; UINT width, height; INT32 stretch; };
static struct image *from_image(IImage *iface) { return CONTAINING_RECORD(iface, struct image, iface); }
static HRESULT WINAPI image_query(IImage *iface, REFIID iid, void **out)
{ struct image *image = from_image(iface); if (!out) return E_POINTER; *out = NULL; if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IImage)) *out = iface; else if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) *out = &image->weak_source.IWeakReferenceSource_iface; else if (IsEqualGUID(iid, &IID_IFrameworkElement)) *out = image->framework; else if (IsEqualGUID(iid, &xaml_iid_dependency_object)) *out = image->dependency; else if (IsEqualGUID(iid, &xaml_iid_ui_element)) *out = &image->element.ui; else if (IsEqualGUID(iid, &xaml_iid_ui_element4)) *out = &image->element.ui4; else if (IsEqualGUID(iid, &xaml_iid_ui_element5)) *out = &image->element.ui5; else if (IsEqualGUID(iid, &xaml_iid_ui_element7)) *out = &image->element.ui7; else return E_NOINTERFACE; IImage_AddRef(iface); return S_OK; }
static ULONG WINAPI image_addref(IImage *iface) { return weak_reference_strong_add_ref(&from_image(iface)->weak_source); }
static ULONG WINAPI image_release(IImage *iface) { struct image *image = from_image(iface); ULONG ref = weak_reference_strong_release(&image->weak_source); if (!ref) { if (image->bitmap) DeleteObject(image->bitmap); if (image->source) IInspectable_Release(image->source); if (image->framework_inner) IInspectable_Release(image->framework_inner); xaml_element_cleanup(&image->element); free(image); } return ref; }
static HRESULT WINAPI image_iids(IImage *iface, ULONG *count, IID **iids) { if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return E_NOTIMPL; }
static HRESULT WINAPI image_name(IImage *iface, HSTRING *out) { static const WCHAR name[] = L"Windows.UI.Xaml.Controls.Image"; if (!out) return E_POINTER; return WindowsCreateString(name, ARRAY_SIZE(name)-1, out); }
static HRESULT WINAPI image_trust(IImage *iface, TrustLevel *out) { if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI image_get_source(IImage *iface, IInspectable **out) { if (!out) return E_POINTER; *out = from_image(iface)->source; if (*out) IInspectable_AddRef(*out); else if (from_image(iface)->bitmap) return E_NOTIMPL; return S_OK; }
static HRESULT WINAPI image_set_source(IImage *iface, IInspectable *source) { if (source) return E_NOTIMPL; if (from_image(iface)->bitmap) DeleteObject(from_image(iface)->bitmap); from_image(iface)->bitmap = NULL; xaml_element_invalidate(&from_image(iface)->element); return S_OK; }
static HRESULT WINAPI image_get_stretch(IImage *iface, INT32 *out) { if (!out) return E_POINTER; *out = from_image(iface)->stretch; return S_OK; }
static HRESULT WINAPI image_set_stretch(IImage *iface, INT32 value) { if (value < 0 || value > 3) return E_INVALIDARG; from_image(iface)->stretch = value; xaml_element_invalidate(&from_image(iface)->element); return S_OK; }
static HRESULT WINAPI image_get_nine(IImage *iface, XamlThickness *out) { return E_NOTIMPL; }
static HRESULT WINAPI image_set_nine(IImage *iface, XamlThickness value) { return E_NOTIMPL; }
static HRESULT WINAPI image_playto(IImage *iface, IInspectable **out) { if (out) *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI image_add(IImage *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI image_remove(IImage *iface, EventRegistrationToken token) { return E_NOTIMPL; }
static const IImageVtbl image_vtbl = {image_query, image_addref, image_release, image_iids, image_name, image_trust, image_get_source, image_set_source, image_get_stretch, image_set_stretch, image_get_nine, image_set_nine, image_playto, image_add, image_remove, image_add, image_remove};
static LONG image_measure(struct xaml_element *element, HDC dc, LONG width) { return from_image((IImage *)element->owner)->height; }
static void image_draw(struct xaml_element *element, HDC dc, const RECT *bounds)
{
    struct image *image = from_image((IImage *)element->owner); HDC mem; HGDIOBJ old; BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    LONG width = bounds->right - bounds->left, height = bounds->bottom - bounds->top, x = bounds->left, y = bounds->top;
    LONG source_x = 0, source_y = 0, source_width, source_height;
    if (!image->bitmap || !image->width || !image->height || width <= 0 || height <= 0) return;
    source_width = image->width; source_height = image->height;
    if (image->stretch == 0)
    {
        source_width = min(width, source_width); source_height = min(height, source_height);
        source_x = (image->width - source_width) / 2; source_y = (image->height - source_height) / 2;
        x += (width - source_width) / 2; y += (height - source_height) / 2;
        width = source_width; height = source_height;
    }
    else if (image->stretch == 2) { LONG w = (LONG)((double)height * image->width / image->height), h = (LONG)((double)width * image->height / image->width); if (w <= width) { x += (width-w)/2; width = w; } else { y += (height-h)/2; height = h; } }
    else if (image->stretch == 3)
    {
        if ((double)width / height > (double)image->width / image->height)
        { source_height = max(1, (LONG)((double)image->width * height / width)); source_y = (image->height - source_height) / 2; }
        else
        { source_width = max(1, (LONG)((double)image->height * width / height)); source_x = (image->width - source_width) / 2; }
    }
    if (!(mem = CreateCompatibleDC(dc))) return; old = SelectObject(mem, image->bitmap);
    AlphaBlend(dc, x, y, width, height, mem, source_x, source_y, source_width, source_height, blend);
    SelectObject(mem, old); DeleteDC(mem);
}
static struct xaml_element *image_hit(struct xaml_element *element, POINT point) { return NULL; }
static const struct xaml_element_ops image_ops = {image_measure, image_draw, image_hit};
HRESULT xaml_image_set_uri(IInspectable *object, HSTRING uri)
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    IWICImagingFactory *factory = NULL; IWICBitmapDecoder *decoder = NULL; IWICBitmapFrameDecode *frame = NULL; IWICFormatConverter *converter = NULL;
    IImage *iface = NULL; struct image *image; const WCHAR *raw; WCHAR *resource = NULL, *path = NULL, *root = NULL; BYTE *data = NULL; void *pixels;
    UINT32 resource_size, type, root_length = 0; UINT width, height; HMODULE module; HBITMAP bitmap = NULL; BITMAPINFO info = {0}; HRESULT hr = E_FAIL; int needed;
    raw = WindowsGetStringRawBuffer(uri, NULL);
    if (_wcsnicmp(raw, L"ms-appx:///", 11) || !raw[11] || wcsstr(raw + 11, L"..")) return E_INVALIDARG;
    if (FAILED(hr = IInspectable_QueryInterface(object, &IID_IImage, (void **)&iface))) return hr;
    image = from_image(iface);
    if (!(resource = malloc((wcslen(raw + 11) + 7) * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(resource, L"Files/"); wcscat(resource, raw + 11);
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll"))) { hr = E_FAIL; goto done; }
    read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource");
    hr = read_resource ? read_resource(resource, &data, &resource_size, &type) : E_NOTIMPL; FreeLibrary(module);
    if (FAILED(hr)) goto done;
    if (type != 5 || !resource_size || data[resource_size - 1] || strlen((const char *)data) != resource_size - 1 || GetCurrentPackagePath(&root_length, NULL) != ERROR_INSUFFICIENT_BUFFER) { hr = E_FAIL; goto done; }
    if (!(root = malloc(root_length * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
    if (GetCurrentPackagePath(&root_length, root)) { hr = E_FAIL; goto done; }
    needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, -1, NULL, 0);
    if (!needed || !(path = malloc((wcslen(root) + needed + 1) * sizeof(WCHAR)))) { hr = E_OUTOFMEMORY; goto done; }
    wcscpy(path, root); wcscat(path, L"\\");
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)data, -1, path + wcslen(path), needed);
    if (strstr((const char *)data, "..") || data[0] == '/' || data[0] == '\\' || strchr((const char *)data, ':')) { hr = E_INVALIDARG; goto done; }
    if (FAILED(hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory))) goto done;
    if (FAILED(hr = IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) || FAILED(hr = IWICBitmapFrameDecode_GetSize(frame, &width, &height))) goto done;
    if (!width || !height || width > 8192 || height > 8192 || width > UINT_MAX / 4 || height > UINT_MAX / (width * 4)) { hr = E_INVALIDARG; goto done; }
    if (FAILED(hr = IWICImagingFactory_CreateFormatConverter(factory, &converter)) ||
        FAILED(hr = IWICFormatConverter_Initialize(converter, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) goto done;
    info.bmiHeader.biSize = sizeof(info.bmiHeader); info.bmiHeader.biWidth = width; info.bmiHeader.biHeight = -(LONG)height; info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
    if (!(bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0))) { hr = E_OUTOFMEMORY; goto done; }
    if (FAILED(hr = IWICFormatConverter_CopyPixels(converter, NULL, width * 4, width * height * 4, pixels))) goto done;
    if (image->bitmap) DeleteObject(image->bitmap); image->bitmap = bitmap; bitmap = NULL; image->width = width; image->height = height; xaml_element_invalidate(&image->element);
done:
    TRACE("image %s resolved to %s, result %#lx\n", debugstr_hstring(uri), debugstr_w(path), hr);
    if (bitmap) DeleteObject(bitmap); if (converter) IWICFormatConverter_Release(converter); if (frame) IWICBitmapFrameDecode_Release(frame); if (decoder) IWICBitmapDecoder_Release(decoder); if (factory) IWICImagingFactory_Release(factory);
    CoTaskMemFree(data); free(resource); free(root); free(path); if (iface) IImage_Release(iface); return hr;
}
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { if (!out) return E_POINTER; *out = NULL; if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IInspectable) && !IsEqualGUID(iid, &IID_IActivationFactory)) return E_NOINTERFACE; *out = iface; return S_OK; }
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return image_iids(NULL, count, iids); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { return image_name(NULL, out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { return image_trust(NULL, out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{ struct image *image; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!(image = calloc(1, sizeof(*image)))) return E_OUTOFMEMORY; image->iface.lpVtbl = &image_vtbl; if (FAILED(hr = weak_reference_source_init(&image->weak_source, (IUnknown *)&image->iface))) { free(image); return hr; } image->stretch = 2; xaml_element_init(&image->element, (IInspectable *)&image->iface, &image_ops); if (FAILED(hr = xaml_create_framework_base((IInspectable *)&image->iface, &image->element, &image->framework_inner, &image->framework, &image->dependency))) { weak_reference_strong_release(&image->weak_source); free(image); return hr; } *out = (IInspectable *)&image->iface; return S_OK; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static IActivationFactory factory = {&factory_vtbl};
IActivationFactory *xaml_image_factory = &factory;
