#pragma once

#include <stddef.h>
#include <stdint.h>

#define BADGE_PAGE_CAP 48
#define BADGE_FACE_COUNT 2

typedef struct {
    char brand[BADGE_PAGE_CAP];
    char name[BADGE_PAGE_CAP];
    char org[BADGE_PAGE_CAP];
    char role[BADGE_PAGE_CAP];
} badge_face_t;

typedef struct {
    badge_face_t face[BADGE_FACE_COUNT];
} badge_pages_t;

void badge_pages_defaults(badge_pages_t *pages);
void badge_pages_set(badge_pages_t *pages, int face, int field, const char *text, size_t len);
