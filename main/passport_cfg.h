#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APP_BADGE 1
#define APP_VOICE 2
#define APP_POMO 3
#define APP_ALBUM 4
#define APP_CAL 5
#define APP_GAME 6
#define APP_IDLE 7
#define APP_TESLA 8
#define APP_NFC 9
#define APP_HW 10
#define APP_SETTINGS 11
#define APP_ID_MAX 11

#define SET_BRIGHTNESS 300
#define SET_SLEEP 301
#define SET_IDLE 302
#define SET_LANG 303
#define SET_ENABLE_BADGE 320
#define SET_ENABLE_VOICE 321
#define SET_ENABLE_POMO 322
#define SET_ENABLE_ALBUM 323
#define SET_ENABLE_CAL 324
#define SET_ENABLE_GAME 325
#define SET_ENABLE_IDLE 326
#define SET_ENABLE_TESLA 327
#define SET_ENABLE_NFC 328
#define SET_ENABLE_HW 329
#define SET_MEMO_SECONDS 340
#define SET_MEMO_VOLUME 341
#define SET_MEMO_PITCH 342
#define SET_MEMO_SAVE_PITCH 343
#define SET_MEMO_SHORTCUT 344
#define SET_POMO_WORK 350
#define SET_POMO_BREAK 351
#define SET_POMO_LONG 352
#define SET_POMO_CYCLES 353
#define SET_POMO_DIM 354
#define SET_TESLA_ROLE 360
#define SET_TESLA_AUTO 361
#define SET_IDLE_LUNAR 370
#define SET_IDLE_EVENT 371
#define SET_CAL_AUTO_SYNC 380

#define CFG_SSID_CAP 33
#define CFG_PASS_CAP 65
#define CFG_URL_CAP 161
#define CFG_CARRIER_CAP 9

typedef struct {
    uint8_t brightness;
    uint16_t sleep_sec;
    uint16_t idle_sec;
    uint8_t lang;
    uint8_t enable[12];
    uint8_t memo_seconds;
    uint8_t memo_volume;
    uint8_t memo_pitch;
    uint8_t memo_save_pitch;
    uint8_t memo_shortcut;
    uint8_t pomo_work;
    uint8_t pomo_break;
    uint8_t pomo_long;
    uint8_t pomo_cycles;
    uint8_t pomo_dim;
    uint8_t tesla_role;
    uint8_t tesla_auto;
    uint8_t idle_lunar;
    uint8_t idle_event;
    uint8_t cal_auto_sync;
    char sta_ssid[CFG_SSID_CAP];
    char sta_pass[CFG_PASS_CAP];
    char ics_url[CFG_URL_CAP];
    char carrier[CFG_CARRIER_CAP];
    char vin[18];
    uint16_t game_best;
} passport_cfg_t;

void cfg_defaults(passport_cfg_t *cfg);
int cfg_get(const passport_cfg_t *cfg, int id);
bool cfg_set(passport_cfg_t *cfg, int id, int value);
bool cfg_set_text(passport_cfg_t *cfg, int which, const char *text, size_t len);
bool cfg_app_enabled(const passport_cfg_t *cfg, int app);
bool cfg_save(const passport_cfg_t *cfg, uint8_t *out, size_t cap, size_t *out_len);
bool cfg_load(passport_cfg_t *cfg, const uint8_t *in, size_t len);

#define CFG_TEXT_SSID 0
#define CFG_TEXT_PASS 1
#define CFG_TEXT_ICS 2
#define CFG_TEXT_CARRIER 3
#define CFG_TEXT_VIN 4
