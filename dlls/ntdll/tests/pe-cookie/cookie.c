#include <windows.h>

__declspec(dllexport) const ULONG_PTR test_cookie = 0x00002b992ddfa232ULL;
__declspec(dllexport) const IMAGE_LOAD_CONFIG_DIRECTORY64 test_load_config = {
    .Size = sizeof(IMAGE_LOAD_CONFIG_DIRECTORY64),
    .SecurityCookie = (ULONGLONG)&test_cookie,
};
