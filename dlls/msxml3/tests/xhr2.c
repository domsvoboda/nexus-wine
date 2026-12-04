/* XML HTTP custom response stream delivery. */
#define COBJMACROS
#include "winsock2.h"
#include "initguid.h"
#include "msxml6.h"
#include "wine/test.h"

static const BYTE payload[] = {'a', 0, 'b', 0xff, 'c', '\r', '\n'};
struct sink
{
    ISequentialStream iface;
    LONG refs;
    BYTE bytes[32];
    ULONG size, final_writes;
    BOOL fail;
};
static HRESULT WINAPI sink_query(ISequentialStream *iface, REFIID iid, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_ISequentialStream)) return E_NOINTERFACE;
    *out = iface; ISequentialStream_AddRef(iface); return S_OK;
}
static ULONG WINAPI sink_addref(ISequentialStream *iface)
{ return InterlockedIncrement(&CONTAINING_RECORD(iface, struct sink, iface)->refs); }
static ULONG WINAPI sink_release(ISequentialStream *iface)
{ return InterlockedDecrement(&CONTAINING_RECORD(iface, struct sink, iface)->refs); }
static HRESULT WINAPI sink_read(ISequentialStream *iface, void *buffer, ULONG size, ULONG *read)
{ ok(0, "Custom response stream must never be read.\n"); return E_NOTIMPL; }
static HRESULT WINAPI sink_write(ISequentialStream *iface, const void *buffer, ULONG size, ULONG *written)
{
    struct sink *sink = CONTAINING_RECORD(iface, struct sink, iface);
    *written = 0;
    if (sink->fail) return STG_E_WRITEFAULT;
    if (!size) { ++sink->final_writes; return S_OK; }
    size = min(size, 3); /* Exercise successful partial writes. */
    if (size > sizeof(sink->bytes) - sink->size) return STG_E_MEDIUMFULL;
    memcpy(sink->bytes + sink->size, buffer, size);
    sink->size += size; *written = size;
    return S_OK;
}
static const ISequentialStreamVtbl sink_vtbl = {sink_query, sink_addref, sink_release, sink_read, sink_write};

struct callback
{
    IXMLHTTPRequest2Callback iface;
    LONG refs;
    HANDLE event;
    struct sink *sink;
    HRESULT error;
    unsigned headers, responses;
};
static HRESULT WINAPI callback_query(IXMLHTTPRequest2Callback *iface, REFIID iid, void **out)
{
    *out = NULL;
    if (!IsEqualGUID(iid, &IID_IUnknown) && !IsEqualGUID(iid, &IID_IXMLHTTPRequest2Callback)) return E_NOINTERFACE;
    *out = iface; IXMLHTTPRequest2Callback_AddRef(iface); return S_OK;
}
static ULONG WINAPI callback_addref(IXMLHTTPRequest2Callback *iface)
{ return InterlockedIncrement(&CONTAINING_RECORD(iface, struct callback, iface)->refs); }
static ULONG WINAPI callback_release(IXMLHTTPRequest2Callback *iface)
{ return InterlockedDecrement(&CONTAINING_RECORD(iface, struct callback, iface)->refs); }
static HRESULT WINAPI callback_redirect(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *request, const WCHAR *url)
{ return S_OK; }
static HRESULT WINAPI callback_headers(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *request, DWORD status, const WCHAR *text)
{
    struct callback *callback = CONTAINING_RECORD(iface, struct callback, iface);
    ok(status == 200, "Unexpected HTTP status %lu.\n", status);
    {
        WCHAR *headers = NULL, *value = NULL;
        HRESULT hr = IXMLHTTPRequest2_GetAllResponseHeaders(request, &headers);
        ok(hr == S_OK && headers && wcsstr(headers,L"Content-Length"), "Missing response headers %#lx.\n",hr);
        if (SUCCEEDED(hr))
        {
            CoTaskMemFree(headers);
            hr = IXMLHTTPRequest2_GetResponseHeader(request,L"Content-Length",&value);
            ok(hr == S_OK && value && !wcscmp(value,L"7"), "Wrong response header %#lx.\n",hr);
            CoTaskMemFree(value);
        }
    }
    ++callback->headers; return S_OK;
}
static HRESULT WINAPI callback_data(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *request, ISequentialStream *stream)
{ return S_OK; }
static HRESULT WINAPI callback_response(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *request, ISequentialStream *stream)
{
    struct callback *callback = CONTAINING_RECORD(iface, struct callback, iface);
    ok(callback->sink->final_writes == 1, "Response callback preceded final zero-byte write.\n");
    ++callback->responses; SetEvent(callback->event); return S_OK;
}
static HRESULT WINAPI callback_error(IXMLHTTPRequest2Callback *iface, IXMLHTTPRequest2 *request, HRESULT error)
{
    struct callback *callback = CONTAINING_RECORD(iface, struct callback, iface);
    callback->error = error; SetEvent(callback->event); return S_OK;
}
static const IXMLHTTPRequest2CallbackVtbl callback_vtbl = {callback_query, callback_addref, callback_release,
    callback_redirect, callback_headers, callback_data, callback_response, callback_error};

static DWORD WINAPI serve(void *arg)
{
    SOCKET listener = *(SOCKET *)arg, client;
    char buffer[4096], *body;
    int used = 0, count;
    const char header[] = "HTTP/1.1 200 OK\r\nContent-Length: 7\r\nConnection: close\r\n\r\n";
    client = accept(listener, NULL, NULL);
    if (client != INVALID_SOCKET)
    {
        do
        {
            count = recv(client, buffer + used, sizeof(buffer) - used - 1, 0);
            if (count <= 0) break;
            used += count; buffer[used] = 0;
            body = strstr(buffer,"\r\n\r\n");
        } while (!body && used < sizeof(buffer)-1);
        if (body && !memcmp(buffer,"POST ",5))
        {
            int offset = body + 4 - buffer;
            while (used - offset < sizeof(payload) && used < sizeof(buffer)-1)
            {
                count = recv(client, buffer + used, sizeof(buffer) - used - 1, 0);
                if (count <= 0) break;
                used += count;
            }
            ok(strstr(buffer,"Content-Length: 7\r\n") != NULL, "Incorrect binary request length.\n");
            ok(used - offset == sizeof(payload) && !memcmp(buffer + offset,payload,sizeof(payload)),
                    "Binary request body corrupted.\n");
        }
        send(client, header, sizeof(header)-1, 0);
        send(client, (const char *)payload, sizeof(payload), 0);
        closesocket(client);
    }
    return 0;
}
static void test_custom_stream(BOOL fail)
{
    struct sink sink = {{&sink_vtbl}, 1}, replaced = {{&sink_vtbl}, 1};
    struct callback callback = {{&callback_vtbl}, 1};
    struct sockaddr_in address = {0};
    IXMLHTTPRequest2 *request;
    IStream *body = NULL;
    ULONG written;
    WCHAR url[128];
    SOCKET listener;
    HANDLE thread;
    int length = sizeof(address), i;
    HRESULT hr;

    hr = CoCreateInstance(&CLSID_FreeThreadedXMLHTTP60, NULL, CLSCTX_INPROC_SERVER,
                         &IID_IXMLHTTPRequest2, (void **)&request);
    ok(hr == S_OK, "Create request failed %#lx.\n", hr);
    if (FAILED(hr)) return;
    hr = IXMLHTTPRequest2_SetCustomResponseStream(request, &replaced.iface);
    ok(hr == S_OK, "SetCustomResponseStream failed %#lx.\n", hr);
    if (FAILED(hr)) { IXMLHTTPRequest2_Release(request); return; }
    ok(replaced.refs == 2, "Stream was not retained.\n");
    hr = IXMLHTTPRequest2_SetCustomResponseStream(request, &sink.iface);
    ok(hr == S_OK && replaced.refs == 1, "Replacing stream failed %#lx.\n", hr);
    sink.fail = fail;
    callback.event = CreateEventW(NULL, TRUE, FALSE, NULL); callback.sink = &sink;
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    address.sin_family = AF_INET; address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    ok(!bind(listener, (struct sockaddr *)&address, sizeof(address)), "Bind failed.\n");
    getsockname(listener, (struct sockaddr *)&address, &length); listen(listener, 1);
    swprintf(url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/stream", ntohs(address.sin_port));
    thread = CreateThread(NULL, 0, serve, &listener, 0, NULL);
    hr = IXMLHTTPRequest2_Open(request, fail ? L"GET" : L"POST", url, &callback.iface, NULL, NULL, NULL, NULL);
    ok(hr == S_OK, "Open failed %#lx.\n", hr);
    if (!fail)
    {
        CreateStreamOnHGlobal(NULL,TRUE,&body);
        IStream_Write(body,payload,sizeof(payload),&written);
        hr = IXMLHTTPRequest2_SetRequestHeader(request,L"Content-Type",L"application/octet-stream");
        ok(hr == S_OK,"Setting request header failed %#lx.\n",hr);
    }
    hr = IXMLHTTPRequest2_Send(request, (ISequentialStream *)body, body ? sizeof(payload) : 0);
    if (body) IStream_Release(body);
    ok(hr == S_OK, "Send failed %#lx.\n", hr);
    ok(WaitForSingleObject(callback.event, 10000) == WAIT_OBJECT_0, "Response timed out.\n");
    ok(callback.headers == 1, "Expected one headers callback.\n");
    if (fail)
        ok(callback.error == STG_E_WRITEFAULT && !callback.responses, "Write failure lost: %#lx.\n", callback.error);
    else
    {
        ok(!callback.error && callback.responses == 1, "Wrong completion %#lx/%u.\n", callback.error, callback.responses);
        ok(sink.size == sizeof(payload) && !memcmp(sink.bytes, payload, sizeof(payload)), "Binary body corrupted.\n");
    }
    WaitForSingleObject(thread, 10000); CloseHandle(thread); closesocket(listener);
    IXMLHTTPRequest2_Release(request);
    /* The queue can release its final request reference just after signaling. */
    for (i=0; i<1000 && (sink.refs != 1 || callback.refs != 1); ++i) Sleep(10);
    ok(sink.refs == 1 && callback.refs == 1, "Request retained stream or callback.\n");
    CloseHandle(callback.event);
}
START_TEST(xhr2)
{
    WSADATA data;
    WSAStartup(MAKEWORD(2,2), &data); CoInitializeEx(NULL, COINIT_MULTITHREADED);
    test_custom_stream(FALSE); test_custom_stream(TRUE);
    CoUninitialize(); WSACleanup();
}
