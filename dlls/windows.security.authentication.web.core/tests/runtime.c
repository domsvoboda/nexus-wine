/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "initguid.h"
#include "../private.h"
#include <stdlib.h>
int main(int argc, char **argv)
{
    struct web_auth_runtime runtime;
    HRESULT hr;
    int expect = argc > 1 ? atoi(argv[1]) : 0;
    if (web_auth_open_runtime(NULL) != E_POINTER) return 1;
    hr = web_auth_open_runtime(&runtime);
    if ((expect == 1 && FAILED(hr)) || (expect == 0 && SUCCEEDED(hr)) || (expect == 2 && hr != E_NOINTERFACE)) return 2;
    if (SUCCEEDED(hr) && (!runtime.module || !runtime.resolve_account || !runtime.api.request)) return 3;
    web_auth_close_runtime(&runtime);
    if (runtime.module || runtime.api.open || runtime.resolve_account) return 4;
    return 0;
}
