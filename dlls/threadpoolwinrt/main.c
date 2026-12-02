/*
 * Copyright 2022 Nikolay Sivov for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>
#include <assert.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "wine/debug.h"
#include "objbase.h"

#include "initguid.h"
#include "activation.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_System_Threading
#include "windows.system.threading.h"

WINE_DEFAULT_DEBUG_CHANNEL(threadpool);

struct threadpool_factory
{
    IActivationFactory IActivationFactory_iface;
    IThreadPoolStatics IThreadPoolStatics_iface;
    LONG refcount;
};

struct async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *marshaler;
    LONG refcount;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error;
    BOOL closed, handler_set;
    IAsyncActionCompletedHandler *completed;
};

static LONG next_action_id;

static inline struct threadpool_factory *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct threadpool_factory, IActivationFactory_iface);
}

static inline struct threadpool_factory *impl_from_IThreadPoolStatics(IThreadPoolStatics *iface)
{
    return CONTAINING_RECORD(iface, struct threadpool_factory, IThreadPoolStatics_iface);
}

static inline struct async_action *impl_from_IAsyncAction(IAsyncAction *iface)
{
    return CONTAINING_RECORD(iface, struct async_action, IAsyncAction_iface);
}

static inline struct async_action *impl_from_IAsyncInfo(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct async_action, IAsyncInfo_iface);
}

static HRESULT STDMETHODCALLTYPE async_action_QueryInterface(IAsyncAction *iface, REFIID iid, void **out)
{
    struct async_action *action = impl_from_IAsyncAction(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    if (IsEqualIID(iid, &IID_IAsyncAction)
            || IsEqualIID(iid, &IID_IInspectable)
            || IsEqualIID(iid, &IID_IUnknown)
            || IsEqualIID(iid, &IID_IAgileObject))
    {
        *out = iface;
    }
    else if (IsEqualIID(iid, &IID_IAsyncInfo))
    {
        *out = &action->IAsyncInfo_iface;
    }
    else if (IsEqualIID(iid, &IID_IMarshal))
    {
        return IUnknown_QueryInterface(action->marshaler, iid, out);
    }
    else
    {
        *out = NULL;
        WARN("Unsupported interface %s.\n", debugstr_guid(iid));
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG STDMETHODCALLTYPE async_action_AddRef(IAsyncAction *iface)
{
    struct async_action *action = impl_from_IAsyncAction(iface);
    ULONG refcount = InterlockedIncrement(&action->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE async_action_Release(IAsyncAction *iface)
{
    struct async_action *action = impl_from_IAsyncAction(iface);
    ULONG refcount = InterlockedDecrement(&action->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    if (!refcount)
    {
        if (action->completed) IAsyncActionCompletedHandler_Release(action->completed);
        IUnknown_Release(action->marshaler);
        free(action);
    }

    return refcount;
}

static HRESULT STDMETHODCALLTYPE async_action_GetIids(
        IAsyncAction *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE async_action_GetRuntimeClassName(
        IAsyncAction *iface, HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE async_action_GetTrustLevel(
        IAsyncAction *iface, TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);

    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE async_action_put_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler *handler)
{
    struct async_action *action = impl_from_IAsyncAction(iface);
    AsyncStatus status;
    HRESULT hr = S_OK;
    BOOL invoke = FALSE;
    AcquireSRWLockExclusive(&action->lock);
    if (action->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (action->handler_set) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        action->handler_set = TRUE;
        if ((action->completed = handler)) IAsyncActionCompletedHandler_AddRef(handler);
        status = action->status;
        invoke = handler && status != Started;
        if (invoke) IAsyncActionCompletedHandler_AddRef(handler);
    }
    ReleaseSRWLockExclusive(&action->lock);
    if (invoke)
    {
        IAsyncActionCompletedHandler_Invoke(handler, iface, status);
        IAsyncActionCompletedHandler_Release(handler);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE async_action_get_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler **handler)
{
    struct async_action *action = impl_from_IAsyncAction(iface);
    HRESULT hr = S_OK;
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared(&action->lock);
    if (action->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if ((*handler = action->completed)) IAsyncActionCompletedHandler_AddRef(*handler);
    ReleaseSRWLockShared(&action->lock);
    return hr;
}

static HRESULT STDMETHODCALLTYPE async_action_GetResults(IAsyncAction *iface)
{
    struct async_action *action = impl_from_IAsyncAction(iface);
    HRESULT hr;
    AcquireSRWLockShared(&action->lock);
    if (action->closed || action->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else if (action->status == Canceled) hr = E_ABORT;
    else hr = action->error;
    ReleaseSRWLockShared(&action->lock);
    return hr;
}

static void async_action_complete(struct async_action *action, HRESULT result)
{
    IAsyncActionCompletedHandler *handler = NULL;
    AsyncStatus status;
    AcquireSRWLockExclusive(&action->lock);
    if (action->status == Started)
    {
        action->error = result;
        action->status = FAILED(result) ? Error : Completed;
        if ((handler = action->completed)) IAsyncActionCompletedHandler_AddRef(handler);
    }
    status = action->status;
    ReleaseSRWLockExclusive(&action->lock);
    if (handler)
    {
        IAsyncActionCompletedHandler_Invoke(handler, &action->IAsyncAction_iface, status);
        IAsyncActionCompletedHandler_Release(handler);
    }
}

static const IAsyncActionVtbl async_action_vtbl =
{
    async_action_QueryInterface,
    async_action_AddRef,
    async_action_Release,
    async_action_GetIids,
    async_action_GetRuntimeClassName,
    async_action_GetTrustLevel,
    async_action_put_Completed,
    async_action_get_Completed,
    async_action_GetResults,
};

static HRESULT STDMETHODCALLTYPE async_info_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_QueryInterface(&action->IAsyncAction_iface, iid, out);
}

static ULONG STDMETHODCALLTYPE async_info_AddRef(IAsyncInfo *iface)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_AddRef(&action->IAsyncAction_iface);
}

static ULONG STDMETHODCALLTYPE async_info_Release(IAsyncInfo *iface)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_Release(&action->IAsyncAction_iface);
}

static HRESULT STDMETHODCALLTYPE async_info_GetIids(IAsyncInfo *iface, ULONG *iid_count, IID **iids)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_GetIids(&action->IAsyncAction_iface, iid_count, iids);
}

static HRESULT STDMETHODCALLTYPE async_info_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *class_name)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_GetRuntimeClassName(&action->IAsyncAction_iface, class_name);
}

static HRESULT STDMETHODCALLTYPE async_info_GetTrustLevel(IAsyncInfo *iface, TrustLevel *trust_level)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    return IAsyncAction_GetTrustLevel(&action->IAsyncAction_iface, trust_level);
}

static HRESULT STDMETHODCALLTYPE async_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    if (!id) return E_POINTER;
    *id = action->id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE async_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    HRESULT hr = S_OK;
    if (!status) return E_POINTER;
    AcquireSRWLockShared(&action->lock);
    if (action->closed) hr = E_ILLEGAL_METHOD_CALL;
    else *status = action->status;
    ReleaseSRWLockShared(&action->lock);
    return hr;
}

static HRESULT STDMETHODCALLTYPE async_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    HRESULT hr = S_OK;
    if (!error_code) return E_POINTER;
    AcquireSRWLockShared(&action->lock);
    if (action->closed) hr = E_ILLEGAL_METHOD_CALL;
    else *error_code = action->status == Canceled ? E_ABORT : action->error;
    ReleaseSRWLockShared(&action->lock);
    return hr;
}

static HRESULT STDMETHODCALLTYPE async_info_Cancel(IAsyncInfo *iface)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    IAsyncActionCompletedHandler *handler = NULL;
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&action->lock);
    if (action->closed) hr = E_ILLEGAL_METHOD_CALL;
    else if (action->status == Started)
    {
        action->status = Canceled;
        if ((handler = action->completed)) IAsyncActionCompletedHandler_AddRef(handler);
    }
    ReleaseSRWLockExclusive(&action->lock);
    if (handler)
    {
        IAsyncActionCompletedHandler_Invoke(handler, &action->IAsyncAction_iface, Canceled);
        IAsyncActionCompletedHandler_Release(handler);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE async_info_Close(IAsyncInfo *iface)
{
    struct async_action *action = impl_from_IAsyncInfo(iface);
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive(&action->lock);
    if (action->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else action->closed = TRUE;
    ReleaseSRWLockExclusive(&action->lock);
    return hr;
}

static const IAsyncInfoVtbl async_info_vtbl =
{
    async_info_QueryInterface,
    async_info_AddRef,
    async_info_Release,
    async_info_GetIids,
    async_info_GetRuntimeClassName,
    async_info_GetTrustLevel,
    async_info_get_Id,
    async_info_get_Status,
    async_info_get_ErrorCode,
    async_info_Cancel,
    async_info_Close,
};

static HRESULT async_action_create(IAsyncAction **ret)
{
    struct async_action *object;
    HRESULT hr;

    *ret = NULL;

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    object->IAsyncAction_iface.lpVtbl = &async_action_vtbl;
    object->IAsyncInfo_iface.lpVtbl = &async_info_vtbl;
    object->refcount = 1;
    InitializeSRWLock(&object->lock);
    object->id = InterlockedIncrement(&next_action_id);
    object->status = Started;
    if (FAILED(hr = CoCreateFreeThreadedMarshaler((IUnknown *)&object->IAsyncAction_iface, &object->marshaler)))
    {
        free(object);
        return hr;
    }

    *ret = &object->IAsyncAction_iface;

    return S_OK;
}

struct work_item
{
    IWorkItemHandler *handler;
    IAsyncAction *action;
};

static void release_work_item(struct work_item *item)
{
    IWorkItemHandler_Release(item->handler);
    IAsyncAction_Release(item->action);
    free(item);
}

static HRESULT alloc_work_item(IWorkItemHandler *handler, struct work_item **ret)
{
    struct work_item *object;
    HRESULT hr;

    *ret = NULL;

    if (!(object = calloc(1, sizeof(*object))))
        return E_OUTOFMEMORY;

    if (FAILED(hr = async_action_create(&object->action)))
    {
        free(object);
        return hr;
    }

    IWorkItemHandler_AddRef((object->handler = handler));

    *ret = object;

    return S_OK;
}

static void work_item_invoke_release(struct work_item *item)
{
    HRESULT hr = IWorkItemHandler_Invoke(item->handler, item->action);
    async_action_complete(impl_from_IAsyncAction(item->action), hr);
    release_work_item(item);
}

static DWORD WINAPI sliced_thread_proc(void *arg)
{
    struct work_item *item = arg;
    work_item_invoke_release(item);
    return 0;
}

struct thread_pool
{
    INIT_ONCE init_once;
    TP_CALLBACK_ENVIRON environment;
};

static struct thread_pool pools[3];

static BOOL CALLBACK pool_init_once(INIT_ONCE *init_once, void *param, void **context)
{
    struct thread_pool *pool = param;

    memset(&pool->environment, 0, sizeof(pool->environment));
    pool->environment.Version = 1;

    if (!(pool->environment.Pool = CreateThreadpool(NULL))) return FALSE;

    SetThreadpoolThreadMaximum(pool->environment.Pool, 10);

    return TRUE;
}

static void CALLBACK pool_work_callback(TP_CALLBACK_INSTANCE *instance, void *context, TP_WORK *work)
{
    struct work_item *item = context;
    work_item_invoke_release(item);
    CloseThreadpoolWork(work);
}

static HRESULT submit_threadpool_work(struct work_item *item, WorkItemPriority priority, IAsyncAction **action)
{
    struct thread_pool *pool;
    TP_WORK *work;

    assert(priority == WorkItemPriority_Low
            || priority == WorkItemPriority_Normal
            || priority == WorkItemPriority_High);

    pool = &pools[priority + 1];

    if (!InitOnceExecuteOnce(&pool->init_once, pool_init_once, pool, NULL))
        return E_FAIL;

    if (!(work = CreateThreadpoolWork(pool_work_callback, item, &pool->environment)))
        return E_FAIL;

    IAsyncAction_AddRef((*action = item->action));
    SubmitThreadpoolWork(work);

    return S_OK;
}

static HRESULT submit_standalone_thread_work(struct work_item *item, WorkItemPriority priority, IAsyncAction **action)
{
    HANDLE thread;

    if (!(thread = CreateThread(NULL, 0, sliced_thread_proc, item, CREATE_SUSPENDED, NULL)))
    {
        WARN("Failed to create a thread, error %ld.\n", GetLastError());
        return HRESULT_FROM_WIN32(GetLastError());
    }

    IAsyncAction_AddRef((*action = item->action));
    if (priority != WorkItemPriority_Normal)
    {
        SetThreadPriority(thread, priority == WorkItemPriority_High ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_LOWEST);
    }
    ResumeThread(thread);
    CloseHandle(thread);

    return S_OK;
}

static HRESULT run_async(IWorkItemHandler *handler, WorkItemPriority priority, WorkItemOptions options,
        IAsyncAction **action)
{
    struct work_item *item;
    HRESULT hr;

    *action = NULL;

    if (!handler)
        return E_INVALIDARG;

    if (priority < WorkItemPriority_Low || priority > WorkItemPriority_High)
        return E_INVALIDARG;

    if (FAILED(hr = alloc_work_item(handler, &item)))
        return hr;

    if (options == WorkItemOptions_TimeSliced)
        hr = submit_standalone_thread_work(item, priority, action);
    else
        hr = submit_threadpool_work(item, priority, action);

    if (FAILED(hr))
        release_work_item(item);

    return hr;
}

static HRESULT STDMETHODCALLTYPE threadpool_factory_QueryInterface(
        IActivationFactory *iface, REFIID iid, void **out)
{
    struct threadpool_factory *factory = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = &factory->IActivationFactory_iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IThreadPoolStatics))
    {
        IUnknown_AddRef(iface);
        *out = &factory->IThreadPoolStatics_iface;
        return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE threadpool_factory_AddRef(IActivationFactory *iface)
{
    struct threadpool_factory *factory = impl_from_IActivationFactory(iface);
    ULONG refcount = InterlockedIncrement(&factory->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static ULONG STDMETHODCALLTYPE threadpool_factory_Release(IActivationFactory *iface)
{
    struct threadpool_factory *factory = impl_from_IActivationFactory(iface);
    ULONG refcount = InterlockedDecrement(&factory->refcount);

    TRACE("iface %p, refcount %lu.\n", iface, refcount);

    return refcount;
}

static HRESULT STDMETHODCALLTYPE threadpool_factory_GetIids(
        IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_factory_GetRuntimeClassName(
        IActivationFactory *iface, HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_factory_GetTrustLevel(
        IActivationFactory *iface, TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_factory_ActivateInstance(
        IActivationFactory *iface, IInspectable **instance)
{
    FIXME("iface %p, instance %p stub!\n", iface, instance);
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl threadpool_factory_vtbl =
{
    threadpool_factory_QueryInterface,
    threadpool_factory_AddRef,
    threadpool_factory_Release,
    /* IInspectable methods */
    threadpool_factory_GetIids,
    threadpool_factory_GetRuntimeClassName,
    threadpool_factory_GetTrustLevel,
    /* IActivationFactory methods */
    threadpool_factory_ActivateInstance,
};

static HRESULT STDMETHODCALLTYPE threadpool_statics_QueryInterface(
        IThreadPoolStatics *iface, REFIID iid, void **object)
{
    struct threadpool_factory *factory = impl_from_IThreadPoolStatics(iface);
    return IActivationFactory_QueryInterface(&factory->IActivationFactory_iface, iid, object);
}

static ULONG STDMETHODCALLTYPE threadpool_statics_AddRef(IThreadPoolStatics *iface)
{
    struct threadpool_factory *factory = impl_from_IThreadPoolStatics(iface);
    return IActivationFactory_AddRef(&factory->IActivationFactory_iface);
}

static ULONG STDMETHODCALLTYPE threadpool_statics_Release(IThreadPoolStatics *iface)
{
    struct threadpool_factory *factory = impl_from_IThreadPoolStatics(iface);
    return IActivationFactory_Release(&factory->IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_GetIids(
        IThreadPoolStatics *iface, ULONG *iid_count, IID **iids)
{
    FIXME("iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_GetRuntimeClassName(
        IThreadPoolStatics *iface, HSTRING *class_name)
{
    FIXME("iface %p, class_name %p stub!\n", iface, class_name);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_GetTrustLevel(
        IThreadPoolStatics *iface, TrustLevel *trust_level)
{
    FIXME("iface %p, trust_level %p stub!\n", iface, trust_level);
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_RunAsync(
        IThreadPoolStatics *iface, IWorkItemHandler *handler, IAsyncAction **operation)
{
    TRACE("iface %p, handler %p, operation %p.\n", iface, handler, operation);

    return run_async(handler, WorkItemPriority_Normal, WorkItemOptions_None, operation);
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_RunWithPriorityAsync(
        IThreadPoolStatics *iface, IWorkItemHandler *handler, WorkItemPriority priority, IAsyncAction **operation)
{
    TRACE("iface %p, handler %p, priority %d, operation %p.\n", iface, handler, priority, operation);

    return run_async(handler, priority, WorkItemOptions_None, operation);
}

static HRESULT STDMETHODCALLTYPE threadpool_statics_RunWithPriorityAndOptionsAsync(
        IThreadPoolStatics *iface, IWorkItemHandler *handler, WorkItemPriority priority,
        WorkItemOptions options, IAsyncAction **operation)
{
    TRACE("iface %p, handler %p, priority %d, options %d, operation %p.\n", iface, handler, priority, options, operation);

    return run_async(handler, priority, options, operation);
}

static const struct IThreadPoolStaticsVtbl threadpool_statics_vtbl =
{
    threadpool_statics_QueryInterface,
    threadpool_statics_AddRef,
    threadpool_statics_Release,
    /* IInspectable methods */
    threadpool_statics_GetIids,
    threadpool_statics_GetRuntimeClassName,
    threadpool_statics_GetTrustLevel,
    /* IThreadPoolStatics methods */
    threadpool_statics_RunAsync,
    threadpool_statics_RunWithPriorityAsync,
    threadpool_statics_RunWithPriorityAndOptionsAsync,
};

static struct threadpool_factory threadpool_factory =
{
    .IActivationFactory_iface.lpVtbl = &threadpool_factory_vtbl,
    .IThreadPoolStatics_iface.lpVtbl = &threadpool_statics_vtbl,
    .refcount = 1,
};

struct pool_timer
{
    IThreadPoolTimer IThreadPoolTimer_iface;
    LONG ref;
    HANDLE cancel;
    TimeSpan interval;
    BOOL periodic;
    ITimerElapsedHandler *handler;
    ITimerDestroyedHandler *destroyed;
};

static HRESULT WINAPI timer_QueryInterface(IThreadPoolTimer *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IThreadPoolTimer))
    {
        *out = iface;
        IThreadPoolTimer_AddRef(iface);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI timer_AddRef(IThreadPoolTimer *iface)
{
    struct pool_timer *timer = CONTAINING_RECORD(iface, struct pool_timer, IThreadPoolTimer_iface);
    return InterlockedIncrement(&timer->ref);
}
static ULONG WINAPI timer_Release(IThreadPoolTimer *iface)
{
    struct pool_timer *timer = CONTAINING_RECORD(iface, struct pool_timer, IThreadPoolTimer_iface);
    ULONG ref = InterlockedDecrement(&timer->ref);
    if (!ref)
    {
        ITimerElapsedHandler_Release(timer->handler);
        if (timer->destroyed) ITimerDestroyedHandler_Release(timer->destroyed);
        CloseHandle(timer->cancel);
        free(timer);
    }
    return ref;
}
static HRESULT WINAPI timer_GetIids(IThreadPoolTimer *iface, ULONG *count, IID **iids)
{
    if (!count || !iids) return E_POINTER;
    if (!(*iids = CoTaskMemAlloc(sizeof(**iids)))) return E_OUTOFMEMORY;
    **iids = IID_IThreadPoolTimer;
    *count = 1;
    return S_OK;
}
static HRESULT WINAPI timer_GetRuntimeClassName(IThreadPoolTimer *iface, HSTRING *name)
{
    static const WCHAR str[] = L"Windows.System.Threading.ThreadPoolTimer";
    return WindowsCreateString(str, ARRAY_SIZE(str) - 1, name);
}
static HRESULT WINAPI timer_GetTrustLevel(IThreadPoolTimer *iface, TrustLevel *level)
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI timer_get_Period(IThreadPoolTimer *iface, TimeSpan *value)
{
    struct pool_timer *timer = CONTAINING_RECORD(iface, struct pool_timer, IThreadPoolTimer_iface);
    if (!value) return E_POINTER;
    value->Duration = timer->periodic ? timer->interval.Duration : 0;
    return S_OK;
}
static HRESULT WINAPI timer_get_Delay(IThreadPoolTimer *iface, TimeSpan *value)
{
    struct pool_timer *timer = CONTAINING_RECORD(iface, struct pool_timer, IThreadPoolTimer_iface);
    if (!value) return E_POINTER;
    value->Duration = timer->periodic ? 0 : timer->interval.Duration;
    return S_OK;
}
static HRESULT WINAPI timer_Cancel(IThreadPoolTimer *iface)
{
    struct pool_timer *timer = CONTAINING_RECORD(iface, struct pool_timer, IThreadPoolTimer_iface);
    SetEvent(timer->cancel);
    return S_OK;
}
static const IThreadPoolTimerVtbl timer_vtbl = { timer_QueryInterface, timer_AddRef, timer_Release,
    timer_GetIids, timer_GetRuntimeClassName, timer_GetTrustLevel, timer_get_Period, timer_get_Delay, timer_Cancel };

static DWORD WINAPI timer_thread(void *context)
{
    struct pool_timer *timer = context;
    ULONGLONG ms = (timer->interval.Duration + 9999) / 10000;
    DWORD timeout = ms >= INFINITE ? INFINITE - 1 : ms;
    HRESULT hr = RoInitialize(RO_INIT_MULTITHREADED);
    do
    {
        if (WaitForSingleObject(timer->cancel, timeout) != WAIT_TIMEOUT) break;
        ITimerElapsedHandler_Invoke(timer->handler, &timer->IThreadPoolTimer_iface);
    } while (timer->periodic);
    if (timer->destroyed) ITimerDestroyedHandler_Invoke(timer->destroyed, &timer->IThreadPoolTimer_iface);
    if (SUCCEEDED(hr)) RoUninitialize();
    IThreadPoolTimer_Release(&timer->IThreadPoolTimer_iface);
    return 0;
}
static HRESULT create_timer(ITimerElapsedHandler *handler, TimeSpan interval, BOOL periodic,
                            ITimerDestroyedHandler *destroyed, IThreadPoolTimer **out)
{
    struct pool_timer *timer;
    HANDLE thread;
    if (!handler || !out || interval.Duration < 0) return E_INVALIDARG;
    *out = NULL;
    if (!(timer = calloc(1, sizeof(*timer)))) return E_OUTOFMEMORY;
    timer->IThreadPoolTimer_iface.lpVtbl = &timer_vtbl;
    timer->ref = 2;
    timer->interval = interval;
    timer->periodic = periodic && interval.Duration != 0;
    timer->handler = handler;
    ITimerElapsedHandler_AddRef(handler);
    if ((timer->destroyed = destroyed)) ITimerDestroyedHandler_AddRef(destroyed);
    if (!(timer->cancel = CreateEventW(NULL, TRUE, FALSE, NULL)))
    {
        timer->ref = 1;
        ITimerElapsedHandler_Release(timer->handler);
        if (destroyed) ITimerDestroyedHandler_Release(destroyed);
        free(timer);
        return HRESULT_FROM_WIN32(GetLastError());
    }
    if (!(thread = CreateThread(NULL, 0, timer_thread, timer, 0, NULL)))
    {
        HRESULT hr = HRESULT_FROM_WIN32(GetLastError());
        timer->ref = 1;
        IThreadPoolTimer_Release(&timer->IThreadPoolTimer_iface);
        return hr;
    }
    CloseHandle(thread);
    *out = &timer->IThreadPoolTimer_iface;
    return S_OK;
}
struct timer_factory { IActivationFactory factory; IThreadPoolTimerStatics statics; };
static struct timer_factory timer_factory;
static HRESULT WINAPI tf_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory)) *out = &timer_factory.factory;
    else if (IsEqualGUID(iid, &IID_IThreadPoolTimerStatics)) *out = &timer_factory.statics;
    else return E_NOINTERFACE;
    return S_OK;
}
static ULONG WINAPI tf_AddRef(IActivationFactory *iface) { return 2; }
static ULONG WINAPI tf_Release(IActivationFactory *iface) { return 1; }
static HRESULT WINAPI tf_GetIids(IActivationFactory *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI tf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI tf_GetTrustLevel(IActivationFactory *iface, TrustLevel *level) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tf_ActivateInstance(IActivationFactory *iface, IInspectable **out) { return E_NOTIMPL; }
static const IActivationFactoryVtbl tf_vtbl = {tf_QueryInterface, tf_AddRef, tf_Release, tf_GetIids, tf_GetRuntimeClassName, tf_GetTrustLevel, tf_ActivateInstance};
static HRESULT WINAPI ts_QueryInterface(IThreadPoolTimerStatics *iface, REFIID iid, void **out) { return tf_QueryInterface(&timer_factory.factory, iid, out); }
static ULONG WINAPI ts_AddRef(IThreadPoolTimerStatics *iface) { return 2; }
static ULONG WINAPI ts_Release(IThreadPoolTimerStatics *iface) { return 1; }
static HRESULT WINAPI ts_GetIids(IThreadPoolTimerStatics *iface, ULONG *count, IID **iids) { return E_NOTIMPL; }
static HRESULT WINAPI ts_GetRuntimeClassName(IThreadPoolTimerStatics *iface, HSTRING *name) { return E_NOTIMPL; }
static HRESULT WINAPI ts_GetTrustLevel(IThreadPoolTimerStatics *iface, TrustLevel *level) { if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI ts_periodic(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler, TimeSpan period, IThreadPoolTimer **out) { return create_timer(handler, period, TRUE, NULL, out); }
static HRESULT WINAPI ts_once(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler, TimeSpan delay, IThreadPoolTimer **out) { return create_timer(handler, delay, FALSE, NULL, out); }
static HRESULT WINAPI ts_periodic_complete(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler, TimeSpan period, ITimerDestroyedHandler *destroyed, IThreadPoolTimer **out) { return create_timer(handler, period, TRUE, destroyed, out); }
static HRESULT WINAPI ts_once_complete(IThreadPoolTimerStatics *iface, ITimerElapsedHandler *handler, TimeSpan delay, ITimerDestroyedHandler *destroyed, IThreadPoolTimer **out) { return create_timer(handler, delay, FALSE, destroyed, out); }
static const IThreadPoolTimerStaticsVtbl ts_vtbl = {ts_QueryInterface, ts_AddRef, ts_Release, ts_GetIids, ts_GetRuntimeClassName, ts_GetTrustLevel, ts_periodic, ts_once, ts_periodic_complete, ts_once_complete};
static struct timer_factory timer_factory = { {&tf_vtbl}, {&ts_vtbl} };

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name = WindowsGetStringRawBuffer(classid, NULL);

    TRACE("classid %s, factory %p.\n", debugstr_hstring(classid), factory);

    *factory = NULL;

    if (!wcscmp(name, RuntimeClass_Windows_System_Threading_ThreadPool))
    {
        *factory = &threadpool_factory.IActivationFactory_iface;
        IUnknown_AddRef(*factory);
    }

    if (!wcscmp(name, RuntimeClass_Windows_System_Threading_ThreadPoolTimer))
        *factory = &timer_factory.factory;

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
