#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BADGE_FIELD_NAME 0
#define BADGE_FIELD_NAME_LATIN 1
#define BADGE_FIELD_CREDENTIALS 2
#define BADGE_FIELD_TITLE 3
#define BADGE_FIELD_ORG 4
#define BADGE_FIELD_STATUS 5
#define BADGE_FIELD_EMAIL 6
#define BADGE_FIELD_PHONE 7
#define BADGE_FIELD_URL 8
#define BADGE_FIELD_COUNT 9
#define BADGE_FIELD_CAP 96

#define BADGE_PAGE_CARD 0
#define BADGE_PAGE_QR 1
#define BADGE_PAGE_CONTACT 2
#define BADGE_PAGE_COUNT 3

typedef struct {
    char field[BADGE_FIELD_COUNT][BADGE_FIELD_CAP];
} badge_profile_t;

void badge_profile_defaults(badge_profile_t *profile);
bool badge_profile_set(badge_profile_t *profile, int field, const char *utf8, size_t len);
bool badge_profile_save(const badge_profile_t *profile, uint8_t *out, size_t cap, size_t *out_len);
bool badge_profile_load(badge_profile_t *profile, const uint8_t *in, size_t len);

int badge_page_step(int page, int delta);

/* Full vCard 3.0 for the on-screen QR fallback. */
bool badge_vcard(const badge_profile_t *profile, char *out, size_t cap, size_t *out_len);
/* Shorter vCard that has to fit an NTAG213 NDEF record (payload <= 128). */
bool badge_vcard_nfc(const badge_profile_t *profile, char *out, size_t cap, size_t *out_len);
