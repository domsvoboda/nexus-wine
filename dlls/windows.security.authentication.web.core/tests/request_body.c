/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../request_body.h"

static int check(const char *input, enum web_auth_decode_result expected,
        const uint8_t *value, size_t value_len)
{
    uint16_t *text;
    uint8_t *output = (void *)1;
    size_t len = strlen(input), output_len = 99, i;
    enum web_auth_decode_result result;

    if (!(text = malloc((len + 1) * sizeof(*text)))) return 1;
    for (i = 0; i <= len; ++i) text[i] = (unsigned char)input[i];
    result = web_auth_decode_request_body(text, len, &output, &output_len);
    free(text);
    if (result != expected || (result == WEB_AUTH_DECODE_OK &&
            (output_len != value_len || (value_len && memcmp(output, value, value_len)))) ||
            (result != WEB_AUTH_DECODE_OK && (output || output_len)))
    {
        fprintf(stderr, "unexpected decode result for '%s': %d, length %zu\n", input, result, output_len);
        free(output == (void *)1 ? NULL : output);
        return 1;
    }
    free(output);
    return 0;
}

int main(void)
{
    static const uint8_t binary[] = {0x00, 0xff, 0x80, 0x00};
    static const uint8_t one[] = {'M'}, two[] = {'M', 'a'};
    static const char *invalid[] = {"A", "A===", "=AAA", "AA=A", "AA==AAAA", "AB==", "AAB=", "AA A", "AA-A"};
    uint8_t *out = (void *)1;
    static const uint16_t embedded_nul[] = {'T', 'Q', 0, '='};
    static const uint16_t non_ascii[] = {'T', 'Q', 0x100, '='};
    size_t count = 1, i;
    int failures = 0;

    failures += check("", WEB_AUTH_DECODE_OK, NULL, 0);
    failures += check("TQ==", WEB_AUTH_DECODE_OK, one, sizeof(one));
    failures += check("TWE=", WEB_AUTH_DECODE_OK, two, sizeof(two));
    failures += check("AP+AAA==", WEB_AUTH_DECODE_OK, binary, sizeof(binary));
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        failures += check(invalid[i], WEB_AUTH_DECODE_INVALID, NULL, 0);
    if (web_auth_decode_request_body(NULL, 4, &out, &count) != WEB_AUTH_DECODE_INVALID || out || count) ++failures;
    if (web_auth_decode_request_body(embedded_nul, 4, &out, &count) != WEB_AUTH_DECODE_INVALID || out || count) ++failures;
    if (web_auth_decode_request_body(non_ascii, 4, &out, &count) != WEB_AUTH_DECODE_INVALID || out || count) ++failures;
    /* The length limit is checked before the input is accessed. */
    if (web_auth_decode_request_body(embedded_nul, ((WEB_AUTH_MAX_BODY_SIZE + 2u) / 3u + 1u) * 4u,
            &out, &count) != WEB_AUTH_DECODE_TOO_LARGE || out || count) ++failures;
    if (failures) fprintf(stderr, "%d request body checks failed\n", failures);
    return !!failures;
}
