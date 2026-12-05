#pragma once

#include <stdbool.h>
#include <stddef.h>

/* True when [s, s+n) is well-formed UTF-8 with no overlong encodings,
 * surrogates, or code points above U+10FFFF. n may exclude a trailing NUL. */
bool utf8_ok(const char *s, size_t n);

/* Copy src into dst, stopping on a character boundary so the result fits
 * in dst_size bytes including the terminating NUL. Returns false when src
 * is not valid UTF-8 or dst_size is 0. */
bool utf8_copy_fit(char *dst, size_t dst_size, const char *src, size_t src_len);
