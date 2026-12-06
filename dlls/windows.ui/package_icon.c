/* Resolve the current application's manifest logo for its CoreWindow. */
#include "private.h"
#include "appmodel.h"
#include "shlwapi.h"
#include "initguid.h"
#include "xmllite.h"
#include "wincodec.h"
#include "wine/debug.h"
#include <stdlib.h>
#include <wchar.h>

WINE_DEFAULT_DEBUG_CHANNEL(ui);

static WCHAR *manifest_attribute(const WCHAR *root, const WCHAR *attribute)
{
    IXmlReader *reader = NULL;
    IStream *stream = NULL;
    WCHAR *path, *logo = NULL, executable[MAX_PATH];
    const WCHAR *name, *value;
    XmlNodeType type;
    UINT depth, application_depth = ~0u;
    BOOL matching = FALSE;
    HRESULT hr;
    if (!(path = malloc((wcslen(root) + 19) * sizeof(WCHAR)))) return NULL;
    wcscpy(path, root); wcscat(path, L"\\AppxManifest.xml");
    if (FAILED(SHCreateStreamOnFileEx(path, STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, NULL, &stream))) goto done;
    if (FAILED(CreateXmlReader(&IID_IXmlReader, (void **)&reader, NULL))) goto done;
    IXmlReader_SetProperty(reader, XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);
    if (FAILED(IXmlReader_SetInput(reader, (IUnknown *)stream))) goto done;
    if (!GetModuleFileNameW(NULL, executable, ARRAY_SIZE(executable))) goto done;
    while ((hr = IXmlReader_Read(reader, &type)) == S_OK)
    {
        if (FAILED(IXmlReader_GetDepth(reader, &depth)) || FAILED(IXmlReader_GetLocalName(reader, &name, NULL))) break;
        if (type == XmlNodeType_Element && !wcscmp(name, L"Application"))
        {
            application_depth = depth; matching = FALSE;
            if (IXmlReader_MoveToAttributeByName(reader, L"Executable", NULL) == S_OK &&
                SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL)))
            {
                const WCHAR *base = wcsrchr(executable, '\\');
                const WCHAR *manifest_base = wcsrchr(value, '\\');
                matching = !_wcsicmp(base ? base + 1 : executable, manifest_base ? manifest_base + 1 : value);
            }
            IXmlReader_MoveToElement(reader);
        }
        else if (type == XmlNodeType_EndElement && depth == application_depth) { application_depth = ~0u; matching = FALSE; }
        else if (matching && type == XmlNodeType_Element && depth == application_depth + 1 && !wcscmp(name, L"VisualElements"))
        {
            if (IXmlReader_MoveToAttributeByName(reader, attribute, NULL) == S_OK &&
                SUCCEEDED(IXmlReader_GetValue(reader, &value, NULL))) logo = wcsdup(value);
            break;
        }
    }
done:
    if (reader) IXmlReader_Release(reader);
    if (stream) IStream_Release(stream);
    free(path); return logo;
}

HICON core_window_package_icon(void)
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    IWICImagingFactory *factory = NULL; IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL; IWICFormatConverter *converter = NULL;
    WCHAR *root = NULL, *logo = NULL, *resource = NULL, *path = NULL;
    BYTE *data = NULL, *mask_bits = NULL; void *pixels; HMODULE module = NULL;
    UINT32 root_length = 0, size = 0, kind = 0; UINT width, height; int chars;
    HBITMAP bitmap = NULL, mask = NULL; HICON icon = NULL; ICONINFO info = {0}; BITMAPINFO bmi = {0};
    HRESULT hr = E_FAIL; WCHAR *p;
    if (GetCurrentPackagePath(&root_length, NULL) != ERROR_INSUFFICIENT_BUFFER ||
        !(root = malloc(root_length * sizeof(WCHAR))) || GetCurrentPackagePath(&root_length, root)) goto done;
    if (!(logo = manifest_attribute(root, L"Square44x44Logo")) || wcsstr(logo, L"..") || wcschr(logo, ':') || *logo == L'\\' || *logo == L'/') goto done;
    if (!(resource = malloc((wcslen(logo) + 7) * sizeof(WCHAR)))) goto done;
    wcscpy(resource, L"Files/"); wcscat(resource, logo);
    for (p = resource; *p; ++p) if (*p == '\\') *p = '/';
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource")) ||
        FAILED(hr = read_resource(resource, &data, &size, &kind)) || kind != 5 || !size || data[size - 1] ||
        strlen((char *)data) != size - 1 || strstr((char *)data, "..") || data[0] == '/' || data[0] == '\\' || strchr((char *)data, ':')) goto done;
    chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char *)data, -1, NULL, 0);
    if (!chars || !(path = malloc((wcslen(root) + chars + 1) * sizeof(WCHAR)))) goto done;
    wcscpy(path, root); wcscat(path, L"\\");
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char *)data, -1, path + wcslen(path), chars);
    if (FAILED(hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory)) ||
        FAILED(hr = IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) || FAILED(hr = IWICBitmapFrameDecode_GetSize(frame, &width, &height)) ||
        !width || !height || width > 1024 || height > 1024 ||
        FAILED(hr = IWICImagingFactory_CreateFormatConverter(factory, &converter)) ||
        FAILED(hr = IWICFormatConverter_Initialize(converter, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) goto done;
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader); bmi.bmiHeader.biWidth = width; bmi.bmiHeader.biHeight = -(LONG)height;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;
    if (!(bitmap = CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &pixels, NULL, 0)) ||
        FAILED(hr = IWICFormatConverter_CopyPixels(converter, NULL, width * 4, width * height * 4, pixels)) ||
        !(mask_bits = calloc(((width + 15) / 16) * 2, height)) ||
        !(mask = CreateBitmap(width, height, 1, 1, mask_bits))) goto done;
    info.fIcon = TRUE; info.hbmColor = bitmap; info.hbmMask = mask; icon = CreateIconIndirect(&info);
done:
    TRACE("package icon %s resolved to %s, result %#lx icon %p\n", debugstr_w(logo), debugstr_w(path), hr, icon);
    if (mask) DeleteObject(mask); if (bitmap) DeleteObject(bitmap);
    if (converter) IWICFormatConverter_Release(converter); if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder); if (factory) IWICImagingFactory_Release(factory);
    if (module) FreeLibrary(module); CoTaskMemFree(data); free(mask_bits); free(path); free(resource); free(logo); free(root);
    return icon;
}

WCHAR *core_window_package_title(void)
{
    HRESULT (WINAPI *read_resource)(const WCHAR *, BYTE **, UINT32 *, UINT32 *);
    WCHAR *root = NULL, *title = NULL, *resource = NULL, *resolved = NULL;
    BYTE *data = NULL; UINT32 length = 0, size = 0, kind = 0; HMODULE module = NULL;
    int chars; const WCHAR *name;
    if (GetCurrentPackagePath(&length, NULL) != ERROR_INSUFFICIENT_BUFFER ||
        !(root = malloc(length * sizeof(WCHAR))) || GetCurrentPackagePath(&length, root)) goto done;
    if (!(title = manifest_attribute(root, L"DisplayName"))) goto done;
    if (_wcsnicmp(title, L"ms-resource:", 12)) { resolved = title; title = NULL; goto done; }
    name = title + 12;
    while (*name == L'/' || *name == L'\\') ++name;
    if (!*name || !(resource = malloc((wcslen(name) + 11) * sizeof(WCHAR)))) goto done;
    wcscpy(resource, L"Resources/"); wcscat(resource, name);
    if (!(module = LoadLibraryW(L"windows.applicationmodel.resources.core.dll")) ||
        !(read_resource = (void *)GetProcAddress(module, "__wine_get_package_resource")) ||
        FAILED(read_resource(resource, &data, &size, &kind))) goto done;
    if (kind == 0 && !(size % sizeof(WCHAR)))
    {
        chars = size / sizeof(WCHAR);
        if (!(resolved = calloc(chars + 1, sizeof(WCHAR)))) goto done;
        memcpy(resolved, data, size);
    }
    else if (kind == 3 || kind == 4)
    {
        chars = MultiByteToWideChar(kind == 4 ? CP_UTF8 : CP_ACP, 0, (char *)data, size, NULL, 0);
        if (chars && (resolved = calloc(chars + 1, sizeof(WCHAR))))
            MultiByteToWideChar(kind == 4 ? CP_UTF8 : CP_ACP, 0, (char *)data, size, resolved, chars);
    }
done:
    if (module) FreeLibrary(module); CoTaskMemFree(data); free(resource); free(title); free(root);
    return resolved;
}
