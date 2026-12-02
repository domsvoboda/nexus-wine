/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdlib.h>
#include "request_body.h"

static int base64_value(uint16_t ch)
{
    if (ch >= 'A' && ch <= 'Z') return ch - 'A';
    if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' && ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return -1;
}

enum web_auth_decode_result web_auth_decode_request_body(const uint16_t *text, size_t length,
        uint8_t **bytes, size_t *byte_count)
{
    size_t i, size, pos = 0, padding = 0;
    uint8_t *out;
    int a, b, c, d;

    if (!bytes || !byte_count) return WEB_AUTH_DECODE_INVALID;
    *bytes = NULL;
    *byte_count = 0;
    if ((!text && length) || (length & 3)) return WEB_AUTH_DECODE_INVALID;
    if (!length) return WEB_AUTH_DECODE_OK;
    if (length / 4 > (WEB_AUTH_MAX_BODY_SIZE + 2u) / 3u) return WEB_AUTH_DECODE_TOO_LARGE;
    if (text[length - 1] == '=') ++padding;
    if (text[length - 2] == '=') ++padding;
    size = length / 4 * 3 - padding;
    if (size > WEB_AUTH_MAX_BODY_SIZE) return WEB_AUTH_DECODE_TOO_LARGE;
    if (!(out = malloc(size ? size : 1))) return WEB_AUTH_DECODE_NO_MEMORY;

    for (i = 0; i < length; i += 4)
    {
        a = base64_value(text[i]);
        b = base64_value(text[i + 1]);
        c = text[i + 2] == '=' ? -2 : base64_value(text[i + 2]);
        d = text[i + 3] == '=' ? -2 : base64_value(text[i + 3]);
        if (a < 0 || b < 0 || c == -1 || d == -1 ||
            (c == -2 && (d != -2 || (b & 15))) ||
            (d == -2 && c >= 0 && (c & 3)) ||
            (i + 4 != length && (c == -2 || d == -2)))
        {
            free(out);
            return WEB_AUTH_DECODE_INVALID;
        }
        out[pos++] = (a << 2) | (b >> 4);
        if (c >= 0) out[pos++] = (b << 4) | (c >> 2);
        if (d >= 0) out[pos++] = (c << 6) | d;
    }
    *bytes = out;
    *byte_count = pos;
    return WEB_AUTH_DECODE_OK;
}
