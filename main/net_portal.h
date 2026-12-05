#pragma once

#include "badge_pages.h"
#include "badge_store.h"
#include "esp_err.h"
#include "passport_cfg.h"

typedef struct {
    passport_cfg_t *cfg;
    badge_profile_t *badge;
    badge_pages_t *pages;
} portal_bind_t;

void net_bind(portal_bind_t bind);
esp_err_t net_portal_start(void);
void net_portal_stop(void);
bool net_portal_up(void);
esp_err_t net_scan_report(char *out, size_t cap);
esp_err_t net_sync_clock(const passport_cfg_t *cfg);
esp_err_t net_fetch_ics(const passport_cfg_t *cfg);
esp_err_t net_fetch_ics_auth(const char *ssid, const char *pass, const char *url);
