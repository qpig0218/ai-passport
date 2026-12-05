#include "badge_store.h"
#include "ndef_msg.h"
#include "utf8_util.h"

#include <assert.h>
#include <string.h>

static void expect_roundtrip(const badge_profile_t *profile)
{
    uint8_t blob[512];
    size_t n = 0;
    badge_profile_t loaded;
    assert(badge_profile_save(profile, blob, sizeof(blob), &n));
    assert(badge_profile_load(&loaded, blob, n));
    assert(memcmp(&loaded, profile, sizeof(loaded)) == 0);
}

int main(void)
{
    badge_profile_t profile;
    badge_profile_t mutated;
    uint8_t blob[512];
    uint8_t ndef[NTAG213_USER_BYTES];
    char vcard[400];
    char tiny[8];
    size_t n = 0;
    size_t vlen = 0;

    assert(utf8_ok("廖家德", strlen("廖家德")));
    assert(!utf8_ok("\x80", 1));
    assert(!utf8_ok("\xC0\x80", 2));
    assert(utf8_copy_fit(tiny, sizeof(tiny), "廖家德", strlen("廖家德")));
    /* 廖 is 3 bytes; 8 bytes hold two CJK characters plus NUL, not three. */
    assert(strcmp(tiny, "廖家") == 0);

    badge_profile_defaults(&profile);
    assert(strcmp(profile.field[BADGE_FIELD_NAME], "廖家德") == 0);
    assert(strcmp(profile.field[BADGE_FIELD_NAME_LATIN], "Chia-Te Liao") == 0);
    assert(strcmp(profile.field[BADGE_FIELD_CREDENTIALS], "MD, MSc, MPH, MBA, PhD") == 0);
    assert(strcmp(profile.field[BADGE_FIELD_TITLE], "CTO") == 0);
    assert(strcmp(profile.field[BADGE_FIELD_ORG], "The One AITech 本一科技") == 0);
    assert(strcmp(profile.field[BADGE_FIELD_STATUS], "在職") == 0);
    expect_roundtrip(&profile);

    mutated = profile;
    assert(badge_profile_set(&mutated, BADGE_FIELD_STATUS, "離開", strlen("離開")));
    assert(strcmp(mutated.field[BADGE_FIELD_STATUS], "離開") == 0);
    assert(!badge_profile_set(&mutated, BADGE_FIELD_EMAIL, "\xFF", 1));
    assert(!badge_profile_set(&mutated, 99, "a", 1));
    expect_roundtrip(&mutated);

    assert(badge_profile_save(&profile, blob, sizeof(blob), &n));
    blob[n - 1] ^= 0xFF;
    assert(!badge_profile_load(&profile, blob, n));
    assert(!badge_profile_load(&profile, (const uint8_t *)"BDG0", 4));

    badge_profile_defaults(&profile);
    assert(badge_page_step(BADGE_PAGE_CARD, -1) == BADGE_PAGE_CONTACT);
    assert(badge_page_step(BADGE_PAGE_CONTACT, 1) == BADGE_PAGE_CARD);

    assert(badge_vcard(&profile, vcard, sizeof(vcard), &vlen));
    assert(strstr(vcard, "BEGIN:VCARD\n") == vcard);
    assert(strstr(vcard, "FN:廖家德\n") != NULL);
    assert(strstr(vcard, "TITLE:CTO\n") != NULL);
    assert(strstr(vcard, "END:VCARD\n") != NULL);

    assert(ndef_vcard_tlv(&profile, ndef, sizeof(ndef), &n));
    assert(n <= NTAG213_USER_BYTES);
    assert(ndef[0] == 0x03);
    assert(ndef[n - 1] == 0xFE);
    assert(ndef_text_message("zh", "廖家德", ndef, sizeof(ndef), &n));
    assert(ndef[2] == 0xD1);
    assert(ndef[5] == 'T');
    return 0;
}
