#pragma once

#include "esp_err.h"
#include "passport_cfg.h"

#include <stddef.h>
#include <stdint.h>

esp_err_t tesla_ensure_key(uint8_t pubkey[65]);
bool tesla_has_key(void);
void tesla_pubkey_hex(const uint8_t pubkey[65], char out[9]);
esp_err_t tesla_local_name_vin(const char vin[18], char out[19]);

/* Builds the vehicle-command bytes for a UI command.
 * cmd: 0 add-key, 1 unlock, 2 lock, 3 wake, 4 trunk, 5 charge port, 6 charge state.
 * The authenticated BLE session is not verified without a car. */
esp_err_t tesla_build_ui_command(int cmd, const passport_cfg_t *cfg, const uint8_t pubkey[65],
                                 uint8_t *out, size_t cap, size_t *out_len);
