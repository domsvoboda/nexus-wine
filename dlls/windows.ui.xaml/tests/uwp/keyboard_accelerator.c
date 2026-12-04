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
static const GUID ui7_iid = {0xcafc4968,0x6369,0x4249,{0x80,0xf9,0x3d,0x65,0x63,0x19,0xe8,0x11}};
static HRESULT activate(const WCHAR *name, IInspectable **out)
{ HSTRING string; HRESULT hr = WindowsCreateString(name, lstrlenW(name), &string); if (FAILED(hr)) return hr; hr = RoActivateInstance(string, out); WindowsDeleteString(string); return hr; }
int main(void)
{
    IInspectable *button = NULL, *ui7 = NULL, *collection = NULL, *item = NULL, *again = NULL;
    IKeyboardAccelerator *accelerator = NULL; IKeyboardAcceleratorVector *vector = NULL;
    INT32 number; UINT32 size; boolean enabled; HRESULT (WINAPI *get_accelerators)(IInspectable *, IInspectable **);
    RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(activate(L"Windows.UI.Xaml.Controls.Button", &button)) || FAILED(activate(L"Windows.UI.Xaml.Input.KeyboardAccelerator", &item))) return 1;
    if (FAILED(IInspectable_QueryInterface(button, &ui7_iid, (void **)&ui7)) || FAILED(IInspectable_QueryInterface(item, &IID_IKeyboardAccelerator, (void **)&accelerator))) return 2;
    get_accelerators = (void *)((void **)ui7->lpVtbl)[6];
    if (FAILED(get_accelerators(ui7, &collection)) || FAILED(get_accelerators(ui7, &again)) || collection != again) return 3;
    IInspectable_Release(again); again = NULL;
    if (FAILED(IInspectable_QueryInterface(collection, &IID_IKeyboardAcceleratorVector, (void **)&vector))) return 4;
    if (FAILED(IKeyboardAccelerator_get_IsEnabled(accelerator, &enabled)) || !enabled || FAILED(IKeyboardAccelerator_put_Key(accelerator, 65)) || FAILED(IKeyboardAccelerator_put_Modifiers(accelerator, 2))) return 5;
    if (FAILED(IKeyboardAcceleratorVector_Append(vector, item)) || FAILED(IKeyboardAcceleratorVector_get_Size(vector, &size)) || size != 1) return 6;
    if (FAILED(IKeyboardAcceleratorVector_GetAt(vector, 0, &again))) return 7;
    IInspectable_Release(again);
    if (FAILED(IKeyboardAccelerator_get_Key(accelerator, &number)) || number != 65 || FAILED(IKeyboardAccelerator_get_Modifiers(accelerator, &number)) || number != 2) return 8;
    if (IKeyboardAccelerator_put_Key(accelerator, 256) != E_INVALIDARG || IKeyboardAccelerator_put_Modifiers(accelerator, 16) != E_INVALIDARG) return 9;
    IKeyboardAcceleratorVector_Release(vector); IInspectable_Release(collection); IInspectable_Release(ui7); IKeyboardAccelerator_Release(accelerator); IInspectable_Release(item); IInspectable_Release(button); RoUninitialize();
    puts("Keyboard accelerator properties and element collection passed"); return 0;
}
