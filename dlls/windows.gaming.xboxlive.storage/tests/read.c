#include "initguid.h"
#include "../private.h"
#include "wine/test.h"
static LONG refs=1;
static unsigned requested;
static BOOL denied;
static const BYTE content[]={0,0xff,'a',0,0x80,'b'};
static ULONG WINAPI addref(IGameSaveContainer *iface) {return InterlockedIncrement(&refs);}
static ULONG WINAPI release(IGameSaveContainer *iface) {return InterlockedDecrement(&refs);}
static const IGameSaveContainerVtbl container_vtbl={.AddRef=addref,.Release=release};
static IGameSaveContainer container={&container_vtbl};
static int32_t __cdecl read_many(void *handle,const char *const *names,uint32_t count,NexusSaveDataVisitor visitor,void *context)
{
    UINT32 i;
    requested=count;
    if(denied) return E_ACCESSDENIED;
    for(i=0;i<count;++i) if(!strcmp(names[i],"missing")) return (int32_t)0x80830008;
    for(i=0;i<count;++i) if(!visitor(names[i],content,sizeof(content),context)) break;
    return S_OK;
}
static const NexusLegacyGameSaveApiV1 api={.read_many=read_many};
const NexusLegacyGameSaveApiV1 *save_container_api(IGameSaveContainer *iface) {return &api;}
void *save_container_handle(IGameSaveContainer *iface) {return iface;}
static void test_read(BOOL missing,BOOL access_denied)
{
    HSTRING *names=calloc(3,sizeof(*names)),key=NULL;
    IVectorView_HSTRING *view;
    IIterable_HSTRING *iterable;
    IAsyncOperation_GameSaveBlobGetResult *operation;
    IAsyncInfo *info;
    IGameSaveBlobGetResult *result;
    IMapView_HSTRING_IBuffer *map,*first,*second;
    IBuffer *buffer;
    IBufferByteAccess *access;
    BYTE *bytes;
    UINT32 size,count,i;
    AsyncStatus async_status=Started;
    GameSaveErrorStatus status;
    HRESULT hr;
    denied=access_denied;
    WindowsCreateString(L"one",3,names);WindowsCreateString(missing ? L"missing" : L"two",missing ? 7 : 3,names+1);
    WindowsCreateString(L"one",3,names+2);
    save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,(void **)names,3,(void **)&view);
    IVectorView_HSTRING_QueryInterface(view,&IID_IIterable_HSTRING,(void **)&iterable);
    hr=save_container_get(&container,iterable,&operation);
    ok(hr==S_OK,"GetAsync failed %#lx.\n",hr);
    IIterable_HSTRING_Release(iterable);IVectorView_HSTRING_Release(view);
    if(FAILED(hr)) return;
    IAsyncOperation_GameSaveBlobGetResult_QueryInterface(operation,&IID_IAsyncInfo,(void **)&info);
    for(i=0;i<500 && async_status==Started;++i) {IAsyncInfo_get_Status(info,&async_status);Sleep(10);}
    ok(async_status==Completed,"Wrong async status %u.\n",async_status);
    hr=IAsyncOperation_GameSaveBlobGetResult_GetResults(operation,&result);
    ok(hr==S_OK,"GetResults failed %#lx.\n",hr);
    if(SUCCEEDED(hr))
    {
        IGameSaveBlobGetResult_get_Status(result,&status);
        ok(status==(access_denied ? GameSaveErrorStatus_NoAccess : missing ? GameSaveErrorStatus_BlobNotFound : GameSaveErrorStatus_Ok),
            "Wrong read status %#x.\n",status);
        IGameSaveBlobGetResult_get_Value(result,&map);
        ok(!!map==!(missing || access_denied),"Wrong map presence.\n");
        ok(requested==2,"Names were not deduplicated before the snapshot.\n");
        if(map)
        {
            IMapView_HSTRING_IBuffer_get_Size(map,&count);ok(count==2,"Wrong blob count %u.\n",count);
            WindowsCreateString(L"one",3,&key);
            hr=IMapView_HSTRING_IBuffer_Lookup(map,key,&buffer);ok(hr==S_OK,"Blob lookup failed %#lx.\n",hr);
            if(SUCCEEDED(hr))
            {
                IBuffer_get_Length(buffer,&size);ok(size==sizeof(content),"Wrong binary length %u.\n",size);
                hr=IBuffer_QueryInterface(buffer,&IID_IBufferByteAccess,(void **)&access);
                ok(hr==S_OK,"Missing buffer byte access %#lx.\n",hr);
                if(SUCCEEDED(hr))
                {IBufferByteAccess_Buffer(access,&bytes);ok(!memcmp(bytes,content,sizeof(content)),"Binary bytes changed.\n");IBufferByteAccess_Release(access);}
                IBuffer_Release(buffer);
            }
            WindowsDeleteString(key);
            hr=IMapView_HSTRING_IBuffer_Split(map,&first,&second);ok(hr==S_OK && first && second,"Map split failed %#lx.\n",hr);
            if(first) {IMapView_HSTRING_IBuffer_get_Size(first,&count);ok(count==1,"Wrong first partition.\n");IMapView_HSTRING_IBuffer_Release(first);}
            if(second) {IMapView_HSTRING_IBuffer_get_Size(second,&count);ok(count==1,"Wrong second partition.\n");IMapView_HSTRING_IBuffer_Release(second);}
            IMapView_HSTRING_IBuffer_Release(map);
        }
        IGameSaveBlobGetResult_Release(result);
    }
    IAsyncInfo_Close(info);IAsyncInfo_Release(info);IAsyncOperation_GameSaveBlobGetResult_Release(operation);
    for(i=0;i<500 && refs!=1;++i) Sleep(10);
    ok(refs==1,"Container survived completion.\n");
}
START_TEST(read)
{
    RoInitialize(RO_INIT_MULTITHREADED);
    test_read(FALSE,FALSE);test_read(TRUE,FALSE);test_read(FALSE,TRUE);
    RoUninitialize();
}
