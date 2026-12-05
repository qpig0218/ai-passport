#include "badge_store.h"

#include "utf8_util.h"

#include <string.h>

static void put(badge_profile_t *profile, int field, const char *text)
{
    utf8_copy_fit(profile->field[field], BADGE_FIELD_CAP, text, strlen(text));
}

void badge_profile_defaults(badge_profile_t *profile)
{
    memset(profile, 0, sizeof(*profile));
    put(profile, BADGE_FIELD_NAME, "廖家德");
    put(profile, BADGE_FIELD_NAME_LATIN, "Chia-Te Liao");
    put(profile, BADGE_FIELD_CREDENTIALS, "MD, MSc, MPH, MBA, PhD");
    put(profile, BADGE_FIELD_TITLE, "CTO");
    put(profile, BADGE_FIELD_ORG, "The One AITech 本一科技");
    put(profile, BADGE_FIELD_STATUS, "在職");
    put(profile, BADGE_FIELD_EMAIL, "");
    put(profile, BADGE_FIELD_PHONE, "");
    put(profile, BADGE_FIELD_URL, "");
}

bool badge_profile_set(badge_profile_t *profile, int field, const char *utf8, size_t len)
{
    if (profile == NULL || field < 0 || field >= BADGE_FIELD_COUNT) return false;
    return utf8_copy_fit(profile->field[field], BADGE_FIELD_CAP, utf8, len);
}

static bool write_u16(uint8_t *out, size_t cap, size_t *used, uint16_t value)
{
    if (*used + 2 > cap) return false;
    out[(*used)++] = (uint8_t)(value & 0xFF);
    out[(*used)++] = (uint8_t)((value >> 8) & 0xFF);
    return true;
}

bool badge_profile_save(const badge_profile_t *profile, uint8_t *out, size_t cap, size_t *out_len)
{
    size_t used = 0;
    if (profile == NULL || out == NULL || out_len == NULL) return false;
    if (cap < 4) return false;
    out[used++] = 'B';
    out[used++] = 'D';
    out[used++] = 'G';
    out[used++] = '1';
    for (int i = 0; i < BADGE_FIELD_COUNT; i++) {
        size_t n = strlen(profile->field[i]);
        if (n > 0xFFFF || !utf8_ok(profile->field[i], n)) return false;
        if (!write_u16(out, cap, &used, (uint16_t)n)) return false;
        if (used + n > cap) return false;
        memcpy(out + used, profile->field[i], n);
        used += n;
    }
    *out_len = used;
    return true;
}

bool badge_profile_load(badge_profile_t *profile, const uint8_t *in, size_t len)
{
    size_t used = 4;
    if (profile == NULL || in == NULL || len < 4) return false;
    if (in[0] != 'B' || in[1] != 'D' || in[2] != 'G' || in[3] != '1') return false;
    memset(profile, 0, sizeof(*profile));
    for (int i = 0; i < BADGE_FIELD_COUNT; i++) {
        uint16_t n;
        if (used + 2 > len) return false;
        n = (uint16_t)in[used] | ((uint16_t)in[used + 1] << 8);
        used += 2;
        if ((size_t)n >= BADGE_FIELD_CAP || used + n > len) return false;
        if (!utf8_ok((const char *)(in + used), n)) return false;
        memcpy(profile->field[i], in + used, n);
        profile->field[i][n] = '\0';
        used += n;
    }
    return used == len;
}

int badge_page_step(int page, int delta)
{
    if (page < 0 || page >= BADGE_PAGE_COUNT) page = 0;
    page = (page + delta) % BADGE_PAGE_COUNT;
    if (page < 0) page += BADGE_PAGE_COUNT;
    return page;
}

static bool append(char *out, size_t cap, size_t *used, const char *text)
{
    size_t n = strlen(text);
    if (*used + n + 1 > cap) return false;
    memcpy(out + *used, text, n);
    *used += n;
    out[*used] = '\0';
    return true;
}

static bool vcard_body(const badge_profile_t *profile, char *out, size_t cap, size_t *out_len,
                       bool include_note)
{
    size_t used = 0;
    if (profile == NULL || out == NULL || cap == 0) return false;
    out[0] = '\0';
    if (!append(out, cap, &used, "BEGIN:VCARD\nVERSION:3.0\nN:")) return false;
    if (!append(out, cap, &used, profile->field[BADGE_FIELD_NAME_LATIN])) return false;
    if (!append(out, cap, &used, "\nFN:")) return false;
    if (!append(out, cap, &used, profile->field[BADGE_FIELD_NAME])) return false;
    if (!append(out, cap, &used, "\nORG:")) return false;
    if (!append(out, cap, &used, profile->field[BADGE_FIELD_ORG])) return false;
    if (!append(out, cap, &used, "\nTITLE:")) return false;
    if (!append(out, cap, &used, profile->field[BADGE_FIELD_TITLE])) return false;
    if (include_note && profile->field[BADGE_FIELD_CREDENTIALS][0] != '\0') {
        if (!append(out, cap, &used, "\nNOTE:")) return false;
        if (!append(out, cap, &used, profile->field[BADGE_FIELD_CREDENTIALS])) return false;
    }
    if (include_note && profile->field[BADGE_FIELD_EMAIL][0] != '\0') {
        if (!append(out, cap, &used, "\nEMAIL:")) return false;
        if (!append(out, cap, &used, profile->field[BADGE_FIELD_EMAIL])) return false;
    }
    if (include_note && profile->field[BADGE_FIELD_PHONE][0] != '\0') {
        if (!append(out, cap, &used, "\nTEL:")) return false;
        if (!append(out, cap, &used, profile->field[BADGE_FIELD_PHONE])) return false;
    }
    if (include_note && profile->field[BADGE_FIELD_URL][0] != '\0') {
        if (!append(out, cap, &used, "\nURL:")) return false;
        if (!append(out, cap, &used, profile->field[BADGE_FIELD_URL])) return false;
    }
    if (!append(out, cap, &used, "\nEND:VCARD\n")) return false;
    if (out_len) *out_len = used;
    return true;
}

bool badge_vcard(const badge_profile_t *profile, char *out, size_t cap, size_t *out_len)
{
    return vcard_body(profile, out, cap, out_len, true);
}

bool badge_vcard_nfc(const badge_profile_t *profile, char *out, size_t cap, size_t *out_len)
{
    return vcard_body(profile, out, cap, out_len, false);
}
