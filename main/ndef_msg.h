#pragma once

#include "badge_store.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* NTAG213 exposes 144 bytes of user memory and has no MCU connection on this
 * board. These builders produce an NDEF message a phone can write. They do
 * not emulate, clone, or speak MIFARE Classic / transit / access-control. */

#define NTAG213_USER_BYTES 144

bool ndef_text_message(const char *lang, const char *text, uint8_t *out, size_t cap, size_t *out_len);
bool ndef_vcard_tlv(const badge_profile_t *profile, uint8_t *out, size_t cap, size_t *out_len);
