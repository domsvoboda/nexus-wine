/* SPDX-License-Identifier: LGPL-2.1-or-later */
#define COBJMACROS
#include <stddef.h>
#include "initguid.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Security_Credentials
#include "windows.security.credentials.h"
#define WIDL_using_Windows_Security_Authentication_Web_Core
#include "windows.security.authentication.web.core.h"

/* The Microsoft WinRT ABI has six IInspectable entries before these methods. */
_Static_assert(offsetof(IWebAuthenticationCoreManagerStaticsVtbl, FindAccountProviderAsync) == 11 * sizeof(void *), "provider lookup ABI");
_Static_assert(offsetof(IWebAuthenticationCoreManagerStaticsVtbl, GetTokenSilentlyWithWebAccountAsync) == 7 * sizeof(void *), "account-specific silent ABI");
_Static_assert(offsetof(IWebTokenRequestFactoryVtbl, CreateWithProvider) == 8 * sizeof(void *), "request factory ABI");
_Static_assert(offsetof(IWebTokenRequestVtbl, get_Properties) == 10 * sizeof(void *), "request properties ABI");
_Static_assert(offsetof(IWebTokenRequestResultVtbl, get_ResponseStatus) == 7 * sizeof(void *), "result status ABI");
_Static_assert(offsetof(IWebAccount2Vtbl, get_Id) == 6 * sizeof(void *), "account ID ABI");
_Static_assert(offsetof(IWebTokenResponseVtbl, get_Properties) == 9 * sizeof(void *), "response properties ABI");

int main(void) { return 0; }
