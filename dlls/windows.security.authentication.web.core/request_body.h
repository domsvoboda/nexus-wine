/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef WINE_WEB_AUTH_REQUEST_BODY_H
#define WINE_WEB_AUTH_REQUEST_BODY_H

#include <stddef.h>
#include <stdint.h>

#define WEB_AUTH_MAX_BODY_SIZE (16u * 1024u * 1024u)

enum web_auth_decode_result
{
    WEB_AUTH_DECODE_OK,
    WEB_AUTH_DECODE_INVALID,
    WEB_AUTH_DECODE_TOO_LARGE,
    WEB_AUTH_DECODE_NO_MEMORY,
};

/* Decodes an HSTRING's explicit UTF-16 code-unit sequence. On success the
 * caller owns *bytes, including for an empty body where it may be NULL. */
enum web_auth_decode_result web_auth_decode_request_body(const uint16_t *text, size_t length,
        uint8_t **bytes, size_t *byte_count);

#endif
