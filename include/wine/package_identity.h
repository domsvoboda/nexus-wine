/* SPDX-License-Identifier: LGPL-2.1-or-later */

#ifndef __WINE_PACKAGE_IDENTITY_H
#define __WINE_PACKAGE_IDENTITY_H

#include "windef.h"

/* Publisher IDs encode the first 64 bits of the publisher's SHA-256 hash. */
static inline void encode_package_publisher_id( const BYTE *hash, WCHAR *publisher_id )
{
    static const WCHAR alphabet[] = L"0123456789abcdefghjkmnpqrstvwxyz";
    unsigned int i, j;

    for (i = 0; i < 13; ++i)
    {
        unsigned int value = 0;
        for (j = 0; j < 5; ++j)
        {
            unsigned int bit = i * 5 + j;
            value = (value << 1) | (bit < 64 ? (hash[bit / 8] >> (7 - bit % 8)) & 1 : 0);
        }
        publisher_id[i] = alphabet[value];
    }
    publisher_id[13] = 0;
}

#endif /* __WINE_PACKAGE_IDENTITY_H */
