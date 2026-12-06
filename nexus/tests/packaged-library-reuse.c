/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <windows.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s error=%lu\n",__LINE__,#c,GetLastError()); return 1; } } while(0)
int wmain(int argc, WCHAR **argv) {
 HMODULE first, again, outside;
 CHECK(argc==2);
 first=LoadPackagedLibrary(L"modules/reuse.dll",0);CHECK(first);
 again=LoadPackagedLibrary(L"reuse.dll",0);CHECK(again==first);
 FreeLibrary(first);CHECK(GetModuleHandleW(L"reuse.dll")==again);
 FreeLibrary(again);CHECK(!GetModuleHandleW(L"reuse.dll"));
 outside=LoadLibraryW(argv[1]);CHECK(outside);
 CHECK(!LoadPackagedLibrary(L"outside.dll",0));
 CHECK(GetModuleHandleW(L"outside.dll")==outside);FreeLibrary(outside);
 CHECK(!LoadPackagedLibrary(L"../outside.dll",0));
 CHECK(!LoadPackagedLibrary(L"reuse.dll",1));
 puts("PASS packaged loaded-module reuse, reference counting, outside-module rejection");return 0;
}
