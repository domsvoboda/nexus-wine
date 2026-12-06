#include <windows.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    HMODULE module = LoadLibraryA("cookie.dll");
    const ULONG_PTR *cookie;
    MEMORY_BASIC_INFORMATION info;

    if (!module) { printf("LoadLibrary failed: %lu\n", GetLastError()); return 1; }
    cookie = (const ULONG_PTR *)GetProcAddress(module, "test_cookie");
    if (!cookie || !VirtualQuery(cookie, &info, sizeof(info))) return 2;
    printf("cookie changed: %s; protection: 0x%lx\n",
           *cookie != 0x00002b992ddfa232ULL ? "yes" : "no", info.Protect);
    if (*cookie == 0x00002b992ddfa232ULL ||
        info.Protect != (argc > 1 ? PAGE_EXECUTE_READ : PAGE_READONLY)) return 3;
    FreeLibrary(module);
    return 0;
}
