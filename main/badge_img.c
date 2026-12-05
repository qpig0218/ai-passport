#include "badge_img.h"

#include "esp_log.h"
#include "esp_partition.h"

#include <string.h>

static const char *TAG = "badge_img";
static const esp_partition_t *s_part;
static const void *s_map;
static esp_partition_mmap_handle_t s_mmap;
static int s_slot = -1;
static size_t s_got;
static uint8_t s_hdr[BADGE_IMG_HDR];

static void unmap(void)
{
    if (s_map == NULL) return;
    esp_partition_munmap(s_mmap);
    s_map = NULL;
}

static bool header_ok(const uint8_t *hdr)
{
    uint16_t w;
    uint16_t h;
    uint32_t n;
    if (hdr == NULL || memcmp(hdr, "BDG1", 4) != 0) return false;
    w = (uint16_t)(hdr[4] | (hdr[5] << 8));
    h = (uint16_t)(hdr[6] | (hdr[7] << 8));
    n = (uint32_t)hdr[12] | ((uint32_t)hdr[13] << 8) | ((uint32_t)hdr[14] << 16) | ((uint32_t)hdr[15] << 24);
    return w == BADGE_IMG_W && h == BADGE_IMG_H && n == BADGE_IMG_PIXELS;
}

esp_err_t badge_img_prepare(void)
{
    if (s_part != NULL) return ESP_OK;
    s_part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "badgeimg");
    if (s_part == NULL) {
        ESP_LOGW(TAG, "badgeimg partition missing");
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}

bool badge_img_view(int slot, const uint8_t **pixels)
{
    esp_err_t err;
    const uint8_t *base;
    if (pixels == NULL || slot < 0 || slot > 1) return false;
    *pixels = NULL;
    if (badge_img_prepare() != ESP_OK) return false;
    if ((size_t)(slot + 1) * BADGE_IMG_STRIDE > s_part->size) return false;
    if (s_map == NULL) {
        err = esp_partition_mmap(s_part, 0, s_part->size, ESP_PARTITION_MMAP_DATA, &s_map, &s_mmap);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "mmap failed: %s", esp_err_to_name(err));
            s_map = NULL;
            return false;
        }
    }
    base = (const uint8_t *)s_map + (size_t)slot * BADGE_IMG_STRIDE;
    if (!header_ok(base)) return false;
    *pixels = base + BADGE_IMG_HDR;
    return true;
}

esp_err_t badge_img_begin(int slot, const uint8_t hdr[BADGE_IMG_HDR])
{
    size_t offset;
    esp_err_t err;
    if (!header_ok(hdr) || slot < 0 || slot > 1) return ESP_ERR_INVALID_ARG;
    if (badge_img_prepare() != ESP_OK) return ESP_ERR_NOT_FOUND;
    offset = (size_t)slot * BADGE_IMG_STRIDE;
    if (offset + BADGE_IMG_STRIDE > s_part->size) return ESP_ERR_INVALID_SIZE;
    unmap();
    err = esp_partition_erase_range(s_part, offset, BADGE_IMG_STRIDE);
    if (err != ESP_OK) return err;
    memcpy(s_hdr, hdr, BADGE_IMG_HDR);
    s_slot = slot;
    s_got = 0;
    return ESP_OK;
}

esp_err_t badge_img_write(const uint8_t *data, size_t len)
{
    size_t offset;
    esp_err_t err;
    if (s_slot < 0 || data == NULL || len == 0) return ESP_ERR_INVALID_ARG;
    if (s_got + len > BADGE_IMG_PIXELS) return ESP_ERR_INVALID_SIZE;
    offset = (size_t)s_slot * BADGE_IMG_STRIDE + BADGE_IMG_HDR + s_got;
    err = esp_partition_write(s_part, offset, data, len);
    if (err != ESP_OK) {
        s_slot = -1;
        return err;
    }
    s_got += len;
    return ESP_OK;
}

esp_err_t badge_img_commit(void)
{
    esp_err_t err;
    if (s_slot < 0 || s_got != BADGE_IMG_PIXELS) {
        s_slot = -1;
        return ESP_ERR_INVALID_SIZE;
    }
    err = esp_partition_write(s_part, (size_t)s_slot * BADGE_IMG_STRIDE, s_hdr, BADGE_IMG_HDR);
    s_slot = -1;
    return err;
}
