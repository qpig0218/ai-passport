#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

const char *namecard_vcard(void);
const char *namecard_line(void);
bool namecard_ntag_ndef(uint8_t *out, size_t cap, size_t *out_len);
