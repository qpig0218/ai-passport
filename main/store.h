#pragma once

#include "badge_pages.h"
#include "badge_store.h"
#include "esp_err.h"
#include "passport_cfg.h"

esp_err_t store_mount(void);
void store_unmount(void);
esp_err_t store_load_cfg(passport_cfg_t *cfg);
esp_err_t store_save_cfg(const passport_cfg_t *cfg);
esp_err_t store_load_badge(badge_profile_t *profile);
esp_err_t store_save_badge(const badge_profile_t *profile);
esp_err_t store_load_pages(badge_pages_t *pages);
esp_err_t store_save_pages(const badge_pages_t *pages);

#define MEMO_SLOTS 8
int store_memo_list(char names[][16], int max_names);
esp_err_t store_memo_path(int index, char *out, size_t cap);
const char *store_avatar_path(void);
const char *store_photo_path(int index);
const char *store_ics_path(void);
const char *store_local_ics_path(void);
