/* COM apartment callback dispatch. */
#define COBJMACROS
#include "initguid.h"
#include "objbase.h"
#include "ctxtcall.h"
#include "winuser.h"
#include "wine/test.h"

struct call_state { DWORD expected_thread, actual_thread; HRESULT result; APTTYPE apartment; };
static HRESULT WINAPI record_call(ComCallData *data)
{
    struct call_state *state = data->pUserDefined;
    APTTYPEQUALIFIER qualifier;
    state->actual_thread = GetCurrentThreadId();
    ok(CoGetApartmentType(&state->apartment, &qualifier) == S_OK, "Callback has no apartment.\n");
    if (state->expected_thread) ok(state->actual_thread == state->expected_thread, "Callback ran on wrong thread.\n");
    return state->result;
}
struct worker { IContextCallback *context; struct call_state *state; HRESULT result; DWORD model; };
static DWORD WINAPI call_worker(void *arg)
{
    struct worker *work = arg;
    ComCallData data = {0}; data.pUserDefined = work->state;
    if (work->model != ~0u) CoInitializeEx(NULL, work->model);
    work->result = IContextCallback_ContextCallback(work->context, record_call, &data, &IID_IContextCallback, 5, NULL);
    if (work->model != ~0u) CoUninitialize();
    return 0;
}
static void test_context(DWORD model)
{
    IContextCallback *context;
    struct call_state state = {0};
    struct worker work;
    ComCallData data = {0};
    HANDLE thread;
    MSG message;
    DWORD wait;
    HRESULT hr;
    CoInitializeEx(NULL, model);
    hr = CoGetObjectContext(&IID_IContextCallback, (void **)&context);
    ok(hr == S_OK, "CoGetObjectContext failed %#lx.\n", hr);
    if (FAILED(hr)) { CoUninitialize(); return; }
    state.expected_thread = GetCurrentThreadId(); state.result = S_FALSE;
    data.pUserDefined = &state;
    hr = IContextCallback_ContextCallback(context, record_call, &data, &IID_IContextCallback, 5, NULL);
    ok(hr == S_FALSE, "Callback HRESULT lost: %#lx.\n", hr);
    ok(state.actual_thread == state.expected_thread, "Same-context callback did not run.\n");
    state.actual_thread = 0;
    if (model == COINIT_MULTITHREADED) state.expected_thread = 0;
    work.context = context; work.state = &state; work.result = E_PENDING; work.model = COINIT_MULTITHREADED;
    thread = CreateThread(NULL, 0, call_worker, &work, 0, NULL);
    do
    {
        wait = MsgWaitForMultipleObjects(1, &thread, FALSE, 5000, QS_ALLINPUT);
        if (wait == WAIT_OBJECT_0 + 1)
            while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    } while (wait == WAIT_OBJECT_0 + 1);
    ok(wait == WAIT_OBJECT_0, "Cross-apartment callback timed out.\n");
    ok(work.result == S_FALSE, "Cross-context HRESULT %#lx.\n", work.result);
    ok(!!state.actual_thread, "Cross-context callback did not run.\n");
    ok(state.apartment == (model == COINIT_MULTITHREADED ? APTTYPE_MTA : APTTYPE_MAINSTA), "Wrong apartment %u.\n", state.apartment);
    CloseHandle(thread);
    if (model == COINIT_MULTITHREADED)
    {
        /* An STA caller must enter the captured MTA, rather than execute its
         * callback inline in the STA. An uninitialized worker must enter COM. */
        for (work.model = COINIT_APARTMENTTHREADED; ; work.model = ~0u)
        {
            state.actual_thread = 0; state.apartment = APTTYPE_STA;
            thread = CreateThread(NULL,0,call_worker,&work,0,NULL);
            wait = WaitForSingleObject(thread,5000);
            ok(wait == WAIT_OBJECT_0, "MTA entry timed out.\n");
            ok(work.result == S_FALSE && state.actual_thread, "MTA entry failed %#lx.\n",work.result);
            ok(state.apartment == APTTYPE_MTA, "Callback did not enter MTA.\n");
            CloseHandle(thread);
            if (work.model == ~0u) break;
        }
    }
    /* A retained context must not keep a dead apartment usable. */
    CoUninitialize();
    state.actual_thread = 0;
    CoInitializeEx(NULL, model);
    hr = IContextCallback_ContextCallback(context, record_call, &data, &IID_IContextCallback, 5, NULL);
    ok(hr == RPC_E_DISCONNECTED, "Stale context returned %#lx.\n", hr);
    ok(!state.actual_thread, "Stale context ran callback.\n");
    IContextCallback_Release(context);
    CoUninitialize();
}
START_TEST(context)
{
    test_context(COINIT_APARTMENTTHREADED);
    test_context(COINIT_MULTITHREADED);
}
