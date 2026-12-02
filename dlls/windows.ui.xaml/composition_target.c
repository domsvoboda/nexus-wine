/* XAML CompositionTarget rendering notifications. */
#include "private.h"
#include "wine/debug.h"


static const IID IID_ICompositionTargetStatics = {0x2b1af03d,0x1ed2,0x4b59,{0xbd,0x00,0x75,0x94,0xee,0x92,0x83,0x2b}};
struct target_statics;
struct target_statics_vtbl
{
    HRESULT (WINAPI *query)(struct target_statics *, REFIID, void **);
    ULONG (WINAPI *addref)(struct target_statics *);
    ULONG (WINAPI *release)(struct target_statics *);
    HRESULT (WINAPI *iids)(struct target_statics *, ULONG *, IID **);
    HRESULT (WINAPI *name)(struct target_statics *, HSTRING *);
    HRESULT (WINAPI *trust)(struct target_statics *, TrustLevel *);
    HRESULT (WINAPI *add_rendering)(struct target_statics *, IUnknown *, EventRegistrationToken *);
    HRESULT (WINAPI *remove_rendering)(struct target_statics *, EventRegistrationToken);
    HRESULT (WINAPI *add_lost)(struct target_statics *, IUnknown *, EventRegistrationToken *);
    HRESULT (WINAPI *remove_lost)(struct target_statics *, EventRegistrationToken);
};
struct target_statics { const struct target_statics_vtbl *lpVtbl; };
struct handler_vtbl { HRESULT (WINAPI *query)(IUnknown *, REFIID, void **); ULONG (WINAPI *addref)(IUnknown *); ULONG (WINAPI *release)(IUnknown *); HRESULT (WINAPI *invoke)(IUnknown *, IInspectable *, IInspectable *); };
struct rendering_handler { struct rendering_handler *next; IUnknown *callback; UINT_PTR timer; DWORD thread; INT64 token; };
static SRWLOCK lock = SRWLOCK_INIT;
static struct rendering_handler *handlers;
static LONG64 next_token;
static void CALLBACK rendering_tick(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    struct rendering_handler *entry;
    IUnknown *callback = NULL;
    AcquireSRWLockShared(&lock);
    for (entry = handlers; entry; entry = entry->next)
        if (entry->timer == id && entry->thread == GetCurrentThreadId()) { callback = entry->callback; IUnknown_AddRef(callback); break; }
    ReleaseSRWLockShared(&lock);
    if (callback) { ((const struct handler_vtbl *)callback->lpVtbl)->invoke(callback, NULL, NULL); IUnknown_Release(callback); }
}
static HRESULT WINAPI statics_add(struct target_statics *iface, IUnknown *callback, EventRegistrationToken *token)
{
    struct rendering_handler *entry;
    if (!callback || !token) return E_POINTER;
    if (!(entry = calloc(1, sizeof(*entry)))) return E_OUTOFMEMORY;
    if (!(entry->timer = SetTimer(NULL, 0, 16, rendering_tick))) { free(entry); return HRESULT_FROM_WIN32(GetLastError()); }
    entry->thread = GetCurrentThreadId(); entry->token = InterlockedIncrement64(&next_token);
    entry->callback = callback;
    IUnknown_AddRef(callback);
    AcquireSRWLockExclusive(&lock); entry->next = handlers; handlers = entry; ReleaseSRWLockExclusive(&lock);
    token->value = entry->token;
    return S_OK;
}
static HRESULT WINAPI statics_remove(struct target_statics *iface, EventRegistrationToken token)
{
    struct rendering_handler **cursor, *entry;
    AcquireSRWLockExclusive(&lock);
    for (cursor = &handlers; (entry = *cursor); cursor = &entry->next)
        if (entry->token == token.value && entry->thread == GetCurrentThreadId()) { *cursor = entry->next; break; }
    ReleaseSRWLockExclusive(&lock);
    if (entry) { KillTimer(NULL, entry->timer); IUnknown_Release(entry->callback); free(entry); }
    return S_OK;
}
static HRESULT WINAPI statics_add_lost(struct target_statics *iface, IUnknown *handler, EventRegistrationToken *token) { return E_NOTIMPL; }
static HRESULT WINAPI statics_remove_lost(struct target_statics *iface, EventRegistrationToken token) { return E_NOTIMPL; }
struct factory { IActivationFactory activation; struct target_statics statics; };
static struct factory factory;
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &factory.activation;
    else if (IsEqualGUID(iid, &IID_ICompositionTargetStatics)) *out = &factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI factory_ref(IActivationFactory *iface) { return 2; }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { return E_NOTIMPL; }
static const IActivationFactoryVtbl factory_vtbl = {factory_query, factory_ref, factory_ref, factory_iids, factory_name, factory_trust, factory_activate};
static HRESULT WINAPI statics_query(struct target_statics *iface, REFIID iid, void **out) { return factory_query(&factory.activation, iid, out); }
static ULONG WINAPI statics_ref(struct target_statics *iface) { return 2; }
static HRESULT WINAPI statics_iids(struct target_statics *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI statics_name(struct target_statics *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI statics_trust(struct target_statics *iface, TrustLevel *level) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static const struct target_statics_vtbl statics_vtbl = {statics_query, statics_ref, statics_ref, statics_iids, statics_name, statics_trust, statics_add, statics_remove, statics_add_lost, statics_remove_lost};
static struct factory factory = {{&factory_vtbl}, {&statics_vtbl}};
IActivationFactory *xaml_composition_target_factory = &factory.activation;
