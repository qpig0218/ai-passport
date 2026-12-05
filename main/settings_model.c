#include "settings_model.h"

static const uint8_t k_brightness[] = {20, 40, 60, 80, 100};
static const uint32_t k_sleep[] = {0, 30, 60, 120, 300};

static int nearest_u8(const uint8_t *table, int count, uint8_t current)
{
    int best = 0;
    int best_dist = 1000;
    for (int i = 0; i < count; i++) {
        int dist = (int)table[i] - (int)current;
        if (dist < 0) dist = -dist;
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return best;
}

static int nearest_u32(const uint32_t *table, int count, uint32_t current)
{
    int best = 0;
    uint32_t best_dist = UINT32_MAX;
    for (int i = 0; i < count; i++) {
        uint32_t dist = table[i] > current ? table[i] - current : current - table[i];
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return best;
}

const uint8_t *settings_brightness_levels(int *count)
{
    if (count) *count = (int)(sizeof(k_brightness) / sizeof(k_brightness[0]));
    return k_brightness;
}

const uint32_t *settings_sleep_levels(int *count)
{
    if (count) *count = (int)(sizeof(k_sleep) / sizeof(k_sleep[0]));
    return k_sleep;
}

uint8_t settings_brightness_step(uint8_t current, int delta)
{
    int count = 0;
    const uint8_t *table = settings_brightness_levels(&count);
    int index = nearest_u8(table, count, current);
    index += delta > 0 ? 1 : (delta < 0 ? -1 : 0);
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    return table[index];
}

uint32_t settings_sleep_step(uint32_t current, int delta)
{
    int count = 0;
    const uint32_t *table = settings_sleep_levels(&count);
    int index = nearest_u32(table, count, current);
    index += delta > 0 ? 1 : (delta < 0 ? -1 : 0);
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    return table[index];
}

int settings_language_toggle(int language)
{
    return language == SETTINGS_LANG_EN ? SETTINGS_LANG_ZH_TW : SETTINGS_LANG_EN;
}
