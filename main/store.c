#include "store.h"

#include "demo_radio.h"

#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "nvs.h"
#include "wear_levelling.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "store";
static wl_handle_t s_wl = WL_INVALID_HANDLE;
static bool s_mounted;

esp_err_t store_mount(void)
{
    if (s_mounted) return ESP_OK;
    esp_err_t     err = demo_radio_nvs_prepare();
    if (err != ESP_OK) return err;
    nvs_handle_t tesla;
    if (nvs_open("tesla", NVS_READWRITE, &tesla) == ESP_OK) {
        nvs_erase_all(tesla);
        nvs_commit(tesla);
        nvs_close(tesla);
    }
    const esp_vfs_fat_mount_config_t cfg = {
        .format_if_mount_failed = true,
        .max_files = 6,
        .allocation_unit_size = 4096,
    };
    err = esp_vfs_fat_spiflash_mount_rw_wl("/store", "storage", &cfg, &s_wl);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "fat mount failed: %s", esp_err_to_name(err));
        return err;
    }
    s_mounted = true;
    return ESP_OK;
}

void store_unmount(void)
{
    if (!s_mounted) return;
    esp_vfs_fat_spiflash_unmount_rw_wl("/store", s_wl);
    s_wl = WL_INVALID_HANDLE;
    s_mounted = false;
}

static esp_err_t blob_load(const char *ns, const char *key, void *dst, size_t len)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(ns, NVS_READONLY, &handle);
    if (err != ESP_OK) return err;
    size_t got = len;
    err = nvs_get_blob(handle, key, dst, &got);
    nvs_close(handle);
    if (err == ESP_OK && got != len) return ESP_ERR_INVALID_SIZE;
    return err;
}

static esp_err_t blob_save(const char *ns, const char *key, const void *src, size_t len)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(ns, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(handle, key, src, len);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

esp_err_t store_load_cfg(passport_cfg_t *cfg)
{
    uint8_t raw[sizeof(*cfg) + 4];
    esp_err_t err = blob_load("pcfg", "blob", raw, sizeof(raw));
    if (err != ESP_OK || !cfg_load(cfg, raw, sizeof(raw))) {
        cfg_defaults(cfg);
        return err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
    }
    return ESP_OK;
}

esp_err_t store_save_cfg(const passport_cfg_t *cfg)
{
    uint8_t raw[sizeof(*cfg) + 4];
    size_t n = 0;
    if (!cfg_save(cfg, raw, sizeof(raw), &n)) return ESP_ERR_INVALID_SIZE;
    return blob_save("pcfg", "blob", raw, n);
}

esp_err_t store_load_badge(badge_profile_t *profile)
{
    uint8_t raw[512];
    size_t got = sizeof(raw);
    nvs_handle_t handle;
    esp_err_t err = nvs_open("badge", NVS_READONLY, &handle);
    if (err != ESP_OK) {
        badge_profile_defaults(profile);
        return ESP_OK;
    }
    err = nvs_get_blob(handle, "blob", raw, &got);
    nvs_close(handle);
    if (err != ESP_OK || !badge_profile_load(profile, raw, got)) {
        badge_profile_defaults(profile);
    }
    return ESP_OK;
}

esp_err_t store_load_pages(badge_pages_t *pages)
{
    uint8_t raw[sizeof(*pages) + 4];
    esp_err_t err = blob_load("pcfg", "pages", raw, sizeof(raw));
    if (err != ESP_OK || raw[0] != 'B' || raw[1] != 'P' || raw[2] != 'G' || raw[3] != '1') {
        badge_pages_defaults(pages);
        return err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
    }
    memcpy(pages, raw + 4, sizeof(*pages));
    return ESP_OK;
}

esp_err_t store_save_pages(const badge_pages_t *pages)
{
    uint8_t raw[sizeof(*pages) + 4];
    raw[0] = 'B';
    raw[1] = 'P';
    raw[2] = 'G';
    raw[3] = '1';
    memcpy(raw + 4, pages, sizeof(*pages));
    return blob_save("pcfg", "pages", raw, sizeof(raw));
}

esp_err_t store_save_badge(const badge_profile_t *profile)
{
    uint8_t raw[512];
    size_t n = 0;
    if (!badge_profile_save(profile, raw, sizeof(raw), &n)) return ESP_ERR_INVALID_SIZE;
    return blob_save("badge", "blob", raw, n);
}

int store_memo_list(char names[][16], int max_names)
{
    DIR *dir = opendir("/store");
    if (!dir) return 0;
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < max_names) {
        size_t n = strlen(entry->d_name);
        if (n < 5 || strcmp(entry->d_name + n - 4, ".PCM") != 0) continue;
        size_t name_len = strlen(entry->d_name);
        if (name_len == 0 || name_len >= sizeof(names[count])) continue;
        memcpy(names[count], entry->d_name, name_len + 1);
        count++;
    }
    closedir(dir);
    return count;
}

esp_err_t store_memo_path(int index, char *out, size_t cap)
{
    char names[MEMO_SLOTS][16];
    int count = store_memo_list(names, MEMO_SLOTS);
    if (index < 0 || index >= count) return ESP_ERR_NOT_FOUND;
    snprintf(out, cap, "/store/%s", names[index]);
    return ESP_OK;
}

const char *store_avatar_path(void) { return "/store/AVATAR.IMG"; }
const char *store_photo_path(int index)
{
    static char path[24];
    snprintf(path, sizeof(path), "/store/P%d.IMG", index);
    return path;
}
const char *store_ics_path(void) { return "/store/CAL.ICS"; }
const char *store_local_ics_path(void) { return "/store/LOCAL.ICS"; }
