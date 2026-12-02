#include "initguid.h"
#include "../private.h"
#include "wine/test.h"
static void test_strings(BOOL empty)
{
    IVectorView_HSTRING *view;
    IVectorView_GameSaveBlobInfo *wrong;
    IIterable_HSTRING *iterable;
    IIterator_HSTRING *iterator;
    HSTRING *items=NULL,copy=NULL,needle=NULL,many[3]={0};
    UINT32 size,index,count,i;
    boolean found,has;
    HRESULT hr;
    if(!empty)
    {
        items=calloc(2,sizeof(*items));
        WindowsCreateString(L"one",3,items);WindowsCreateString(L"two",3,items+1);
    }
    hr=save_vector_create(SAVE_STRING,&IID_IVectorView_HSTRING,&IID_IIterable_HSTRING,&IID_IIterator_HSTRING,
                           (void **)items,empty ? 0 : 2,(void **)&view);
    ok(hr==S_OK,"Create view failed %#lx.\n",hr);
    if(FAILED(hr)) return;
    IVectorView_HSTRING_get_Size(view,&size);ok(size==(empty ? 0 : 2),"Wrong size %u.\n",size);
    hr=IVectorView_HSTRING_QueryInterface(view,&IID_IVectorView_GameSaveBlobInfo,(void **)&wrong);
    ok(hr==E_NOINTERFACE && !wrong,"Wrong generic interface exposed.\n");
    hr=IVectorView_HSTRING_GetAt(view,size,&copy);ok(hr==E_BOUNDS && !copy,"Out of bounds read returned %#lx.\n",hr);
    hr=IVectorView_HSTRING_GetMany(view,size,3,many,&count);ok(hr==S_OK && !count,"End read failed %#lx.\n",hr);
    hr=IVectorView_HSTRING_GetMany(view,size+1,3,many,&count);ok(hr==E_BOUNDS && !count,"Past-end read returned %#lx.\n",hr);
    if(!empty)
    {
        WindowsCreateString(L"two",3,&needle);
        hr=IVectorView_HSTRING_IndexOf(view,needle,&index,&found);
        ok(hr==S_OK && found && index==1,"String value lookup failed %#lx.\n",hr);WindowsDeleteString(needle);
    }
    hr=IVectorView_HSTRING_QueryInterface(view,&IID_IIterable_HSTRING,(void **)&iterable);
    ok(hr==S_OK,"Missing iterable %#lx.\n",hr);
    hr=IIterable_HSTRING_First(iterable,&iterator);ok(hr==S_OK,"Missing iterator %#lx.\n",hr);
    IIterable_HSTRING_Release(iterable);IVectorView_HSTRING_Release(view);
    IIterator_HSTRING_get_HasCurrent(iterator,&has);ok(has==!empty,"Wrong initial iterator state.\n");
    if(!empty)
    {
        hr=IIterator_HSTRING_get_Current(iterator,&copy);
        ok(hr==S_OK && !wcscmp(WindowsGetStringRawBuffer(copy,NULL),L"one"),"Iterator lost its owner.\n");
        WindowsDeleteString(copy);
    }
    hr=IIterator_HSTRING_GetMany(iterator,3,many,&count);
    ok(hr==S_OK && count==size,"Wrong iterator batch %#lx/%u.\n",hr,count);
    for(i=0;i<count;++i) WindowsDeleteString(many[i]);
    IIterator_HSTRING_get_HasCurrent(iterator,&has);ok(!has,"Iterator did not advance.\n");
    hr=IIterator_HSTRING_MoveNext(iterator,&has);ok(hr==S_OK && !has,"End iterator moved past end.\n");
    hr=IIterator_HSTRING_get_Current(iterator,&copy);ok(hr==E_BOUNDS && !copy,"End iterator returned a value.\n");
    IIterator_HSTRING_Release(iterator);
}
START_TEST(vector) {test_strings(FALSE);test_strings(TRUE);}
