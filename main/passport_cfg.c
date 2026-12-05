#include "passport_cfg.h"

#include "carrier.h"
#include "tesla_vin.h"
#include "utf8_util.h"

#include <string.h>

static void copy_ascii(char *dst, size_t cap, const char *src, size_t len, int (*ok)(int))
{
    size_t n = 0;
    if (src == NULL) len = 0;
    for (size_t i = 0; i < len && n + 1 < cap; i++) {
        unsigned char ch = (unsigned char)src[i];
        if (ok && !ok(ch)) break;
        dst[n++] = (char)ch;
    }
    dst[n] = '\0';
}

static int ascii_ok(int ch)
{
    return ch >= 32 && ch < 127;
}

void cfg_defaults(passport_cfg_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->brightness = 80;
    cfg->sleep_sec = 120;
    cfg->idle_sec = 30;
    cfg->lang = 0;
    for (int i = 0; i <= APP_ID_MAX; i++) cfg->enable[i] = 1;
    cfg->memo_seconds = 4;
    cfg->memo_volume = 70;
    cfg->memo_pitch = 0;
    cfg->memo_save_pitch = 0;
    cfg->memo_shortcut = 1;
    cfg->pomo_work = 25;
    cfg->pomo_break = 5;
    cfg->pomo_long = 15;
    cfg->pomo_cycles = 4;
    cfg->pomo_dim = 1;
    cfg->tesla_role = 0;
    cfg->tesla_auto = 0;
    cfg->idle_lunar = 1;
    cfg->idle_event = 1;
    cfg->cal_auto_sync = 0;
}

static int enable_index(int id)
{
    switch (id) {
    case SET_ENABLE_BADGE: return APP_BADGE;
    case SET_ENABLE_VOICE: return APP_VOICE;
    case SET_ENABLE_POMO: return APP_POMO;
    case SET_ENABLE_ALBUM: return APP_ALBUM;
    case SET_ENABLE_CAL: return APP_CAL;
    case SET_ENABLE_GAME: return APP_GAME;
    case SET_ENABLE_IDLE: return APP_IDLE;
    case SET_ENABLE_TESLA: return APP_TESLA;
    case SET_ENABLE_NFC: return APP_NFC;
    case SET_ENABLE_HW: return APP_HW;
    default: return -1;
    }
}

bool cfg_app_enabled(const passport_cfg_t *cfg, int app)
{
    if (app == APP_SETTINGS) return true;
    if (app < 0 || app > APP_ID_MAX) return false;
    return cfg->enable[app] != 0;
}

int cfg_get(const passport_cfg_t *cfg, int id)
{
    int enable = enable_index(id);
    if (enable >= 0) return cfg->enable[enable] ? 1 : 0;
    switch (id) {
    case SET_BRIGHTNESS: return cfg->brightness;
    case SET_SLEEP: return cfg->sleep_sec;
    case SET_IDLE: return cfg->idle_sec;
    case SET_LANG: return cfg->lang;
    case SET_MEMO_SECONDS: return cfg->memo_seconds;
    case SET_MEMO_VOLUME: return cfg->memo_volume;
    case SET_MEMO_PITCH: return cfg->memo_pitch;
    case SET_MEMO_SAVE_PITCH: return cfg->memo_save_pitch;
    case SET_MEMO_SHORTCUT: return cfg->memo_shortcut;
    case SET_POMO_WORK: return cfg->pomo_work;
    case SET_POMO_BREAK: return cfg->pomo_break;
    case SET_POMO_LONG: return cfg->pomo_long;
    case SET_POMO_CYCLES: return cfg->pomo_cycles;
    case SET_POMO_DIM: return cfg->pomo_dim;
    case SET_TESLA_ROLE: return cfg->tesla_role;
    case SET_TESLA_AUTO: return cfg->tesla_auto;
    case SET_IDLE_LUNAR: return cfg->idle_lunar;
    case SET_IDLE_EVENT: return cfg->idle_event;
    case SET_CAL_AUTO_SYNC: return cfg->cal_auto_sync;
    default: return 0;
    }
}

static int clamp_step(int value, int min_value, int max_value, int step)
{
    if (step < 1) step = 1;
    if (value < min_value) value = min_value;
    if (value > max_value) value = max_value;
    value = min_value + ((value - min_value) / step) * step;
    return value;
}

bool cfg_set(passport_cfg_t *cfg, int id, int value)
{
    int enable = enable_index(id);
    if (enable >= 0) {
        cfg->enable[enable] = value ? 1 : 0;
        return true;
    }
    switch (id) {
    case SET_BRIGHTNESS:
        cfg->brightness = (uint8_t)clamp_step(value, 20, 100, 20);
        return true;
    case SET_SLEEP:
        cfg->sleep_sec = (uint16_t)clamp_step(value, 0, 600, 30);
        return true;
    case SET_IDLE:
        cfg->idle_sec = (uint16_t)clamp_step(value, 0, 300, 15);
        return true;
    case SET_LANG:
        cfg->lang = value ? 1 : 0;
        return true;
    case SET_MEMO_SECONDS:
        cfg->memo_seconds = (uint8_t)clamp_step(value, 2, 6, 2);
        return true;
    case SET_MEMO_VOLUME:
        cfg->memo_volume = (uint8_t)clamp_step(value, 0, 100, 10);
        return true;
    case SET_MEMO_PITCH:
        cfg->memo_pitch = (uint8_t)clamp_step(value, 0, 2, 1);
        return true;
    case SET_MEMO_SAVE_PITCH:
        cfg->memo_save_pitch = value ? 1 : 0;
        return true;
    case SET_MEMO_SHORTCUT:
        cfg->memo_shortcut = (uint8_t)clamp_step(value, 0, 2, 1);
        return true;
    case SET_POMO_WORK:
        cfg->pomo_work = (uint8_t)clamp_step(value, 5, 60, 5);
        return true;
    case SET_POMO_BREAK:
        cfg->pomo_break = (uint8_t)clamp_step(value, 1, 30, 1);
        return true;
    case SET_POMO_LONG:
        cfg->pomo_long = (uint8_t)clamp_step(value, 5, 40, 5);
        return true;
    case SET_POMO_CYCLES:
        cfg->pomo_cycles = (uint8_t)clamp_step(value, 2, 8, 1);
        return true;
    case SET_POMO_DIM:
        cfg->pomo_dim = value ? 1 : 0;
        return true;
    case SET_TESLA_ROLE:
        cfg->tesla_role = value ? 1 : 0;
        return true;
    case SET_TESLA_AUTO:
        cfg->tesla_auto = value ? 1 : 0;
        return true;
    case SET_IDLE_LUNAR:
        cfg->idle_lunar = value ? 1 : 0;
        return true;
    case SET_IDLE_EVENT:
        cfg->idle_event = value ? 1 : 0;
        return true;
    case SET_CAL_AUTO_SYNC:
        cfg->cal_auto_sync = value ? 1 : 0;
        return true;
    default:
        return false;
    }
}

bool cfg_set_text(passport_cfg_t *cfg, int which, const char *text, size_t len)
{
    if (cfg == NULL) return false;
    if (which == CFG_TEXT_SSID) {
        copy_ascii(cfg->sta_ssid, sizeof(cfg->sta_ssid), text, len, ascii_ok);
        return true;
    }
    if (which == CFG_TEXT_PASS) {
        copy_ascii(cfg->sta_pass, sizeof(cfg->sta_pass), text, len, ascii_ok);
        return true;
    }
    if (which == CFG_TEXT_ICS) {
        copy_ascii(cfg->ics_url, sizeof(cfg->ics_url), text, len, ascii_ok);
        return true;
    }
    if (which == CFG_TEXT_CARRIER) {
        char tmp[CFG_CARRIER_CAP];
        copy_ascii(tmp, sizeof(tmp), text, len, NULL);
        if (tmp[0] == '\0') {
            cfg->carrier[0] = '\0';
            return true;
        }
        if (!carrier_valid(tmp)) return false;
        memcpy(cfg->carrier, tmp, CFG_CARRIER_CAP);
        return true;
    }
    if (which == CFG_TEXT_VIN) {
        char tmp[18];
        copy_ascii(tmp, sizeof(tmp), text, len, NULL);
        if (tmp[0] == '\0') {
            cfg->vin[0] = '\0';
            return true;
        }
        if (strlen(tmp) != TESLA_VIN_LEN || !tesla_vin_ok(tmp)) return false;
        memcpy(cfg->vin, tmp, sizeof(cfg->vin));
        return true;
    }
    return false;
}

bool cfg_save(const passport_cfg_t *cfg, uint8_t *out, size_t cap, size_t *out_len)
{
    if (cfg == NULL || out == NULL || out_len == NULL) return false;
    if (cap < sizeof(*cfg) + 4) return false;
    out[0] = 'P';
    out[1] = 'C';
    out[2] = 'F';
    out[3] = '2';
    memcpy(out + 4, cfg, sizeof(*cfg));
    *out_len = sizeof(*cfg) + 4;
    return true;
}

bool cfg_load(passport_cfg_t *cfg, const uint8_t *in, size_t len)
{
    if (cfg == NULL || in == NULL || len != sizeof(*cfg) + 4) return false;
    if (in[0] != 'P' || in[1] != 'C' || in[2] != 'F' || in[3] != '2') return false;
    memcpy(cfg, in + 4, sizeof(*cfg));
    cfg->sta_ssid[CFG_SSID_CAP - 1] = '\0';
    cfg->sta_pass[CFG_PASS_CAP - 1] = '\0';
    cfg->ics_url[CFG_URL_CAP - 1] = '\0';
    cfg->carrier[CFG_CARRIER_CAP - 1] = '\0';
    cfg->vin[17] = '\0';
    if (!utf8_ok(cfg->sta_ssid, strlen(cfg->sta_ssid))) cfg->sta_ssid[0] = '\0';
    return true;
}
