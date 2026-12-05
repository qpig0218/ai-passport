#include "ndef_msg.h"

#include <string.h>

static bool tlv_wrap(uint8_t *out, size_t cap, size_t *out_len, const uint8_t *msg, size_t msg_len)
{
    size_t total;
    if (msg_len > 254) return false;
    total = 2 + msg_len + 1;
    if (total > cap || total > NTAG213_USER_BYTES) return false;
    out[0] = 0x03;
    out[1] = (uint8_t)msg_len;
    memcpy(out + 2, msg, msg_len);
    out[2 + msg_len] = 0xFE;
    *out_len = total;
    return true;
}

bool ndef_text_message(const char *lang, const char *text, uint8_t *out, size_t cap, size_t *out_len)
{
    size_t lang_len;
    size_t text_len;
    size_t payload;
    size_t msg_len;
    uint8_t msg[NTAG213_USER_BYTES];

    if (lang == NULL || text == NULL || out == NULL || out_len == NULL) return false;
    lang_len = strlen(lang);
    text_len = strlen(text);
    if (lang_len == 0 || lang_len > 20) return false;
    payload = 1 + lang_len + text_len;
    if (payload > 255) return false;
    /* Short record, message begin/end, well-known TNF, type "T". */
    msg_len = 4 + payload;
    if (msg_len > sizeof(msg)) return false;
    msg[0] = 0xD1;
    msg[1] = 0x01;
    msg[2] = (uint8_t)payload;
    msg[3] = 'T';
    msg[4] = (uint8_t)lang_len;
    memcpy(msg + 5, lang, lang_len);
    memcpy(msg + 5 + lang_len, text, text_len);
    return tlv_wrap(out, cap, out_len, msg, msg_len);
}

bool ndef_vcard_tlv(const badge_profile_t *profile, uint8_t *out, size_t cap, size_t *out_len)
{
    char vcard[160];
    size_t vlen = 0;
    size_t payload;
    size_t msg_len;
    uint8_t msg[NTAG213_USER_BYTES];
    static const char type[] = "text/vcard";

    /* MIME header is 13 bytes and the TLV wrapper is 3, so 128 bytes of
     * vCard remain inside the 144-byte NTAG213 user area. */
    if (!badge_vcard_nfc(profile, vcard, 129, &vlen)) return false;
    payload = vlen;
    if (payload > 255) return false;
    /* MIME type, short record. Type length is 10. */
    msg_len = 3 + sizeof(type) - 1 + payload;
    if (msg_len > sizeof(msg)) return false;
    msg[0] = 0xD2;
    msg[1] = (uint8_t)(sizeof(type) - 1);
    msg[2] = (uint8_t)payload;
    memcpy(msg + 3, type, sizeof(type) - 1);
    memcpy(msg + 3 + sizeof(type) - 1, vcard, vlen);
    return tlv_wrap(out, cap, out_len, msg, msg_len);
}
