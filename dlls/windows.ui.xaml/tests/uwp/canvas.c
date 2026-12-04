#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"
#include <math.h>
int main(void) {
 ICanvasStatics *s; IInspectable *image; IActivationFactory *f; HSTRING n; DOUBLE d; INT32 z;
 RoInitialize(RO_INIT_MULTITHREADED);
 WindowsCreateString(L"Windows.UI.Xaml.Controls.Canvas", 31, &n);
 if (FAILED(RoGetActivationFactory(n, &IID_ICanvasStatics, (void **)&s))) return 1;
 WindowsDeleteString(n); WindowsCreateString(L"Windows.UI.Xaml.Controls.Image", 30, &n);
 if (FAILED(RoGetActivationFactory(n, &IID_IActivationFactory, (void **)&f))) return 2;
 if (FAILED(IActivationFactory_ActivateInstance(f, &image))) return 3;
 if (FAILED(ICanvasStatics_SetLeft(s,image,42.5)) || FAILED(ICanvasStatics_GetLeft(s,image,&d)) || d!=42.5) return 4;
 if (FAILED(ICanvasStatics_SetTop(s,image,13.0)) || FAILED(ICanvasStatics_GetTop(s,image,&d)) || d!=13.0) return 5;
 if (FAILED(ICanvasStatics_SetZIndex(s,image,7)) || FAILED(ICanvasStatics_GetZIndex(s,image,&z)) || z!=7) return 6;
 IInspectable_Release(image); IActivationFactory_Release(f); ICanvasStatics_Release(s); WindowsDeleteString(n); RoUninitialize(); return 0;
}
