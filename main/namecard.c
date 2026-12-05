#include "namecard.h"

#include <string.h>

static const char k_vcard[] =
    "BEGIN:VCARD\n"
    "VERSION:3.0\n"
    "FN:廖家德 ADER\n"
    "N:廖;家德;;;\n"
    "ORG:本一科技;The One AITech\n"
    "TITLE:共同創辦人暨技術長 / CTO & Co-founder\n"
    "EMAIL:drctliao@theoneai.com.tw\n"
    "URL:https://line.me/ti/p/o1bcPx9J_Q\n"
    "END:VCARD\n";

static const char k_line[] = "https://line.me/ti/p/o1bcPx9J_Q";

const char *namecard_vcard(void) { return k_vcard; }
const char *namecard_line(void) { return k_line; }

/* Compact vCard that fits the 144-byte NTAG213 user area as one MIME record.
 * The on-screen QR uses the full vCard. The LINE URI is a second QR, not a
 * second tag record, because both records together exceed 144 bytes. */
static const char k_tag_vcard[] =
    "BEGIN:VCARD\n"
    "VERSION:3.0\n"
    "FN:廖家德\n"
    "ORG:本一科技\n"
    "TITLE:共同創辦人暨技術長\n"
    "EMAIL:drctliao@theoneai.com.tw\n"
    "END:VCARD";

bool namecard_ntag_ndef(uint8_t *out, size_t cap, size_t *out_len)
{
    static const char type[] = "text/vcard";
    size_t vlen = strlen(k_tag_vcard);
    size_t msg_len;
    uint8_t msg[144];
    if (out == NULL || out_len == NULL || vlen > 128) return false;
    msg_len = 3 + sizeof(type) - 1 + vlen;
    if (msg_len + 3 > 144 || msg_len + 3 > cap || msg_len > sizeof(msg)) return false;
    msg[0] = 0xD2;
    msg[1] = (uint8_t)(sizeof(type) - 1);
    msg[2] = (uint8_t)vlen;
    memcpy(msg + 3, type, sizeof(type) - 1);
    memcpy(msg + 13, k_tag_vcard, vlen);
    out[0] = 0x03;
    out[1] = (uint8_t)msg_len;
    memcpy(out + 2, msg, msg_len);
    out[2 + msg_len] = 0xFE;
    *out_len = msg_len + 3;
    return true;
}
