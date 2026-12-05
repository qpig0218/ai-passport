#include "badge_pages.h"

#include "utf8_util.h"

#include <string.h>

void badge_pages_defaults(badge_pages_t *pages)
{
    if (pages == NULL) return;
    memset(pages, 0, sizeof(*pages));
    strncpy(pages->face[0].brand, "本一科技", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[0].name, "廖家德", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[0].org, "本一科技", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[0].role, "共同創辦人暨技術長", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[1].brand, "THE ONE AITECH", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[1].name, "ADER", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[1].org, "The One AITech", BADGE_PAGE_CAP - 1);
    strncpy(pages->face[1].role, "CTO // Co-founder", BADGE_PAGE_CAP - 1);
}

void badge_pages_set(badge_pages_t *pages, int face, int field, const char *text, size_t len)
{
    char *dst;
    if (pages == NULL || text == NULL || face < 0 || face >= BADGE_FACE_COUNT || field < 0 || field > 3) return;
    dst = pages->face[face].brand;
    dst += (size_t)field * BADGE_PAGE_CAP;
    if (len >= BADGE_PAGE_CAP) len = BADGE_PAGE_CAP - 1;
    while (len > 0 && !utf8_ok(text, len)) len--;
    memcpy(dst, text, len);
    dst[len] = '\0';
}
