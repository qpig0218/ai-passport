#pragma once

#include "badge_store.h"
#include "esp_err.h"

esp_err_t badge_ble_start(badge_profile_t *profile);
void badge_ble_set_carrier(const char *text);
const char *badge_ble_carrier(void);
void badge_ble_stop(void);
bool badge_ble_up(void);
bool badge_ble_take_dirty(void);
