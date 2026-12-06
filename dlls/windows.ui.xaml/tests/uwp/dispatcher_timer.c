#define COBJMACROS
#include "initguid.h"
#include "windows.foundation.h"
#define WIDL_using_Wine_Xaml
#include "xaml_private.h"
#include "roapi.h"
#include "winstring.h"
#include "winuser.h"

struct handler { const struct handler_vtbl *lpVtbl; LONG refs; unsigned int ticks; DWORD thread; };
struct handler_vtbl { HRESULT (WINAPI *query)(struct handler *, REFIID, void **); ULONG (WINAPI *addref)(struct handler *); ULONG (WINAPI *release)(struct handler *); HRESULT (WINAPI *invoke)(struct handler *, IInspectable *, IInspectable *); };
static HRESULT WINAPI query(struct handler *h, REFIID iid, void **out) { if (!out) return E_POINTER; *out = h; InterlockedIncrement(&h->refs); return S_OK; }
static ULONG WINAPI addref(struct handler *h) { return InterlockedIncrement(&h->refs); }
static ULONG WINAPI release(struct handler *h) { return InterlockedDecrement(&h->refs); }
static HRESULT WINAPI invoke(struct handler *h, IInspectable *sender, IInspectable *args) { h->ticks++; h->thread = GetCurrentThreadId(); return S_OK; }
static const struct handler_vtbl vtbl = {query, addref, release, invoke};
int main(void)
{
    static const WCHAR cls[] = L"Windows.UI.Xaml.DispatcherTimer";
    struct handler handler = {&vtbl, 1, 0, 0};
    IDispatcherTimerFactory *factory;
    IDispatcherTimer *timer;
    __x_ABI_CWindows_CFoundation_CTimeSpan span = {200000};
    EventRegistrationToken token;
    boolean enabled;
    HSTRING name;
    DWORD start;
    MSG msg;
    if (FAILED(RoInitialize(RO_INIT_SINGLETHREADED))) return 1;
    if (FAILED(WindowsCreateString(cls, ARRAYSIZE(cls)-1, &name))) return 2;
    if (FAILED(RoGetActivationFactory(name, &IID_IDispatcherTimerFactory, (void **)&factory))) return 3;
    WindowsDeleteString(name);
    if (FAILED(IDispatcherTimerFactory_CreateInstance(factory, NULL, NULL, &timer))) return 4;
    IDispatcherTimerFactory_Release(factory);
    if (FAILED(IDispatcherTimer_get_IsEnabled(timer, &enabled)) || enabled) return 5;
    if (FAILED(IDispatcherTimer_put_Interval(timer, span))) return 6;
    if (FAILED(IDispatcherTimer_add_Tick(timer, (IUnknown *)&handler, &token)) || handler.refs != 2) return 7;
    if (FAILED(IDispatcherTimer_Start(timer))) return 8;
    if (FAILED(IDispatcherTimer_get_IsEnabled(timer, &enabled)) || !enabled) return 9;
    start = GetTickCount();
    while (handler.ticks < 2 && GetTickCount() - start < 2000)
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(5);
    }
    if (handler.ticks < 2 || handler.thread != GetCurrentThreadId()) return 10;
    if (FAILED(IDispatcherTimer_Stop(timer))) return 11;
    if (FAILED(IDispatcherTimer_get_IsEnabled(timer, &enabled)) || enabled) return 12;
    if (FAILED(IDispatcherTimer_remove_Tick(timer, token)) || handler.refs != 1) return 13;
    IDispatcherTimer_Release(timer);
    RoUninitialize();
    return 0;
}
