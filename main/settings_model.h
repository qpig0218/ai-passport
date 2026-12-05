#pragma once

#include <stdint.h>

#define SETTINGS_LANG_ZH_TW 0
#define SETTINGS_LANG_EN 1

#define SETTINGS_BRIGHTNESS_DEFAULT 80
#define SETTINGS_SLEEP_DEFAULT_SEC 120
#define SETTINGS_LANG_DEFAULT SETTINGS_LANG_ZH_TW

uint8_t settings_brightness_step(uint8_t current, int delta);
uint32_t settings_sleep_step(uint32_t current, int delta);
int settings_language_toggle(int language);
const uint8_t *settings_brightness_levels(int *count);
const uint32_t *settings_sleep_levels(int *count);
