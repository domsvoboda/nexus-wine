/* LoadPackagedLibrary must stay within the declared prepared package graph. */
#include <windows.h>
#include <appmodel.h>
#include <stdio.h>
#include <wchar.h>

static unsigned checks, failures;
#define CHECK(value) do { ++checks; if (!(value)) { ++failures; printf("FAIL line %u error=%lu\n", __LINE__, GetLastError()); } } while (0)
static void load(const WCHAR *name, const WCHAR *suffix)
{
    WCHAR path[1024];
    HMODULE module = LoadPackagedLibrary(name, 0);
    CHECK(!!module);
    if (!module) return;
    CHECK(GetModuleFileNameW(module, path, ARRAYSIZE(path)) > 0);
    CHECK(wcslen(path) >= wcslen(suffix) && !wcsicmp(path + wcslen(path) - wcslen(suffix), suffix));
    FreeLibrary(module);
}
int main(int argc, char **argv)
{
    WCHAR root[1024];
    UINT32 length = ARRAYSIZE(root);
    HMODULE module;
    BOOL missing = argc > 1;
    CHECK(GetCurrentPackagePath(&length, root) == ERROR_SUCCESS);
    wcscat(root, L"\\factory.dll");
    load(L"factory", root);
    load(L"modules.with.dots/nested", L"\\modules.with.dots\\nested.dll");
    CHECK(!LoadPackagedLibrary(L"factory.", 0));
    CHECK(!LoadPackagedLibrary(L"factory.other", 0));
    CHECK(!LoadPackagedLibrary(L"../factory", 0));
    load(L"factory.dll", root); /* Main package wins over an identical name. */
    if (missing)
    {
        CHECK(!LoadPackagedLibrary(L"dependency.dll", 0));
        CHECK(!LoadPackagedLibrary(L"nested.dll", 0));
    }
    else
    {
        load(L"dependency.dll", L"\\framework\\dependency.dll");
        load(L"nested.dll", L"\\nested\\nested.dll");
    }
    CHECK(!LoadPackagedLibrary(L"undeclared.dll", 0));
    CHECK(!LoadPackagedLibrary(L"..\\dependency.dll", 0));
    CHECK(!LoadPackagedLibrary(L"dependency.dll", 1));
    module = LoadPackagedLibrary(L"broken.dll", 0);
    CHECK(!module && GetLastError() == ERROR_BAD_EXE_FORMAT);
    if (module) FreeLibrary(module);
    printf("PACKAGED_LIBRARY checks=%u failures=%u\n", checks, failures);
    return failures ? 1 : 0;
}
