#include "utf8_util.h"

#include <string.h>

static bool sequence(const unsigned char *s, size_t n, size_t i, size_t *len, unsigned *cp)
{
    unsigned char lead = s[i];
    size_t need;
    unsigned min_cp;
    unsigned value;

    if (lead < 0x80) {
        *len = 1;
        *cp = lead;
        return true;
    }
    if ((lead & 0xE0) == 0xC0) {
        need = 2;
        min_cp = 0x80;
        value = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        need = 3;
        min_cp = 0x800;
        value = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        need = 4;
        min_cp = 0x10000;
        value = lead & 0x07;
    } else {
        return false;
    }
    if (i + need > n) return false;
    for (size_t k = 1; k < need; k++) {
        unsigned char cont = s[i + k];
        if ((cont & 0xC0) != 0x80) return false;
        value = (value << 6) | (cont & 0x3F);
    }
    if (value < min_cp || value > 0x10FFFF) return false;
    if (value >= 0xD800 && value <= 0xDFFF) return false;
    *len = need;
    *cp = value;
    return true;
}

bool utf8_ok(const char *s, size_t n)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t i = 0;
    if (s == NULL && n != 0) return false;
    while (i < n) {
        size_t len = 0;
        unsigned cp = 0;
        if (!sequence(p, n, i, &len, &cp)) return false;
        i += len;
    }
    return true;
}

bool utf8_copy_fit(char *dst, size_t dst_size, const char *src, size_t src_len)
{
    const unsigned char *p;
    size_t i = 0;
    size_t written = 0;

    if (dst == NULL || dst_size == 0) return false;
    if (src == NULL) {
        if (src_len != 0) return false;
        dst[0] = '\0';
        return true;
    }
    if (!utf8_ok(src, src_len)) return false;

    p = (const unsigned char *)src;
    while (i < src_len) {
        size_t len = 0;
        unsigned cp = 0;
        if (!sequence(p, src_len, i, &len, &cp)) return false;
        if (written + len + 1 > dst_size) break;
        memcpy(dst + written, src + i, len);
        written += len;
        i += len;
    }
    dst[written] = '\0';
    return true;
}
