/* Internal state shared by CoreWindow and its event dispatcher. */
#ifndef __WINE_COREWINDOW_PRIVATE_H
#define __WINE_COREWINDOW_PRIVATE_H

#include "wine/list.h"
#include "wine/uwp_window.h"

enum core_window_event_kind
{
    CORE_WINDOW_CLOSED,
    CORE_WINDOW_CHARACTER_RECEIVED,
    CORE_WINDOW_ACCELERATOR,
    CORE_WINDOW_KEY_DOWN,
    CORE_WINDOW_KEY_UP,
    CORE_WINDOW_POINTER_CAPTURE_LOST,
    CORE_WINDOW_POINTER_ENTERED,
    CORE_WINDOW_POINTER_WHEEL,
    CORE_WINDOW_POINTER_PRESSED,
    CORE_WINDOW_POINTER_MOVED,
    CORE_WINDOW_POINTER_RELEASED,
    CORE_WINDOW_POINTER_EXITED,
    CORE_WINDOW_SIZE_CHANGED,
    CORE_WINDOW_RESIZE_STARTED,
    CORE_WINDOW_RESIZE_COMPLETED,
    CORE_WINDOW_ACTIVATED,
    CORE_WINDOW_INPUT_ENABLED,
    CORE_WINDOW_VISIBILITY_CHANGED,
};

struct window_event
{
    struct list entry;
    IUnknown *handler;
    IAgileReference *reference;
    const IID *iid;
    LONG ref;
    INT64 token;
    enum core_window_event_kind kind;
};
struct core_window
{
    ICoreWindow ICoreWindow_iface;
    ICoreWindow2 window2;
    ICoreWindow4 window4;
    struct uwp_window_interop interop;
    ICoreDispatcher dispatcher;
    IUnknown *dispatcher_marshaler;
    ICoreAcceleratorKeys accelerator_keys;
    DWORD thread_id;
    LONG ref;
    HWND hwnd;
    HICON package_icon;
    ICoreCursor *cursor;
    IInspectable *application_titlebar;
    boolean suppress_system_overlays;
    BOOL fullscreen;
    LONG fullscreen_style;
    WINDOWPLACEMENT fullscreen_placement;
    IPointerVisualizationSettings *pointer_visualization;
    IDisplayInformation *display_information;
    IMouseDevice *mouse_device;
    ISystemNavigationManager *system_navigation;
    Size min_size;
    boolean message_handled;
    void *shutdown_callback;
    BOOL closing;
    BOOL dispatching_close;
    BOOL resizing;
    BOOL pointer_inside;
    BOOL pointer_contact;
    BOOL pointer_captured;
    SRWLOCK event_lock;
    struct list events;
    struct list dispatch_queue;
    struct list idle_dispatch_queue;
    CRITICAL_SECTION dispatch_lock;
    INT64 next_token;
    BOOL detaching;
};
void core_window_event_release(struct window_event *);
LRESULT CALLBACK core_window_proc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam );
HICON core_window_package_icon(void);
WCHAR *core_window_package_title(void);
#define WM_WINE_UWP_DISPATCH (WM_APP + 0x341)
#define WINE_UWP_IDLE_TIMER 0x342
#define WM_WINE_UWP_FULLSCREEN (WM_APP + 0x343)
#define WM_WINE_UWP_SHUTDOWN (WM_APP + 0x344)
#define WM_WINE_UWP_RESIZE (WM_APP + 0x345)
enum core_window_fullscreen_operation
{
    core_window_query_fullscreen,
    core_window_enter_fullscreen,
    core_window_leave_fullscreen,
};
BOOL core_window_get_outer_rect( HWND hwnd, Size size, RECT *rect );
HRESULT core_window_resize( struct core_window *window, Size size );
HRESULT core_window_fullscreen( struct core_window *window, enum core_window_fullscreen_operation operation );
HRESULT core_dispatch_async(struct core_window *, IDispatchedHandler *, IAsyncAction **);
HRESULT core_dispatch_idle_async(struct core_window *, IIdleDispatchedHandler *, IAsyncAction **);
void core_dispatch_idle_process(struct core_window *);
void core_dispatch_process(struct core_window *);
void core_dispatch_destroy(struct core_window *);
#endif
