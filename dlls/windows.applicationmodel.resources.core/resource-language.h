/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __WINE_PACKAGE_RESOURCE_LANGUAGE_H
#define __WINE_PACKAGE_RESOURCE_LANGUAGE_H

/* Language qualifier selected by the package resource resolver. */
struct selected_resource_language
{
    WCHAR name[LOCALE_NAME_MAX_LENGTH];
    unsigned int fallback;
    BOOL matches;
};

#endif
