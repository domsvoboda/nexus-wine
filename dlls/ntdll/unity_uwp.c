/* Unity .NET Native bridge compatibility.
 *
 * Copyright 2026
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include <stdarg.h>
#include <string.h>
#include "windef.h"
#include "winternl.h"
#include "wine/debug.h"

#if defined(__x86_64__) && !defined(__arm64ec__)
WINE_DEFAULT_DEBUG_CHANNEL(unity_uwp);

static void *image_data( BYTE *base, SIZE_T size, SIZE_T rva, SIZE_T length )
{
    if (rva > size || length > size - rva) return NULL;
    return base + rva;
}

static BOOL import_name_is( BYTE *base, SIZE_T size, SIZE_T rva, const char *name )
{
    const char *str = image_data( base, size, rva, strlen(name) + 1 );
    return str && !_stricmp( str, name );
}

static BOOL imports_native_metadata( BYTE *base, SIZE_T size, DWORD rva )
{
    const IMAGE_THUNK_DATA64 *thunk;
    const IMAGE_IMPORT_BY_NAME *name;

    if (!rva) return FALSE;
    while ((thunk = image_data( base, size, rva, sizeof(*thunk) )) && thunk->u1.AddressOfData)
    {
        if (!IMAGE_SNAP_BY_ORDINAL64(thunk->u1.Ordinal) &&
            thunk->u1.AddressOfData <= ~(DWORD)0 &&
            (name = image_data( base, size, thunk->u1.AddressOfData,
                    offsetof(IMAGE_IMPORT_BY_NAME, Name) + sizeof("$NEAT$") )) &&
            !memcmp( name->Name, "$NEAT$", sizeof("$NEAT$") ))
            return TRUE;
        if (rva > ~(DWORD)0 - sizeof(*thunk)) break;
        rva += sizeof(*thunk);
    }
    return FALSE;
}

static BOOL is_unity_native_bridge( BYTE *base, SIZE_T size, const IMAGE_NT_HEADERS64 *nt )
{
    const IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    const IMAGE_IMPORT_DESCRIPTOR *imports;
    BOOL unity = FALSE, runtime = FALSE, metadata = FALSE;
    unsigned int i;

    if (nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_IMPORT || !dir->VirtualAddress ||
        !(imports = image_data( base, size, dir->VirtualAddress, dir->Size ))) return FALSE;
    for (i = 0; i < dir->Size / sizeof(*imports) && imports[i].Name; ++i)
    {
        if (import_name_is( base, size, imports[i].Name, "UnityEngineDelegates.dll" )) unity = TRUE;
        else if (import_name_is( base, size, imports[i].Name, "mrt100_app.dll" )) runtime = TRUE;
        else if (import_name_is( base, size, imports[i].Name, "SharedLibrary.dll" ))
            metadata = imports_native_metadata( base, size, imports[i].OriginalFirstThunk );
    }
    return unity && runtime && metadata;
}
#endif

unsigned int unity_uwp_fixup_module( void *module, SIZE_T image_size )
{
#if defined(__x86_64__) && !defined(__arm64ec__)
    /* Unity 5.3's AssemblyConverter AddInvokeMethodClassMethod emits these
     * x86 offsets even for x64: DotNetMethod.parameters=24, DotNetType.typeId=4.
     * Native x64 uses 48 and 8. Correct the reads, retaining the generated
     * GetTypeInfo/IsAssignableFrom checks and the original invocation body.
     * The import markers restrict this to Unity's .NET Native bridge, and the
     * complete read sequence plus type-lookup call restricts the code match. */
    static const BYTE reads[] = {0x48,0x8b,0x4b,0x18,0x48,0x8b,0x11,0x8b,0x4a,0x04,0xe8};
    const IMAGE_DOS_HEADER *dos = image_data( module, image_size, 0, sizeof(*dos) );
    const IMAGE_NT_HEADERS64 *nt;
    const IMAGE_SECTION_HEADER *sections;
    BYTE *base = module, *code;
    SIZE_T length, j;
    unsigned int i, count = 0;

    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE ||
        !(nt = image_data( base, image_size, dos->e_lfanew, sizeof(*nt) )) ||
        nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->FileHeader.SizeOfOptionalHeader < sizeof(nt->OptionalHeader) ||
        !is_unity_native_bridge( base, image_size, nt )) return 0;
    if (nt->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR &&
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress) return 0;
    sections = image_data( base, image_size, (const BYTE *)IMAGE_FIRST_SECTION(nt) - base,
            nt->FileHeader.NumberOfSections * sizeof(*sections) );
    if (!sections) return 0;

    for (i = 0; i < nt->FileHeader.NumberOfSections; ++i)
    {
        if (!(sections[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        length = sections[i].Misc.VirtualSize;
        code = image_data( base, image_size, sections[i].VirtualAddress, length );
        if (!code || length < sizeof(reads) + sizeof(INT32)) continue;
        for (j = 0; j <= length - sizeof(reads) - sizeof(INT32); ++j)
        {
            void *address;
            SIZE_T protect_size;
            ULONG old_protect, ignored;
            NTSTATUS status;
            INT32 displacement;
            INT64 target;

            if (memcmp( code + j, reads, sizeof(reads) )) continue;
            memcpy( &displacement, code + j + sizeof(reads), sizeof(displacement) );
            target = (INT64)sections[i].VirtualAddress + j + sizeof(reads) + sizeof(displacement) + displacement;
            if (target < sections[i].VirtualAddress || target >= (INT64)sections[i].VirtualAddress + length)
                continue;
            address = code + j;
            protect_size = sizeof(reads);
            if (NtProtectVirtualMemory( NtCurrentProcess(), &address, &protect_size,
                    PAGE_EXECUTE_READWRITE, &old_protect )) continue;
            code[j + 3] = 48;
            code[j + 9] = 8;
            status = NtProtectVirtualMemory( NtCurrentProcess(), &address, &protect_size, old_protect, &ignored );
            if (status) ERR( "Could not restore Unity bridge code protection, status %#lx.\n", status );
            NtFlushInstructionCache( NtCurrentProcess(), code + j, sizeof(reads) );
            TRACE( "Corrected Unity .NET Native x64 parameter offsets at %p.\n", code + j );
            ++count;
        }
    }
    return count;
#else
    return 0;
#endif
}
