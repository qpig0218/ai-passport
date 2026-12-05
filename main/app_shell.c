#include "app_shell.h"

#include "badge_ble.h"
#include "badge_store.h"
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_display.h"
#include "carrier.h"
#include "demo.h"
#include "ics_parse.h"
#include "lunar.h"
#include "menu_model.h"
#include "net_portal.h"
#include "pomo.h"
#include "passport_cfg.h"
#include "passport_text.h"
#include "power.h"
#include "shell_ids.h"
#include "snake.h"
#include "store.h"
#include "tesla_device.h"
#include "ui_kit.h"
#include "voice_io.h"

#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "shell";

enum {
    MODE_MENU = 0,
    MODE_BADGE,
    MODE_MEMO,
    MODE_POMO,
    MODE_ALBUM,
    MODE_TODAY,
    MODE_MONTH,
    MODE_GAME,
    MODE_IDLE,
    MODE_TESLA,
    MODE_NFC,
    MODE_NOTE,
    MODE_HW,
};

static passport_cfg_t s_cfg;
static badge_profile_t s_badge;
static menu_state_t s_stack[4];
static int s_depth;
static int s_mode;
static int s_page;
static int s_memo;
static int s_photo;
static int s_day = 1;
static int s_demo = -1;
static char s_note[320];
static pomo_t s_pomo;
static snake_t s_snake;
static lv_timer_t *s_timer;
static SemaphoreHandle_t s_mu;
static esp_timer_handle_t s_idle;
static volatile bool s_idle_due;
static volatile bool s_sleep_due;
static int64_t s_active_us;
static void *s_pixels;

static const menu_item_t k_home[] = {
    {APP_BADGE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_VOICE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_POMO, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_ALBUM, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_CAL, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_GAME, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_IDLE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_TESLA, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_NFC, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_HW, MENU_KIND_ACTION, 1, 0, 0, 1},
    {APP_SETTINGS, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_badge_fn[] = {
    {ACT_BADGE_VIEW, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_BADGE_CODE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_BADGE_BLE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_BADGE_AP, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_BADGE, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_badge_set[] = {
    {SET_ENABLE_BADGE, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {ACT_BADGE_AP, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_BADGE_BLE, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_voice_fn[] = {
    {ACT_VOICE_REC, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_VOICE_LIST, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_VOICE, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_voice_set[] = {
    {SET_ENABLE_VOICE, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_MEMO_SECONDS, MENU_KIND_NUMBER, 1, 2, 6, 2},
    {SET_MEMO_VOLUME, MENU_KIND_NUMBER, 1, 0, 100, 10},
    {SET_MEMO_PITCH, MENU_KIND_ENUM, 1, 0, 2, 1},
    {SET_MEMO_SAVE_PITCH, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_MEMO_SHORTCUT, MENU_KIND_ENUM, 1, 0, 2, 1},
};
static const menu_item_t k_pomo_fn[] = {
    {ACT_POMO_RUN, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_POMO, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_pomo_set[] = {
    {SET_ENABLE_POMO, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_POMO_WORK, MENU_KIND_NUMBER, 1, 5, 60, 5},
    {SET_POMO_BREAK, MENU_KIND_NUMBER, 1, 1, 30, 1},
    {SET_POMO_LONG, MENU_KIND_NUMBER, 1, 5, 40, 5},
    {SET_POMO_CYCLES, MENU_KIND_NUMBER, 1, 2, 8, 1},
    {SET_POMO_DIM, MENU_KIND_TOGGLE, 1, 0, 1, 1},
};
static const menu_item_t k_album_fn[] = {
    {ACT_ALBUM_VIEW, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_ALBUM_UP, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_ALBUM, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_album_set[] = {
    {SET_ENABLE_ALBUM, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {ACT_ALBUM_UP, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_cal_fn[] = {
    {ACT_CAL_TODAY, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CAL_MONTH, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CAL_SYNC, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_CAL, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_cal_set[] = {
    {SET_ENABLE_CAL, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_CAL_AUTO_SYNC, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {ACT_PORTAL, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_game_fn[] = {
    {ACT_GAME_PLAY, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_GAME, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_game_set[] = {
    {SET_ENABLE_GAME, MENU_KIND_TOGGLE, 1, 0, 1, 1},
};
static const menu_item_t k_idle_fn[] = {
    {ACT_IDLE_SHOW, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_IDLE, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_idle_set[] = {
    {SET_ENABLE_IDLE, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_IDLE, MENU_KIND_NUMBER, 1, 0, 300, 15},
    {SET_SLEEP, MENU_KIND_NUMBER, 1, 0, 600, 30},
    {SET_IDLE_LUNAR, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_IDLE_EVENT, MENU_KIND_TOGGLE, 1, 0, 1, 1},
};
static const menu_item_t k_tesla_fn[] = {
    {ACT_TESLA_STATUS, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_TESLA_PAIR, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_TESLA_CMD, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_TESLA, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_tesla_cmd[] = {
    {ACT_CMD_UNLOCK, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CMD_LOCK, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CMD_WAKE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CMD_TRUNK, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CMD_PORT, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CMD_CHARGE, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_tesla_set[] = {
    {SET_ENABLE_TESLA, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {SET_TESLA_ROLE, MENU_KIND_ENUM, 1, 0, 1, 1},
    {SET_TESLA_AUTO, MENU_KIND_TOGGLE, 1, 0, 1, 1},
    {ACT_PORTAL, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_nfc_fn[] = {
    {ACT_NFC_INFO, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_NFC_QR, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_NFC, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_nfc_set[] = {
    {SET_ENABLE_NFC, MENU_KIND_TOGGLE, 1, 0, 1, 1},
};
static const menu_item_t k_hw_fn[] = {
    {ACT_HW_SHOW, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_HW, MENU_KIND_ACTION, 1, 0, 0, 1},
};
static const menu_item_t k_hw_set[] = {
    {SET_ENABLE_HW, MENU_KIND_TOGGLE, 1, 0, 1, 1},
};
static const menu_item_t k_settings[] = {
    {SET_BRIGHTNESS, MENU_KIND_NUMBER, 1, 20, 100, 20},
    {SET_SLEEP, MENU_KIND_NUMBER, 1, 0, 600, 30},
    {SET_IDLE, MENU_KIND_NUMBER, 1, 0, 300, 15},
    {SET_LANG, MENU_KIND_ENUM, 1, 0, 1, 1},
    {ACT_PORTAL, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_BATTERY, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_ABOUT, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_BADGE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_VOICE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_POMO, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_ALBUM, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_CAL, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_GAME, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_IDLE, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_TESLA, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_NFC, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_SET_HW, MENU_KIND_ACTION, 1, 0, 0, 1},
};

static const demo_entry_t k_demos[] = {
    {"Display", demo_display_enter, demo_display_exit, demo_display_key, NULL, NULL},
    {"Button", demo_button_enter, demo_button_exit, demo_button_key, NULL, NULL},
    {"Audio", demo_audio_enter, demo_audio_exit, demo_audio_key, demo_audio_start, demo_audio_stop},
    {"Battery", demo_battery_enter, demo_battery_exit, demo_battery_key, NULL, NULL},
    {"Wi-Fi", demo_wifi_enter, demo_wifi_exit, demo_wifi_key, demo_wifi_start, demo_wifi_stop},
    {"BLE", demo_ble_enter, demo_ble_exit, demo_ble_key, demo_ble_start, demo_ble_stop},
    {"Low Power", demo_low_power_enter, demo_low_power_exit, demo_low_power_key, demo_low_power_start, demo_low_power_stop},
};

static int lang(void) { return s_cfg.lang; }

static void drop_pixels(void)
{
    free(s_pixels);
    s_pixels = NULL;
}

static void kill_timer(void)
{
    if (s_timer) {
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
}

static bool clock_get(struct tm *out)
{
    time_t now = 0;
    time(&now);
    if (now < 1700000000) return false;
    localtime_r(&now, out);
    return true;
}

static void arm_idle(void)
{
    s_active_us = esp_timer_get_time();
    s_idle_due = false;
    s_sleep_due = false;
    if (s_idle) esp_timer_stop(s_idle);
    uint32_t sec = s_cfg.idle_sec ? s_cfg.idle_sec : s_cfg.sleep_sec;
    if (sec == 0 || !s_idle) return;
    esp_timer_start_once(s_idle, (uint64_t)sec * 1000000ULL);
}

static void idle_timer_cb(void *arg)
{
    (void)arg;
    if (s_cfg.idle_sec == 0) s_sleep_due = s_cfg.sleep_sec > 0;
    else s_idle_due = true;
    if (s_idle_due && s_cfg.sleep_sec > s_cfg.idle_sec && s_idle) {
        esp_timer_start_once(s_idle, (uint64_t)(s_cfg.sleep_sec - s_cfg.idle_sec) * 1000000ULL);
        s_sleep_due = false;
    } else if (s_idle_due && s_cfg.sleep_sec > 0 && s_cfg.sleep_sec <= s_cfg.idle_sec) {
        s_sleep_due = true;
    }
}

static bool busy(void)
{
    return net_portal_up() || voice_state() == VOICE_RECORDING || voice_state() == VOICE_PLAYING ||
           (s_mode == MODE_POMO && s_pomo.running) || s_mode == MODE_GAME || s_demo >= 0 ||
           s_mode == MODE_HW;
}

static void show_menu(void);
static void show_mode(void);

static void push_menu(const menu_item_t *items, int count, bool home)
{
    if (s_depth + 1 >= 4) return;
    s_depth++;
    menu_load(&s_stack[s_depth], items, count);
    if (home) {
        for (int i = 0; i < s_stack[s_depth].count; i++) {
            s_stack[s_depth].items[i].visible = cfg_app_enabled(&s_cfg, s_stack[s_depth].items[i].id);
        }
        s_stack[s_depth].cursor = 0;
        for (int i = 0; i < s_stack[s_depth].count; i++) {
            if (s_stack[s_depth].items[i].visible) {
                s_stack[s_depth].cursor = i;
                break;
            }
        }
    }
    s_mode = MODE_MENU;
    show_menu();
}

static const char *value_text(const menu_item_t *item, char *tmp, size_t cap)
{
    int value = cfg_get(&s_cfg, item->id);
    tmp[0] = '\0';
    if (item->kind == MENU_KIND_TOGGLE) return ui_tx(lang(), value ? TX_ON : TX_OFF);
    if (item->kind == MENU_KIND_NUMBER) {
        snprintf(tmp, cap, "%d", value);
        return tmp;
    }
    if (item->id == SET_LANG) return value ? "English" : ui_tx(lang(), TX_ZH);
    if (item->id == SET_MEMO_PITCH) {
        return ui_tx(lang(), value == 1 ? TX_PITCH_HIGH : value == 2 ? TX_PITCH_LOW : TX_PITCH_NORMAL);
    }
    if (item->id == SET_MEMO_SHORTCUT) {
        return ui_tx(lang(), value == 1 ? TX_SHORT_UP : value == 2 ? TX_SHORT_DOWN : TX_SHORT_NONE);
    }
    if (item->id == SET_TESLA_ROLE) return ui_tx(lang(), value ? TX_DRIVER : TX_OWNER);
    if (item->kind == MENU_KIND_ENUM) {
        snprintf(tmp, cap, "%d", value);
        return tmp;
    }
    return "";
}

static void show_menu(void)
{
    kill_timer();
    drop_pixels();
    menu_state_t *st = &s_stack[s_depth];
    char rows[MENU_MAX_ITEMS][72];
    int shown = 0;
    int selected = 0;
    for (int i = 0; i < st->count; i++) {
        if (!st->items[i].visible) continue;
        char extra[24];
        const char *value = value_text(&st->items[i], extra, sizeof(extra));
        const char *mark = (st->editing && i == st->cursor) ? "* " : "";
        const char *label = ui_menu_label(lang(), st->items[i].id);
        if (st->items[i].id > ACT_HW_SHOW && st->items[i].id <= ACT_HW_SHOW + 7) {
            static const int hw_tx[] = {TX_DISPLAY, TX_BUTTONS, TX_AUDIO, TX_BATTERY, TX_WIFI_DEMO, TX_BLE, TX_LOW_POWER};
            label = ui_tx(lang(), hw_tx[st->items[i].id - ACT_HW_SHOW - 1]);
        }
        snprintf(rows[shown], sizeof(rows[shown]), "%s%s %s", mark, label, value);
        if (i == st->cursor) selected = shown;
        shown++;
    }
    const char *title = s_depth == 0 ? ui_tx(lang(), TX_PASSPORT) : ui_tx(lang(), TX_SETTINGS);
    ui_menu(title, ui_tx(lang(), s_depth == 0 ? TX_MENU_HINT : TX_BACK_HINT), rows, shown, selected);
}

static int weekday_of(int year, int month, int day)
{
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    year -= month < 3;
    return (year + year / 4 - year / 100 + year / 400 + t[month - 1] + day) % 7;
}

static int load_events(cal_event_t *events, int max_events)
{
    char *buf = malloc(12288);
    if (!buf) return 0;
    int count = 0;
    const char *paths[] = {store_ics_path(), store_local_ics_path()};
    for (int i = 0; i < 2 && count < max_events; i++) {
        FILE *file = fopen(paths[i], "rb");
        if (!file) continue;
        size_t n = fread(buf, 1, 12287, file);
        fclose(file);
        buf[n] = '\0';
        count += ics_parse(buf, events + count, max_events - count);
    }
    free(buf);
    return count;
}

static void paint_rgb(uint16_t *pix, int w, int h, int seed)
{
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint16_t r = (uint16_t)((18 + seed * 6 + x / 8) & 31);
            uint16_t g = (uint16_t)((10 + y / 10) & 63);
            uint16_t b = (uint16_t)((8 + seed * 3) & 31);
            pix[y * w + x] = (uint16_t)((r << 11) | (g << 5) | b);
        }
    }
}

static bool load_rgb(const char *path, int w, int h)
{
    drop_pixels();
    size_t bytes = (size_t)w * (size_t)h * 2;
    s_pixels = malloc(bytes);
    if (!s_pixels) return false;
    FILE *file = fopen(path, "rb");
    uint8_t hdr[8];
    if (!file || fread(hdr, 1, 8, file) != 8 || memcmp(hdr, "PPIM", 4) != 0 ||
        fread(s_pixels, 1, bytes, file) != bytes) {
        if (file) fclose(file);
        paint_rgb(s_pixels, w, h, path ? (unsigned char)path[strlen(path) - 5] : 1);
        return true;
    }
    fclose(file);
    return true;
}

static void code39_draw(lv_obj_t *parent, const char *text)
{
    char coded[16];
    snprintf(coded, sizeof(coded), "*%s*", text);
    int x = 4;
    for (const char *sym = coded; *sym; sym++) {
        const char *pattern = code39_pattern(*sym);
        if (!pattern) continue;
        int bar = 1;
        for (const char *el = pattern; *el; el++) {
            int width = *el == 'w' ? 3 : 1;
            if (bar) {
                lv_obj_t *rect = lv_obj_create(parent);
                lv_obj_set_pos(rect, x, 8);
                lv_obj_set_size(rect, width, 110);
                lv_obj_set_style_bg_color(rect, lv_color_hex(0x000000), 0);
                lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, 0);
                lv_obj_set_style_border_width(rect, 0, 0);
                lv_obj_set_style_radius(rect, 0, 0);
                lv_obj_set_style_pad_all(rect, 0, 0);
            }
            x += width;
            bar = !bar;
        }
        x += 1;
    }
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, ui_font(), 0);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, 0);
}

static void beep_task(void *arg)
{
    (void)arg;
    if (bsp_audio_init() == ESP_OK && bsp_audio_set_format(16000, 16, 1) == ESP_OK) {
        int16_t buf[160];
        for (int i = 0; i < 160; i++) buf[i] = (i & 8) ? 5000 : -5000;
        for (int n = 0; n < 6; n++) bsp_audio_write(buf, sizeof(buf));
    }
    vTaskDelete(NULL);
}

static void show_badge(void)
{
    lv_obj_t *body = ui_open(ui_tx(lang(), TX_BADGE), ui_tx(lang(), TX_FLIP_HINT));
    if (s_page == 0) {
        if (load_rgb(store_avatar_path(), 80, 80)) {
            lv_obj_t *canvas = lv_canvas_create(body);
            lv_canvas_set_buffer(canvas, s_pixels, 80, 80, LV_COLOR_FORMAT_RGB565);
            lv_obj_align(canvas, LV_ALIGN_TOP_MID, 0, 0);
        }
        lv_obj_t *label = lv_label_create(body);
        lv_obj_set_style_text_font(label, ui_font(), 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(label, 200);
        lv_label_set_text_fmt(label, "%s\n%s\n%s\n%s",
                              s_badge.field[BADGE_FIELD_ORG],
                              s_badge.field[BADGE_FIELD_TITLE],
                              s_badge.field[BADGE_FIELD_NAME],
                              s_badge.field[BADGE_FIELD_NAME_LATIN]);
        lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, 0);
    } else if (carrier_valid(s_cfg.carrier)) {
        code39_draw(body, s_cfg.carrier);
    } else {
        lv_obj_t *label = lv_label_create(body);
        lv_obj_set_style_text_font(label, ui_font(), 0);
        lv_label_set_text(label, ui_tx(lang(), TX_NONE_YET));
        lv_obj_center(label);
    }
}

static void show_note_text(const char *title)
{
    ui_note(title, s_note, ui_tx(lang(), TX_BACK_HINT));
    s_mode = MODE_NOTE;
}

static void fill_today(char *out, size_t cap)
{
    struct tm now;
    lunar_day_t lunar;
    int n = 0;
    if (!clock_get(&now)) {
        snprintf(out, cap, "%s", ui_tx(lang(), TX_NO_TIME));
        return;
    }
    n += snprintf(out + n, cap - (size_t)n, "%04d-%02d-%02d %02d:%02d\n",
                  now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
    if (lunar_from_solar(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, &lunar)) {
        char line[96];
        ui_lunar_line(lang(), &lunar, line, sizeof(line));
        n += snprintf(out + n, cap - (size_t)n, "%s\n", line);
        if (lunar.solar_term >= 0) {
            n += snprintf(out + n, cap - (size_t)n, "%s\n", ui_term_name(lang(), lunar.solar_term));
        }
        ui_huangli_line(lang(), lunar.jianchu, line, sizeof(line));
        n += snprintf(out + n, cap - (size_t)n, "%s\n", line);
    }
    cal_event_t events[CAL_MAX_EVENTS];
    int count = load_events(events, CAL_MAX_EVENTS);
    int next = cal_next_index(events, count, now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
    if (next < 0) snprintf(out + n, cap - (size_t)n, "%s", ui_tx(lang(), TX_NO_EVENT));
    else snprintf(out + n, cap - (size_t)n, "%02d:%02d %s", events[next].hour, events[next].minute, events[next].summary);
}

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    if (s_idle_due && s_mode == MODE_MENU && s_depth == 0 && !busy()) {
        s_idle_due = false;
        s_mode = MODE_IDLE;
        show_mode();
    } else if (s_sleep_due && !busy() && (s_mode == MODE_IDLE || (s_mode == MODE_MENU && s_depth == 0))) {
        s_sleep_due = false;
        if (s_mu) xSemaphoreGive(s_mu);
        power_deep_sleep_now(true);
        return;
    }
    if (s_mode == MODE_POMO) {
        int phase = s_pomo.phase;
        if (pomo_tick(&s_pomo, s_cfg.pomo_work, s_cfg.pomo_break, s_cfg.pomo_long, s_cfg.pomo_cycles) &&
            phase != s_pomo.phase) {
            xTaskCreate(beep_task, "beep", 3072, NULL, 4, NULL);
        }
        show_mode();
    } else if (s_mode == MODE_GAME && s_snake.alive) {
        snake_step(&s_snake);
        if (!s_snake.alive && s_snake.score > s_cfg.game_best) {
            s_cfg.game_best = (uint16_t)s_snake.score;
            store_save_cfg(&s_cfg);
        }
        show_mode();
    } else if (s_mode == MODE_IDLE || s_mode == MODE_MEMO || badge_ble_up()) {
        if (badge_ble_take_dirty()) {
            cfg_set_text(&s_cfg, CFG_TEXT_CARRIER, badge_ble_carrier(), strlen(badge_ble_carrier()));
            store_save_badge(&s_badge);
            store_save_cfg(&s_cfg);
        }
        show_mode();
    }
    if (s_mu) xSemaphoreGive(s_mu);
}

static void ensure_timer(void)
{
    if (!s_timer) s_timer = lv_timer_create(tick_cb, 500, NULL);
}

static void show_mode(void)
{
    kill_timer();
    int l = lang();
    if (s_mode == MODE_BADGE) {
        show_badge();
        return;
    }
    if (s_mode == MODE_MEMO) {
        char names[MEMO_SLOTS][16];
        int count = store_memo_list(names, MEMO_SLOTS);
        if (count == 0) {
            ui_note(ui_tx(l, TX_VOICE), ui_tx(l, TX_NO_MEMO), ui_tx(l, TX_BACK_HINT));
        } else {
            if (s_memo >= count) s_memo = count - 1;
            snprintf(s_note, sizeof(s_note), "%s\n%d/%d", names[s_memo], s_memo + 1, count);
            ui_note(ui_tx(l, TX_MEMO_LIST), s_note, ui_tx(l, TX_BACK_HINT));
        }
        ensure_timer();
        return;
    }
    if (s_mode == MODE_POMO) {
        snprintf(s_note, sizeof(s_note), "%s\n%02d:%02d",
                 ui_tx(l, s_pomo.phase == 0 ? TX_WORK : s_pomo.phase == 1 ? TX_BREAK : TX_LONG_BREAK),
                 s_pomo.remaining_sec / 60, s_pomo.remaining_sec % 60);
        ui_note(ui_tx(l, TX_POMO), s_note, ui_tx(l, TX_BACK_HINT));
        if (s_cfg.pomo_dim && s_pomo.running) bsp_display_backlight(15);
        else bsp_display_backlight(s_cfg.brightness);
        ensure_timer();
        return;
    }
    if (s_mode == MODE_ALBUM) {
        lv_obj_t *body = ui_open(ui_tx(l, TX_ALBUM), ui_tx(l, TX_FLIP_HINT));
        if (load_rgb(store_photo_path(s_photo), 120, 160)) {
            lv_obj_t *canvas = lv_canvas_create(body);
            lv_canvas_set_buffer(canvas, s_pixels, 120, 160, LV_COLOR_FORMAT_RGB565);
            lv_obj_center(canvas);
        }
        return;
    }
    if (s_mode == MODE_TODAY || s_mode == MODE_IDLE) {
        fill_today(s_note, sizeof(s_note));
        ui_note(ui_tx(l, s_mode == MODE_IDLE ? TX_IDLE : TX_TODAY), s_note, ui_tx(l, TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (s_mode == MODE_MONTH) {
        struct tm now;
        int year = 2026, month = 12;
        if (clock_get(&now)) {
            year = now.tm_year + 1900;
            month = now.tm_mon + 1;
        }
        int dim = 31;
        if (month == 4 || month == 6 || month == 9 || month == 11) dim = 30;
        if (month == 2) dim = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) ? 29 : 28;
        if (s_day > dim) s_day = dim;
        int lead = weekday_of(year, month, 1);
        char grid[220];
        int n = snprintf(grid, sizeof(grid), "%04d-%02d\n", year, month);
        for (int i = 0; i < lead && n < (int)sizeof(grid) - 4; i++) n += snprintf(grid + n, sizeof(grid) - (size_t)n, "   ");
        for (int d = 1; d <= dim; d++) {
            n += snprintf(grid + n, sizeof(grid) - (size_t)n, d == s_day ? "[%02d]" : " %02d", d);
            if ((lead + d) % 7 == 0) n += snprintf(grid + n, sizeof(grid) - (size_t)n, "\n");
        }
        ui_note(ui_tx(l, TX_MONTH), grid, ui_tx(l, TX_BACK_HINT));
        return;
    }
    if (s_mode == MODE_GAME) {
        snprintf(s_note, sizeof(s_note), "%s %d\n%s %u\n%s",
                 ui_tx(l, TX_SCORE), s_snake.score, ui_tx(l, TX_BEST), s_cfg.game_best,
                 s_snake.alive ? "" : ui_tx(l, TX_GAME_OVER));
        ui_note(ui_tx(l, TX_GAME), s_note, ui_tx(l, TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (s_mode == MODE_TESLA) {
        uint8_t pub[65] = {0};
        char hex[9] = "--------";
        char name[19] = "";
        if (tesla_ensure_key(pub) == ESP_OK) tesla_pubkey_hex(pub, hex);
        if (s_cfg.vin[0]) tesla_local_name_vin(s_cfg.vin, name);
        snprintf(s_note, sizeof(s_note), "%s %s\n%s %s\n%s\n%s",
                 ui_tx(l, TX_VIN), s_cfg.vin[0] ? s_cfg.vin : ui_tx(l, TX_NONE_YET),
                 "ID", hex, name, ui_tx(l, TX_NEED_CAR));
        ui_note(ui_tx(l, TX_TESLA), s_note, ui_tx(l, TX_BACK_HINT));
        return;
    }
    if (s_mode == MODE_NFC) {
        char vcard[240];
        size_t vlen = 0;
        lv_obj_t *body = ui_open(ui_tx(l, TX_NFC), ui_tx(l, TX_BACK_HINT));
        lv_obj_t *label = lv_label_create(body);
        lv_obj_set_style_text_font(label, ui_font(), 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(label, 200);
        lv_label_set_text_fmt(label, "%s\n%s\n%s", ui_tx(l, TX_TAG), ui_tx(l, TX_WRITE_HELP), ui_tx(l, TX_NO_CLONE));
        if (badge_vcard(&s_badge, vcard, sizeof(vcard), &vlen)) {
            lv_obj_t *qr = lv_qrcode_create(body);
            lv_qrcode_set_size(qr, 120);
            lv_qrcode_update(qr, vcard, (uint32_t)vlen);
            lv_obj_align(qr, LV_ALIGN_BOTTOM_MID, 0, 0);
        }
        (void)label;
        return;
    }
    if (s_mode == MODE_NOTE) {
        show_note_text(ui_tx(l, TX_SETTINGS));
        return;
    }
}

static void open_portal(void)
{
    net_bind((portal_bind_t){.cfg = &s_cfg, .badge = &s_badge});
    if (net_portal_start() == ESP_OK) {
        snprintf(s_note, sizeof(s_note), "%s\n192.168.4.1\nSSID Passport", ui_tx(lang(), TX_PORTAL_ON));
    } else {
        snprintf(s_note, sizeof(s_note), "%s", ui_tx(lang(), TX_FAIL));
    }
    s_mode = MODE_NOTE;
    show_note_text(ui_tx(lang(), TX_WIFI));
}

static void run_command(int cmd)
{
    uint8_t pub[65];
    uint8_t frame[800];
    size_t n = 0;
    if (tesla_ensure_key(pub) != ESP_OK ||
        tesla_build_ui_command(cmd, &s_cfg, pub, frame, sizeof(frame), &n) != ESP_OK) {
        snprintf(s_note, sizeof(s_note), "%s", ui_tx(lang(), TX_FAIL));
    } else {
        snprintf(s_note, sizeof(s_note), "%s\n%u bytes\n%s", ui_menu_label(lang(), ACT_CMD_UNLOCK + (cmd > 0 ? cmd - 1 : 0)),
                 (unsigned)n, ui_tx(lang(), TX_NEED_CAR));
    }
    (void)frame;
    s_mode = MODE_NOTE;
    show_note_text(ui_tx(lang(), TX_TESLA));
}

static void enter_hw_item(int index)
{
    if (index < 0 || index >= (int)(sizeof(k_demos) / sizeof(k_demos[0]))) return;
    badge_ble_stop();
    net_portal_stop();
    if (index == 2) bsp_audio_init();
    ui_close();
    k_demos[index].enter();
    s_demo = index;
    s_mode = MODE_HW;
    bsp_lvgl_unlock();
    if (k_demos[index].start) k_demos[index].start();
    bsp_lvgl_lock(1000);
}

static void leave_hw_item(void)
{
    if (s_demo < 0) return;
    const demo_entry_t *demo = &k_demos[s_demo];
    bsp_lvgl_unlock();
    if (demo->stop) demo->stop();
    bsp_lvgl_lock(1000);
    demo->exit();
    s_demo = -1;
    s_mode = MODE_MENU;
    show_menu();
}

static void activate(int id)
{
    if (id == ACT_SET_BADGE) { push_menu(k_badge_set, 3, false); return; }
    if (id == ACT_SET_VOICE) { push_menu(k_voice_set, 6, false); return; }
    if (id == ACT_SET_POMO) { push_menu(k_pomo_set, 6, false); return; }
    if (id == ACT_SET_ALBUM) { push_menu(k_album_set, 2, false); return; }
    if (id == ACT_SET_CAL) { push_menu(k_cal_set, 3, false); return; }
    if (id == ACT_SET_GAME) { push_menu(k_game_set, 1, false); return; }
    if (id == ACT_SET_IDLE) { push_menu(k_idle_set, 5, false); return; }
    if (id == ACT_SET_TESLA) { push_menu(k_tesla_set, 4, false); return; }
    if (id == ACT_SET_NFC) { push_menu(k_nfc_set, 1, false); return; }
    if (id == ACT_SET_HW) { push_menu(k_hw_set, 1, false); return; }
    if (id == APP_BADGE) { push_menu(k_badge_fn, 5, false); return; }
    if (id == APP_VOICE) { push_menu(k_voice_fn, 3, false); return; }
    if (id == APP_POMO) { push_menu(k_pomo_fn, 2, false); return; }
    if (id == APP_ALBUM) { push_menu(k_album_fn, 3, false); return; }
    if (id == APP_CAL) { push_menu(k_cal_fn, 4, false); return; }
    if (id == APP_GAME) { push_menu(k_game_fn, 2, false); return; }
    if (id == APP_IDLE) { push_menu(k_idle_fn, 2, false); return; }
    if (id == APP_TESLA) { push_menu(k_tesla_fn, 4, false); return; }
    if (id == APP_NFC) { push_menu(k_nfc_fn, 3, false); return; }
    if (id == APP_HW) { push_menu(k_hw_fn, 2, false); return; }
    if (id == APP_SETTINGS) { push_menu(k_settings, (int)(sizeof(k_settings) / sizeof(k_settings[0])), false); return; }
    if (id == ACT_BADGE_VIEW || id == ACT_BADGE_CODE) {
        s_page = id == ACT_BADGE_CODE;
        s_mode = MODE_BADGE;
        show_mode();
        return;
    }
    if (id == ACT_BADGE_BLE) {
        badge_ble_set_carrier(s_cfg.carrier);
        badge_ble_start(&s_badge);
        snprintf(s_note, sizeof(s_note), "AI-Passport\nFFF1-FFF6");
        s_mode = MODE_NOTE;
        show_note_text(ui_tx(lang(), TX_BLE));
        return;
    }
    if (id == ACT_BADGE_AP || id == ACT_ALBUM_UP || id == ACT_PORTAL) {
        open_portal();
        return;
    }
    if (id == ACT_VOICE_REC) {
        voice_record_start(&s_cfg);
        s_mode = MODE_MEMO;
        snprintf(s_note, sizeof(s_note), "%s", ui_tx(lang(), TX_REC_NOW));
        ui_note(ui_tx(lang(), TX_VOICE), s_note, ui_tx(lang(), TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (id == ACT_VOICE_LIST) {
        s_memo = 0;
        s_mode = MODE_MEMO;
        show_mode();
        return;
    }
    if (id == ACT_POMO_RUN) {
        pomo_start(&s_pomo, s_cfg.pomo_work);
        s_mode = MODE_POMO;
        show_mode();
        return;
    }
    if (id == ACT_ALBUM_VIEW) {
        s_photo = 0;
        s_mode = MODE_ALBUM;
        show_mode();
        return;
    }
    if (id == ACT_CAL_TODAY) { s_mode = MODE_TODAY; show_mode(); return; }
    if (id == ACT_CAL_MONTH) { s_mode = MODE_MONTH; show_mode(); return; }
    if (id == ACT_CAL_SYNC) {
        bsp_lvgl_unlock();
        esp_err_t err = s_cfg.ics_url[0] ? net_fetch_ics(&s_cfg) : net_sync_clock(&s_cfg);
        bsp_lvgl_lock(1000);
        snprintf(s_note, sizeof(s_note), "%s", ui_tx(lang(), err == ESP_OK ? TX_SAVED : TX_FAIL));
        s_mode = MODE_NOTE;
        show_note_text(ui_tx(lang(), TX_SYNC));
        return;
    }
    if (id == ACT_GAME_PLAY) {
        snake_init(&s_snake, (uint32_t)esp_timer_get_time());
        s_mode = MODE_GAME;
        show_mode();
        return;
    }
    if (id == ACT_IDLE_SHOW) { s_mode = MODE_IDLE; show_mode(); return; }
    if (id == ACT_TESLA_STATUS || id == ACT_TESLA_PAIR) {
        if (id == ACT_TESLA_PAIR) run_command(0);
        else { s_mode = MODE_TESLA; show_mode(); }
        return;
    }
    if (id == ACT_TESLA_CMD) { push_menu(k_tesla_cmd, 6, false); return; }
    if (id >= ACT_CMD_UNLOCK && id <= ACT_CMD_CHARGE) {
        run_command(id - ACT_CMD_UNLOCK + 1);
        return;
    }
    if (id == ACT_NFC_INFO || id == ACT_NFC_QR) { s_mode = MODE_NFC; show_mode(); return; }
    if (id == ACT_HW_SHOW) {
        static menu_item_t items[7];
        for (int i = 0; i < 7; i++) {
            items[i] = (menu_item_t){ACT_HW_SHOW + 1 + i, MENU_KIND_ACTION, 1, 0, 0, 1};
        }
        push_menu(items, 7, false);
        return;
    }
    if (id > ACT_HW_SHOW && id <= ACT_HW_SHOW + 7) {
        enter_hw_item(id - ACT_HW_SHOW - 1);
        return;
    }
    if (id == ACT_ABOUT) {
        snprintf(s_note, sizeof(s_note), "Passport launcher\nIDF %s\nbuild feature/passport-launcher", IDF_VER);
        s_mode = MODE_NOTE;
        show_note_text(ui_tx(lang(), TX_ABOUT));
        return;
    }
    if (id == ACT_BATTERY) {
        snprintf(s_note, sizeof(s_note), "%d%%\n%d mV", bsp_battery_soc(), bsp_battery_mv());
        s_mode = MODE_NOTE;
        show_note_text(ui_tx(lang(), TX_BATTERY));
        return;
    }
}

static void go_back(void)
{
    if (s_demo >= 0) {
        leave_hw_item();
        return;
    }
    if (s_mode == MODE_POMO) {
        s_pomo.running = 0;
        bsp_display_backlight(s_cfg.brightness);
    }
    if (s_mode != MODE_MENU) {
        voice_request_stop();
        if (s_mode == MODE_NOTE && net_portal_up()) net_portal_stop();
        if (badge_ble_up() && s_mode == MODE_NOTE) {
            badge_ble_stop();
            store_save_badge(&s_badge);
        }
        s_mode = MODE_MENU;
        show_menu();
        return;
    }
    if (s_depth > 0) {
        s_depth--;
        show_menu();
        return;
    }
        power_deep_sleep_now(true);
}

void shell_boot(void)
{
    s_mu = xSemaphoreCreateMutex();
    store_mount();
    store_load_cfg(&s_cfg);
    store_load_badge(&s_badge);
    setenv("TZ", "CST-8", 1);
    tzset();
    ui_font_init();
    bsp_display_backlight(s_cfg.brightness);
    const esp_timer_create_args_t args = {.callback = idle_timer_cb, .name = "idle"};
    esp_timer_create(&args, &s_idle);
    if (bsp_lvgl_lock(1000)) {
        s_depth = -1;
        push_menu(k_home, (int)(sizeof(k_home) / sizeof(k_home[0])), true);
        bsp_lvgl_unlock();
    }
    arm_idle();
    ESP_LOGI(TAG, "launcher ready");
}

void shell_input(bsp_btn_t btn, bsp_btn_ev_t ev)
{
    if (ev != BSP_BTN_CLICK && ev != BSP_BTN_LONG) return;
    if (!bsp_lvgl_lock(500)) return;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    arm_idle();
    if (s_demo >= 0) {
        if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) leave_hw_item();
        else k_demos[s_demo].key(btn, ev);
        bsp_lvgl_unlock();
        if (s_mu) xSemaphoreGive(s_mu);
        return;
    }
    bool shortcut = ev == BSP_BTN_LONG &&
                    ((s_cfg.memo_shortcut == 1 && btn == BSP_BTN_UP) ||
                     (s_cfg.memo_shortcut == 2 && btn == BSP_BTN_DOWN));
    if (shortcut && voice_state() == VOICE_IDLE && s_mode != MODE_MEMO) {
        voice_record_start(&s_cfg);
        s_mode = MODE_MEMO;
        snprintf(s_note, sizeof(s_note), "%s", ui_tx(lang(), TX_REC_NOW));
        ui_note(ui_tx(lang(), TX_VOICE), s_note, ui_tx(lang(), TX_BACK_HINT));
        ensure_timer();
        bsp_lvgl_unlock();
        if (s_mu) xSemaphoreGive(s_mu);
        return;
    }
    if (s_mode == MODE_MENU) {
        menu_state_t *st = &s_stack[s_depth];
        int current = 0;
        if (st->cursor >= 0) current = cfg_get(&s_cfg, st->items[st->cursor].id);
        menu_input_t input = MENU_IN_OK;
        if (btn == BSP_BTN_UP && ev == BSP_BTN_CLICK) input = MENU_IN_UP;
        else if (btn == BSP_BTN_DOWN && ev == BSP_BTN_CLICK) input = MENU_IN_DOWN;
        else if (btn == BSP_BTN_OK && ev == BSP_BTN_LONG) input = MENU_IN_BACK;
        else if (!(btn == BSP_BTN_OK && ev == BSP_BTN_CLICK)) {
            bsp_lvgl_unlock();
            if (s_mu) xSemaphoreGive(s_mu);
            return;
        }
        menu_event_t event = menu_handle(st, input, current);
        if (event.kind == MENU_EV_CHANGED) {
            cfg_set(&s_cfg, event.id, event.value);
            if (event.id == SET_BRIGHTNESS) bsp_display_backlight(s_cfg.brightness);
            if (event.id == SET_LANG || event.id == SET_ENABLE_BADGE) {
                /* visibility refreshes when returning home */
            }
            store_save_cfg(&s_cfg);
            show_menu();
        } else if (event.kind == MENU_EV_ACTIVATE) activate(event.id);
        else if (event.kind == MENU_EV_BACK) go_back();
        else if (event.kind == MENU_EV_REDRAW) show_menu();
        bsp_lvgl_unlock();
        if (s_mu) xSemaphoreGive(s_mu);
        return;
    }
    if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
        go_back();
        bsp_lvgl_unlock();
        if (s_mu) xSemaphoreGive(s_mu);
        return;
    }
    if (ev != BSP_BTN_CLICK) {
        bsp_lvgl_unlock();
        if (s_mu) xSemaphoreGive(s_mu);
        return;
    }
    if (s_mode == MODE_BADGE) {
        s_page = btn == BSP_BTN_UP ? 0 : 1;
        show_mode();
    } else if (s_mode == MODE_MEMO) {
        char path[40];
        if (btn == BSP_BTN_UP) s_memo = s_memo > 0 ? s_memo - 1 : 0;
        if (btn == BSP_BTN_DOWN) s_memo++;
        if (btn == BSP_BTN_OK && store_memo_path(s_memo, path, sizeof(path)) == ESP_OK) voice_play(path, &s_cfg);
        show_mode();
    } else if (s_mode == MODE_POMO && btn == BSP_BTN_OK) {
        pomo_toggle(&s_pomo);
        show_mode();
    } else if (s_mode == MODE_ALBUM) {
        if (btn == BSP_BTN_UP && s_photo > 0) s_photo--;
        if (btn == BSP_BTN_DOWN && s_photo < 5) s_photo++;
        show_mode();
    } else if (s_mode == MODE_MONTH) {
        if (btn == BSP_BTN_UP && s_day > 1) s_day--;
        if (btn == BSP_BTN_DOWN) s_day++;
        if (btn == BSP_BTN_OK) s_mode = MODE_TODAY;
        show_mode();
    } else if (s_mode == MODE_GAME) {
        if (!s_snake.alive && btn == BSP_BTN_OK) snake_init(&s_snake, (uint32_t)esp_timer_get_time());
        else if (btn == BSP_BTN_UP) snake_turn(&s_snake, -1);
        else if (btn == BSP_BTN_DOWN) snake_turn(&s_snake, 1);
        show_mode();
    } else if (s_mode == MODE_IDLE && btn == BSP_BTN_OK) {
        s_mode = MODE_MENU;
        show_menu();
    }
    bsp_lvgl_unlock();
    if (s_mu) xSemaphoreGive(s_mu);
}
