#include "initguid.h"
#include "../private.h"
#include "wine/test.h"
START_TEST(result)
{
    IInspectable *object;
    IGameSaveBlobGetResult *result;
    IGameSaveProviderGetResult *wrong;
    IMapView_HSTRING_IBuffer *value=(void *)0xdeadbeef;
    IGameSaveOperationResult *operation;
    GameSaveErrorStatus status;
    HRESULT hr;
    hr=save_result_create(&IID_IGameSaveBlobGetResult,L"Windows.Gaming.XboxLive.Storage.GameSaveBlobGetResult",
                          (HRESULT)0x80830008,NULL,&object);
    ok(hr==S_OK,"Creating missing-blob result failed %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        hr=IInspectable_QueryInterface(object,&IID_IGameSaveBlobGetResult,(void **)&result);
        ok(hr==S_OK,"Wrong result interface %#lx.\n",hr);
        hr=IGameSaveBlobGetResult_get_Status(result,&status);
        ok(hr==S_OK && status==GameSaveErrorStatus_BlobNotFound,"Missing-blob status lost %#lx/%#x.\n",hr,status);
        hr=IGameSaveBlobGetResult_get_Value(result,&value);
        ok(hr==S_OK && !value,"Failed result exposed data %#lx.\n",hr);
        hr=IInspectable_QueryInterface(object,&IID_IGameSaveProviderGetResult,(void **)&wrong);
        ok(hr==E_NOINTERFACE && !wrong,"Wrong result class exposed.\n");
        IGameSaveBlobGetResult_Release(result);IInspectable_Release(object);
    }
    hr=save_result_create(&IID_IGameSaveProviderGetResult,L"Windows.Gaming.XboxLive.Storage.GameSaveProviderGetResult",
                          S_OK,NULL,&object);
    ok(hr==E_UNEXPECTED && !object,"Published success without a provider %#lx.\n",hr);
    hr=save_result_create(&IID_IGameSaveOperationResult,L"Windows.Gaming.XboxLive.Storage.GameSaveOperationResult",
                          E_ACCESSDENIED,NULL,&object);
    ok(hr==S_OK,"Creating denied result failed %#lx.\n",hr);
    operation=(IGameSaveOperationResult *)object;
    hr=IGameSaveOperationResult_get_Status(operation,&status);
    ok(hr==S_OK && status==GameSaveErrorStatus_NoAccess,"Access denial lost %#lx/%#x.\n",hr,status);
    IGameSaveOperationResult_Release(operation);
}
