#include <windows.h>
#include <stdio.h>
#include <stddef.h>
#include "../../../../include/delayloadhandler.h"

typedef void *(WINAPI *resolve_fn)(void *, const IMAGE_DELAYLOAD_DESCRIPTOR *,
        PDELAYLOAD_FAILURE_DLL_CALLBACK, PDELAYLOAD_FAILURE_SYSTEM_ROUTINE, IMAGE_THUNK_DATA *, ULONG);

static int reason, name_ok;
static void *WINAPI failure_hook(ULONG event, DELAYLOAD_INFO *info)
{
    reason = event;
    name_ok = info->TargetApiDescriptor.ImportDescribedByName &&
              !strcmp(info->TargetApiDescriptor.Description.Name, "GetTickCount");
    return NULL;
}

static void *WINAPI system_hook(const char *dll, const char *name)
{
    if (!strcmp(dll, "missing-for-delay-test.dll") && !strcmp(name, "GetTickCount"))
        return (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), name);
    return NULL;
}

int main(void)
{
    struct image {
        IMAGE_DELAYLOAD_DESCRIPTOR desc;
        HMODULE module;
        IMAGE_THUNK_DATA iat, names;
        char dll[32];
        struct { WORD hint; char name[16]; } import;
    } image = {0};
    resolve_fn resolve = (resolve_fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "ResolveDelayLoadedAPI");
    void *result;
    if (!resolve) return 2;
    strcpy(image.dll, "missing-for-delay-test.dll");
    strcpy(image.import.name, "GetTickCount");
    image.desc.DllNameRVA = offsetof(struct image, dll);
    image.desc.ModuleHandleRVA = offsetof(struct image, module);
    image.desc.ImportAddressTableRVA = offsetof(struct image, iat);
    image.desc.ImportNameTableRVA = offsetof(struct image, names);
    image.names.u1.AddressOfData = offsetof(struct image, import);
    result = resolve(&image, &image.desc, failure_hook, system_hook, &image.iat, 0);
    printf("notification: %d; resolved: %s\n", reason,
           result == (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetTickCount") ? "yes" : "no");
    return reason != 4 || !name_ok || result != (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetTickCount");
}
