/* Typed results and held late completion at the actual shared async seam. */
#include "initguid.h"
#include "../private.h"
#include "wine/test.h"
struct work {HANDLE entered,release,destroyed;BOOL fail;};
static HRESULT work_run(void *arg,struct save_value *out)
{
    struct work *work=arg;
    SetEvent(work->entered);WaitForSingleObject(work->release,5000);
    out->u32=0x12345678;return work->fail ? E_FAIL : S_OK;
}
static void work_destroy(void *arg) {SetEvent(((struct work *)arg)->destroyed);}
static void test_operation(BOOL cancel,BOOL fail)
{
    struct work work;
    IAsyncOperation_UINT32 *operation;
    IAsyncOperation_INT64 *wrong;
    IAsyncInfo *info;
    struct {UINT32 before,value,after;} result={0xabcdef12,0,0x98765432};
    AsyncStatus status;
    HRESULT hr,error;
    unsigned i;
    work.entered=CreateEventW(NULL,TRUE,FALSE,NULL);work.release=CreateEventW(NULL,TRUE,FALSE,NULL);
    work.destroyed=CreateEventW(NULL,TRUE,FALSE,NULL);work.fail=fail;
    hr=save_async_create(&IID_IAsyncOperation_UINT32,SAVE_UINT32,work_run,&work,work_destroy,(void **)&operation);
    ok(hr==S_OK,"Create async failed %#lx.\n",hr);
    if(FAILED(hr)) goto done;
    hr=IAsyncOperation_UINT32_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info);
    ok(hr==S_OK,"Missing async info %#lx.\n",hr);
    hr=IAsyncOperation_UINT32_QueryInterface(operation,&IID_IAsyncOperation_INT64,(void **)&wrong);
    ok(hr==E_NOINTERFACE && !wrong,"Exposed wrong generic interface %#lx.\n",hr);
    ok(WaitForSingleObject(work.entered,5000)==WAIT_OBJECT_0,"Worker did not start.\n");
    hr=IAsyncOperation_UINT32_GetResults(operation,&result.value);
    ok(hr==E_ILLEGAL_METHOD_CALL && !result.value,"Started result returned %#lx.\n",hr);
    if(cancel)
    {
        hr=IAsyncInfo_Cancel(info);ok(hr==S_OK,"Cancel failed %#lx.\n",hr);
        IAsyncInfo_get_Status(info,&status);ok(status==Canceled,"Wrong canceled status %u.\n",status);
    }
    SetEvent(work.release);
    if(!cancel)
    {
        for(i=0;i<500;++i) {IAsyncInfo_get_Status(info,&status);if(status!=Started) break;Sleep(10);}
        ok(status==(fail ? Error : Completed),"Wrong completion status %u.\n",status);
    }
    hr=IAsyncOperation_UINT32_GetResults(operation,&result.value);
    ok(hr==(cancel ? E_ABORT : fail ? E_FAIL : S_OK),"Wrong result HRESULT %#lx.\n",hr);
    ok(result.value==(cancel || fail ? 0 : 0x12345678),"Wrong result %#x.\n",result.value);
    ok(result.before==0xabcdef12 && result.after==0x98765432,"Scalar result overwrote adjacent memory.\n");
    IAsyncInfo_get_ErrorCode(info,&error);
    ok(error==(cancel ? E_ABORT : fail ? E_FAIL : S_OK),"Wrong async error %#lx.\n",error);
    IAsyncInfo_Close(info);
    hr=IAsyncInfo_get_Status(info,&status);ok(hr==E_ILLEGAL_METHOD_CALL,"Closed status returned %#lx.\n",hr);
    IAsyncInfo_Release(info);IAsyncOperation_UINT32_Release(operation);
    ok(WaitForSingleObject(work.destroyed,5000)==WAIT_OBJECT_0,"Late worker/context survived release.\n");
 done:
    CloseHandle(work.entered);CloseHandle(work.release);CloseHandle(work.destroyed);
}
START_TEST(async)
{
    RoInitialize(RO_INIT_MULTITHREADED);
    test_operation(FALSE,FALSE);test_operation(FALSE,TRUE);test_operation(TRUE,FALSE);
    RoUninitialize();
}
