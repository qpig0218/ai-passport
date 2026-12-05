#include "tesla_vin.h"

static const char k_charset[] = "0123456789ABCDEFGHJKLMNPRSTUVWXYZ";

bool tesla_vin_ok(const char vin[TESLA_VIN_LEN])
{
    if (vin == NULL) return false;
    for (int i = 0; i < TESLA_VIN_LEN; i++) {
        if (vin[i] == '\0') return false;
        bool found = false;
        for (const char *p = k_charset; *p != '\0'; p++) {
            if (*p == vin[i]) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

const char *tesla_vin_charset(void)
{
    return k_charset;
}

char tesla_vin_cycle(char current, int delta)
{
    const char *set = k_charset;
    int count = 0;
    int index = 0;
    while (set[count] != '\0') count++;
    for (int i = 0; i < count; i++) {
        if (set[i] == current) {
            index = i;
            break;
        }
    }
    if (delta > 0) index = (index + 1) % count;
    else if (delta < 0) index = (index + count - 1) % count;
    return set[index];
}

void tesla_local_name(const uint8_t sha1_prefix[8], char out[19])
{
    static const char hex[] = "0123456789abcdef";
    out[0] = 'S';
    for (int i = 0; i < 8; i++) {
        out[1 + i * 2] = hex[sha1_prefix[i] >> 4];
        out[2 + i * 2] = hex[sha1_prefix[i] & 0x0F];
    }
    out[17] = 'C';
    out[18] = '\0';
}
