#pragma once

#include "esp_err.h"

#include <stddef.h>
#include <stdint.h>

#define BADGE_IMG_W 240
#define BADGE_IMG_H 320
#define BADGE_IMG_PIXELS (BADGE_IMG_W * BADGE_IMG_H * 2)
#define BADGE_IMG_HDR 16
#define BADGE_IMG_BYTES (BADGE_IMG_HDR + BADGE_IMG_PIXELS)
#define BADGE_IMG_STRIDE 0x26000
#define BADGE_IMG_SLOT0 0x310000
#define BADGE_IMG_SLOT1 0x336000

esp_err_t badge_img_prepare(void);
bool badge_img_view(int slot, const uint8_t **pixels);
esp_err_t badge_img_begin(int slot, const uint8_t hdr[BADGE_IMG_HDR]);
esp_err_t badge_img_write(const uint8_t *data, size_t len);
esp_err_t badge_img_commit(void);
