/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <stddef.h>
#include <string.h>
#include "windows.h"
#include "wine/test.h"

extern unsigned int unity_uwp_fixup_module( void *, SIZE_T );

/* Native x64 layouts from BridgeInterface.DotNetType and DotNetMethod.
 * The old generator's InvokeMethodClass instead reads offsets 24 and 4. */
struct dotnet_type
{
    INT64 managed_handle;
    INT32 type_id, class_id;
};
struct dotnet_method
{
    INT64 method, name;
    INT32 flags;
    struct dotnet_type *declaring_type, *return_type;
    UINT64 parameter_count;
    struct dotnet_type **parameters;
};
C_ASSERT( offsetof(struct dotnet_type, type_id) == 8 );
C_ASSERT( offsetof(struct dotnet_method, parameters) == 48 );

static const BYTE validator[] =
{
    0x53,                           /* push rbx */
    0x48,0x89,0xcb,                 /* mov rbx,rcx (native method) */
    0x48,0x8b,0x4b,0x18,            /* mov rcx,[rbx+24] */
    0x48,0x8b,0x11,                 /* mov rdx,[rcx] */
    0x8b,0x4a,0x04,                 /* mov ecx,[rdx+4] */
    0xe8,0x02,0,0,0,                /* call type lookup */
    0x5b,0xc3,                      /* pop rbx; ret */
    0x89,0xc8,0xc3                  /* type lookup: mov eax,ecx; ret */
};

static BYTE *make_image(void)
{
    BYTE *base = VirtualAlloc(NULL, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    IMAGE_DOS_HEADER *dos = (void *)base;
    IMAGE_NT_HEADERS64 *nt = (void *)(base + 0x80);
    IMAGE_IMPORT_DESCRIPTOR *imports = (void *)(base + 0x400);
    IMAGE_THUNK_DATA64 *thunk = (void *)(base + 0x700);
    IMAGE_IMPORT_BY_NAME *name = (void *)(base + 0x900);
    IMAGE_SECTION_HEADER *section;
    DWORD old;

    if (!base) return NULL;
    dos->e_magic = IMAGE_DOS_SIGNATURE;
    dos->e_lfanew = 0x80;
    nt->Signature = IMAGE_NT_SIGNATURE;
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    nt->FileHeader.NumberOfSections = 1;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(nt->OptionalHeader);
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt->OptionalHeader.SizeOfImage = 0x3000;
    nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = 0x400;
    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size = 4 * sizeof(*imports);
    imports[0].Name = 0x500;
    imports[0].OriginalFirstThunk = 0x700;
    imports[0].FirstThunk = 0x800;
    imports[1].Name = 0x540;
    imports[2].Name = 0x580;
    strcpy((char *)base + 0x500, "SharedLibrary.dll");
    strcpy((char *)base + 0x540, "mrt100_app.dll");
    strcpy((char *)base + 0x580, "UnityEngineDelegates.dll");
    thunk[0].u1.AddressOfData = 0x900;
    strcpy((char *)name->Name, "$NEAT$");
    section = IMAGE_FIRST_SECTION(nt);
    section->VirtualAddress = 0x1000;
    section->Misc.VirtualSize = sizeof(validator);
    section->Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_EXECUTE;
    memcpy(base + 0x1000, validator, sizeof(validator));
    VirtualProtect(base + 0x1000, 0x1000, PAGE_EXECUTE_READ, &old);
    return base;
}

START_TEST(unity_uwp_bridge)
{
    UINT32 opaque_handle[2] = {0, 0};
    struct dotnet_type declaring = {(INT64)(UINT_PTR)opaque_handle, 17, -1};
    struct dotnet_type argument = {0, 1558, -1};
    struct dotnet_type *parameters[] = {&argument};
    struct dotnet_method method = {0, 0, 0, &declaring, NULL, 1, parameters};
    UINT32 (WINAPI *read_type)(struct dotnet_method *);
    MEMORY_BASIC_INFORMATION info;
    IMAGE_NT_HEADERS64 *nt;
    BYTE *image;
    unsigned int count;
    DWORD old;
    INT32 displacement = 0x7fffffff;

    image = make_image();
    ok(!!image, "Image allocation failed.\n");
    if (!image) return;
    read_type = (void *)(image + 0x1000);
    ok(read_type(&method) == 0, "The fixture did not reproduce the null type lookup.\n");
    count = unity_uwp_fixup_module(image, 0x3000);
    ok(count == 1, "Expected one bridge correction, got %u.\n", count);
    ok(read_type(&method) == argument.type_id, "Read %u instead of declared parameter type %u.\n",
            read_type(&method), argument.type_id);
    VirtualQuery(image + 0x1000, &info, sizeof(info));
    ok(info.Protect == PAGE_EXECUTE_READ, "Code protection changed to %#lx.\n", info.Protect);
    ok(!unity_uwp_fixup_module(image, 0x3000), "Correction was not idempotent.\n");
    VirtualFree(image, 0, MEM_RELEASE);

    image = make_image();
    strcpy((char *)image + 0x580, "OtherEngine.dll");
    ok(!unity_uwp_fixup_module(image, 0x3000), "Modified a non-Unity module.\n");
    ok(!memcmp(image + 0x1000, validator, sizeof(validator)), "Unrelated code changed.\n");
    strcpy((char *)image + 0x580, "UnityEngineDelegates.dll");
    strcpy((char *)image + 0x902, "Other");
    ok(!unity_uwp_fixup_module(image, 0x3000), "Modified a module without the Native import marker.\n");
    strcpy((char *)image + 0x902, "$NEAT$");
    nt = (void *)(image + 0x80);
    IMAGE_FIRST_SECTION(nt)->Characteristics &= ~IMAGE_SCN_MEM_EXECUTE;
    ok(!unity_uwp_fixup_module(image, 0x3000), "Modified a non-executable section.\n");
    IMAGE_FIRST_SECTION(nt)->Characteristics |= IMAGE_SCN_MEM_EXECUTE;
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_I386;
    ok(!unity_uwp_fixup_module(image, 0x3000), "Modified a non-x64 module.\n");
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    VirtualProtect(image + 0x1000, 0x1000, PAGE_EXECUTE_READWRITE, &old);
    memcpy(image + 0x1000 + 15, &displacement, sizeof(displacement));
    VirtualProtect(image + 0x1000, 0x1000, old, &old);
    ok(!unity_uwp_fixup_module(image, 0x3000), "Modified reads with a call outside the code section.\n");
    ok(!unity_uwp_fixup_module(image, 0x100), "Accepted a truncated image.\n");
    VirtualFree(image, 0, MEM_RELEASE);
}
