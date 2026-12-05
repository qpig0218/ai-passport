#include "app_shell.h"

#include "ancs_client.h"
#include "badge_ble.h"
#include "cal_job.h"
#include "namecard.h"
#include "badge_img.h"
#include "badge_pages.h"
#include "badge_store.h"
#include "code39_layout.h"
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "carrier.h"
#include "ics_parse.h"
#include "idle_gate.h"
#include "lunar.h"
#include "menu_model.h"
#include "net_portal.h"
#include "pomo.h"
#include "passport_cfg.h"
#include "passport_text.h"
#include "power.h"
#include "secrets.h"
#include "shell_ids.h"
#include "snake.h"
#include "store.h"
#include "tesla_device.h"
#include "ui_kit.h"
#include "voice_io.h"

#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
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
    MODE_NOTIFY,
    MODE_CARD,
    MODE_FEED,
};

static passport_cfg_t s_cfg;
static badge_profile_t s_badge;
static badge_pages_t s_pages;
static lv_image_dsc_t s_badge_dsc;
static menu_state_t s_stack[4];
static int s_depth;
static int s_mode;
static int s_page;
static int s_row;
static int s_card_line;
static int s_memo;
static int s_photo;
static int s_day = 1;
static int s_demo = -1;
static char s_note[320];
static pomo_t s_pomo;
static snake_t s_snake;
static lv_timer_t *s_timer;
static lv_timer_t *s_idle_consumer;
static SemaphoreHandle_t s_mu;
static esp_timer_handle_t s_idle;
static idle_gate_t s_gate;
static volatile bool s_idle_due;
static volatile bool s_sleep_due;
static int64_t s_active_us;
static int64_t s_pomo_us;
static int s_hw_color;
static int s_hw_bl;
static int s_hw_choice;
static volatile int s_hw_scan;
static char s_hw_report[160];
static void *s_pixels;
static int s_img_w;
static int s_img_h;
static lv_image_dsc_t s_img_dsc;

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
    {ACT_NOTIFY, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_NAMECARD, MENU_KIND_ACTION, 1, 0, 0, 1},
    {ACT_CAL_FEED, MENU_KIND_ACTION, 1, 0, 0, 1},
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
    idle_gate_arm(&s_gate, s_cfg.idle_sec, s_cfg.sleep_sec);
    if (s_idle) esp_timer_stop(s_idle);
    if (s_gate.rearm_sec && s_idle) {
        esp_timer_start_once(s_idle, (uint64_t)s_gate.rearm_sec * 1000000ULL);
    }
}

static void idle_timer_cb(void *arg)
{
    (void)arg;
    idle_gate_on_fire(&s_gate, s_cfg.idle_sec, s_cfg.sleep_sec);
    if (s_gate.idle_due) s_idle_due = true;
    if (s_gate.sleep_due) s_sleep_due = true;
    if (s_gate.rearm_sec && s_idle) {
        esp_timer_start_once(s_idle, (uint64_t)s_gate.rearm_sec * 1000000ULL);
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
static void show_hw(void);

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

static void apply_home_visibility(void)
{
    if (s_depth != 0) return;
    menu_state_t *st = &s_stack[0];
    for (int i = 0; i < st->count; i++) {
        st->items[i].visible = st->items[i].id >= ACT_NOTIFY || cfg_app_enabled(&s_cfg, st->items[i].id);
    }
    if (st->cursor < 0 || st->cursor >= st->count || !st->items[st->cursor].visible) {
        st->cursor = 0;
        for (int i = 0; i < st->count; i++) {
            if (st->items[i].visible) {
                st->cursor = i;
                break;
            }
        }
    }
}

static void show_menu(void)
{
    kill_timer();
    drop_pixels();
    apply_home_visibility();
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

static bool load_rgb(const char *path, int fallback_w, int fallback_h)
{
    drop_pixels();
    FILE *file = fopen(path, "rb");
    uint8_t hdr[8];
    int w = 0;
    int h = 0;
    if (file && fread(hdr, 1, 8, file) == 8 && memcmp(hdr, "PPIM", 4) == 0) {
        w = hdr[4] | (hdr[5] << 8);
        h = hdr[6] | (hdr[7] << 8);
    }
    if (w < 16 || h < 16 || w > 160 || h > 220) {
        if (file) fclose(file);
        file = NULL;
        w = fallback_w;
        h = fallback_h;
    }
    size_t bytes = (size_t)w * (size_t)h * 2;
    s_pixels = malloc(bytes);
    if (!s_pixels) {
        if (file) fclose(file);
        return false;
    }
    if (!file || fread(s_pixels, 1, bytes, file) != bytes) {
        if (file) fclose(file);
        paint_rgb(s_pixels, w, h, path ? (unsigned char)path[strlen(path) - 1] : 1);
    } else {
        fclose(file);
    }
    s_img_w = w;
    s_img_h = h;
    return true;
}

static void code39_draw(lv_obj_t *parent, const char *text)
{
    char coded[16];
    snprintf(coded, sizeof(coded), "*%s*", text);
    int x = 8;
    for (const char *sym = coded; *sym; sym++) {
        const char *pattern = code39_pattern(*sym);
        if (!pattern) continue;
        int bar = 1;
        for (const char *el = pattern; *el; el++) {
            int width = *el == 'w' ? 3 : 1;
            if (bar) {
                lv_obj_t *rect = lv_obj_create(parent);
                lv_obj_set_pos(rect, x, 10);
                lv_obj_set_size(rect, width, 120);
                lv_obj_set_style_bg_color(rect, lv_color_hex(0x111111), 0);
                lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, 0);
                lv_obj_set_style_border_width(rect, 0, 0);
                lv_obj_set_style_radius(rect, 0, 0);
                lv_obj_set_style_pad_all(rect, 0, 0);
                lv_obj_remove_flag(rect, LV_OBJ_FLAG_SCROLLABLE);
            }
            x += width;
            bar = !bar;
        }
        x += 1;
    }
}

static bool text_has_cjk(const char *text)
{
    if (!text) return false;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p >= 0x80) return true;
    }
    return false;
}

static void ascii_upper_copy(const char *src, char *out, size_t cap)
{
    size_t n = 0;
    if (!src) src = "";
    for (const unsigned char *p = (const unsigned char *)src; *p && n + 1 < cap; p++) {
        if (*p >= 0x80) break;
        unsigned char c = *p;
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        out[n++] = (char)c;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = '\0';
}

static void flat_obj(lv_obj_t *obj)
{
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static void badge_chrome(lv_obj_t *screen, int page, int pages)
{
    int soc = bsp_battery_soc();
    lv_obj_t *pct = lv_label_create(screen);
    lv_obj_set_style_text_font(pct, ui_font_mono(), 0);
    lv_obj_set_style_text_color(pct, lv_color_hex(0xF4EFE6), 0);
    if (soc < 0) lv_label_set_text(pct, "--");
    else lv_label_set_text_fmt(pct, "%d%%", soc);
    lv_obj_align(pct, LV_ALIGN_TOP_RIGHT, -34, 10);

    lv_obj_t *shell = lv_obj_create(screen);
    lv_obj_set_size(shell, 20, 11);
    lv_obj_align(shell, LV_ALIGN_TOP_RIGHT, -10, 14);
    lv_obj_set_style_bg_opa(shell, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(shell, lv_color_hex(0xF4EFE6), 0);
    lv_obj_set_style_border_width(shell, 1, 0);
    lv_obj_set_style_radius(shell, 2, 0);
    lv_obj_set_style_pad_all(shell, 1, 0);
    lv_obj_remove_flag(shell, LV_OBJ_FLAG_SCROLLABLE);
    if (soc >= 0) {
        int width = soc * 16 / 100;
        if (width < 1) width = 1;
        lv_obj_t *fill = lv_obj_create(shell);
        lv_obj_set_size(fill, width, 7);
        lv_obj_align(fill, LV_ALIGN_LEFT_MID, 0, 0);
        flat_obj(fill);
        lv_obj_set_style_bg_color(fill, lv_color_hex(0xF4EFE6), 0);
        lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
    }

    lv_obj_t *pill = lv_obj_create(screen);
    lv_obj_set_size(pill, 44, 22);
    lv_obj_align(pill, LV_ALIGN_BOTTOM_RIGHT, -10, -12);
    lv_obj_set_style_radius(pill, 11, 0);
    lv_obj_set_style_bg_color(pill, lv_color_hex(0x141414), 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_80, 0);
    lv_obj_set_style_border_width(pill, 0, 0);
    lv_obj_remove_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *index = lv_label_create(pill);
    lv_obj_set_style_text_font(index, ui_font_mono(), 0);
    lv_obj_set_style_text_color(index, lv_color_hex(0xF4EFE6), 0);
    lv_label_set_text_fmt(index, "%d/%d", page, pages);
    lv_obj_center(index);
}

static void badge_fallback_text(lv_obj_t *screen, int slot)
{
    const badge_face_t *face = &s_pages.face[slot];
    lv_obj_t *brand = lv_label_create(screen);
    lv_obj_set_style_text_font(brand, slot == 0 ? ui_font() : ui_font_mono(), 0);
    lv_obj_set_style_text_color(brand, lv_color_hex(0xF4EFE6), 0);
    lv_label_set_text(brand, face->brand);
    lv_obj_set_pos(brand, 14, 10);

    if (slot == 1 && face->role[0]) {
        lv_obj_t *kicker = lv_label_create(screen);
        lv_obj_set_style_text_font(kicker, ui_font_mono(), 0);
        lv_obj_set_style_text_color(kicker, lv_color_hex(0xE6B15A), 0);
        lv_label_set_text(kicker, face->role);
        lv_obj_set_pos(kicker, 16, 186);
    }
    lv_obj_t *bar = lv_obj_create(screen);
    lv_obj_set_pos(bar, 12, 214);
    lv_obj_set_size(bar, 4, 40);
    flat_obj(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xE6B15A), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_t *name = lv_label_create(screen);
    lv_obj_set_style_text_font(name, slot == 0 ? ui_font() : ui_font_display(), 0);
    lv_obj_set_style_text_color(name, lv_color_hex(0xF7F4EE), 0);
    lv_label_set_text(name, face->name);
    lv_obj_set_pos(name, 22, slot == 0 ? 214 : 206);
    lv_obj_set_width(name, 200);
    lv_label_set_long_mode(name, LV_LABEL_LONG_CLIP);
    lv_obj_t *org = lv_label_create(screen);
    lv_obj_set_style_text_font(org, slot == 0 ? ui_font() : ui_font_mono(), 0);
    lv_obj_set_style_text_color(org, lv_color_hex(0xF4EFE6), 0);
    lv_label_set_text(org, face->org);
    lv_obj_set_pos(org, 16, 274);
    if (slot == 0) {
        lv_obj_t *role = lv_label_create(screen);
        lv_obj_set_style_text_font(role, ui_font(), 0);
        lv_obj_set_style_text_color(role, lv_color_hex(0xE6B15A), 0);
        lv_label_set_text(role, face->role);
        lv_obj_set_pos(role, 16, 296);
        lv_obj_set_width(role, 180);
        lv_label_set_long_mode(role, LV_LABEL_LONG_CLIP);
    }
}

static void show_photo_page(lv_obj_t *screen, int slot)
{
    const uint8_t *pixels = NULL;
    if (badge_img_view(slot, &pixels)) {
        memset(&s_badge_dsc, 0, sizeof(s_badge_dsc));
        s_badge_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
        s_badge_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
        s_badge_dsc.header.w = BADGE_IMG_W;
        s_badge_dsc.header.h = BADGE_IMG_H;
        s_badge_dsc.header.stride = BADGE_IMG_W * 2;
        s_badge_dsc.data_size = BADGE_IMG_PIXELS;
        s_badge_dsc.data = pixels;
        lv_obj_t *img = lv_image_create(screen);
        lv_image_set_src(img, &s_badge_dsc);
        lv_obj_set_pos(img, 0, 0);
        flat_obj(img);
    } else {
        badge_fallback_text(screen, slot);
    }
    badge_chrome(screen, slot + 1, BADGE_FACE_COUNT);
}

static void show_carrier_page(lv_obj_t *screen)
{
    code39_bar_t bars[80];
    code39_metrics_t metrics;
    int count;
    lv_obj_set_style_bg_color(screen, lv_color_hex(0xFFFFFF), 0);
    lv_obj_t *heading = lv_label_create(screen);
    lv_obj_set_style_text_font(heading, ui_font_mono(), 0);
    lv_obj_set_style_text_color(heading, lv_color_hex(0x1C1F24), 0);
    lv_label_set_text(heading, "CARRIER");
    lv_obj_set_pos(heading, 8, 2);
    lv_obj_t *cjk = lv_label_create(screen);
    lv_obj_set_style_text_font(cjk, ui_font(), 0);
    lv_obj_set_style_text_color(cjk, lv_color_hex(0x1C1F24), 0);
    lv_label_set_text(cjk, ui_tx(lang(), TX_CODE));
    lv_obj_set_pos(cjk, 92, 0);

    if (!carrier_valid(s_cfg.carrier)) {
        lv_obj_t *missing = lv_label_create(screen);
        lv_obj_set_style_text_font(missing, ui_font(), 0);
        lv_label_set_text(missing, ui_tx(lang(), TX_NONE_YET));
        lv_obj_center(missing);
        return;
    }
    count = code39_layout_vertical(s_cfg.carrier, 0, 22, 240, 298, 100, bars, 80, &metrics);
    for (int i = 0; i < count; i++) {
        lv_obj_t *rect = lv_obj_create(screen);
        lv_obj_set_pos(rect, bars[i].x, bars[i].y);
        lv_obj_set_size(rect, bars[i].w, bars[i].h);
        flat_obj(rect);
        lv_obj_set_style_bg_color(rect, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, 0);
    }
    lv_obj_t *code = lv_label_create(screen);
    lv_obj_set_style_text_font(code, ui_font_mono(), 0);
    lv_obj_set_style_text_color(code, lv_color_hex(0x111111), 0);
    lv_label_set_text(code, s_cfg.carrier);
    lv_obj_set_pos(code, metrics.text_x, metrics.text_y);
    lv_obj_set_width(code, 96);
    lv_label_set_long_mode(code, LV_LABEL_LONG_WRAP);
}

static void show_badge(void)
{
    lv_obj_t *screen = ui_stage(s_page == 2 ? 0xFFFFFF : 0x1C1F24);
    if (s_page == 2) {
        bsp_display_backlight(100);
        show_carrier_page(screen);
        return;
    }
    bsp_display_backlight(s_cfg.brightness);
    show_photo_page(screen, s_page);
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

static void idle_consume_cb(lv_timer_t *timer)
{
    (void)timer;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    if (s_idle_due && s_mode == MODE_MENU && s_depth == 0 && !busy()) {
        s_idle_due = false;
        s_gate.idle_due = 0;
        s_mode = MODE_IDLE;
        show_mode();
    } else if (s_sleep_due && !busy() && (s_mode == MODE_IDLE || (s_mode == MODE_MENU && s_depth == 0))) {
        s_sleep_due = false;
        s_gate.sleep_due = 0;
        if (s_mu) xSemaphoreGive(s_mu);
        power_deep_sleep_now(true);
        return;
    }
    if (s_mu) xSemaphoreGive(s_mu);
}

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    if (s_mode == MODE_POMO && s_pomo.running) {
        int64_t now = esp_timer_get_time();
        int steps = (int)((now - s_pomo_us) / 1000000LL);
        if (steps > 0) {
            if (steps > 3) steps = 3;
            s_pomo_us += (int64_t)steps * 1000000LL;
            int beep = 0;
            for (int i = 0; i < steps; i++) {
                int phase = s_pomo.phase;
                if (pomo_tick(&s_pomo, s_cfg.pomo_work, s_cfg.pomo_break, s_cfg.pomo_long, s_cfg.pomo_cycles) &&
                    phase != s_pomo.phase) {
                    beep = 1;
                }
            }
            if (beep) xTaskCreate(beep_task, "beep", 3072, NULL, 4, NULL);
            show_mode();
        }
    } else if (s_mode == MODE_GAME && s_snake.alive) {
        snake_step(&s_snake);
        if (!s_snake.alive && s_snake.score > s_cfg.game_best) {
            s_cfg.game_best = (uint16_t)s_snake.score;
            store_save_cfg(&s_cfg);
        }
        show_mode();
    } else if (s_mode == MODE_HW && (s_demo == 1 || s_demo == 3 || s_hw_scan == 2)) {
        if (s_hw_scan == 2) s_hw_scan = 3;
        show_mode();
    } else if (s_mode == MODE_NOTIFY || s_mode == MODE_FEED || s_mode == MODE_IDLE || s_mode == MODE_MEMO || badge_ble_up()) {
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
    if (s_mode == MODE_HW) {
        show_hw();
        return;
    }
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
            lv_canvas_set_buffer(canvas, s_pixels, s_img_w, s_img_h, LV_COLOR_FORMAT_RGB565);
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
        lv_obj_t *body = ui_open(ui_tx(l, TX_GAME), ui_tx(l, TX_BACK_HINT));
        for (int y = 0; y < SNAKE_H; y++) {
            for (int x = 0; x < SNAKE_W; x++) {
                lv_obj_t *cell = lv_obj_create(body);
                lv_obj_set_size(cell, 10, 10);
                lv_obj_set_pos(cell, x * 12, y * 11);
                lv_obj_set_style_border_width(cell, 0, 0);
                lv_obj_set_style_radius(cell, 1, 0);
                lv_obj_set_style_pad_all(cell, 0, 0);
                lv_obj_remove_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
                uint32_t color = 0xE4DCCE;
                if (x == s_snake.food_x && y == s_snake.food_y) color = 0xC4552A;
                for (int i = 0; i < s_snake.len; i++) {
                    if (s_snake.x[i] == x && s_snake.y[i] == y) color = i == 0 ? 0x143D2E : 0x2F6B4F;
                }
                lv_obj_set_style_bg_color(cell, lv_color_hex(color), 0);
            }
        }
        lv_obj_t *score = lv_label_create(body);
        lv_obj_set_style_text_font(score, ui_font(), 0);
        lv_label_set_text_fmt(score, "%s %d  %s %u%s", ui_tx(l, TX_SCORE), s_snake.score, ui_tx(l, TX_BEST),
                              s_cfg.game_best, s_snake.alive ? "" : ui_tx(l, TX_GAME_OVER));
        lv_obj_align(score, LV_ALIGN_BOTTOM_LEFT, 0, 0);
        ensure_timer();
        return;
    }
    if (s_mode == MODE_NOTIFY) {
        char rows[ANCS_SLOTS][72];
        int count = ancs_copy(0, NULL);
        ancs_phase_t phase = ancs_phase();
        if (phase != ANCS_READY || count == 0) {
            const char *body = phase == ANCS_FAILED ? ui_tx(l, TX_FAIL) : ui_tx(l, TX_NOT_PAIRED);
            snprintf(s_note, sizeof(s_note), "%s\nAndroid ANCS unsupported", body);
            ui_note(ui_tx(l, TX_NOTIFY), s_note, ui_tx(l, TX_BACK_HINT));
            ensure_timer();
            return;
        }
        if (s_row >= count) s_row = count - 1;
        if (s_row < 0) s_row = 0;
        for (int i = 0; i < count; i++) {
            ancs_note_t note;
            ancs_copy(i, &note);
            snprintf(rows[i], sizeof(rows[i]), "%s", note.title[0] ? note.title : note.app);
        }
        ui_menu(ui_tx(l, TX_NOTIFY), ui_tx(l, TX_BACK_HINT), rows, count, s_row);
        ensure_timer();
        return;
    }
    if (s_mode == MODE_CARD) {
        const char *payload = s_card_line ? namecard_line() : namecard_vcard();
        uint8_t ndef[144];
        size_t nlen = 0;
        lv_obj_t *body = ui_open(ui_tx(l, TX_NAMECARD), ui_tx(l, TX_BACK_HINT));
        lv_obj_t *qr = lv_qrcode_create(body);
        lv_qrcode_set_size(qr, 132);
        lv_qrcode_update(qr, payload, (uint32_t)strlen(payload));
        lv_obj_align(qr, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_t *hint = lv_label_create(body);
        lv_obj_set_style_text_font(hint, ui_font(), 0);
        lv_obj_set_style_text_color(hint, lv_color_hex(0xF4EFE6), 0);
        lv_obj_set_width(hint, 200);
        lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
        namecard_ntag_ndef(ndef, sizeof(ndef), &nlen);
        lv_label_set_text_fmt(hint, "%s\n%s\nNTAG213 %u", ui_tx(l, TX_TAG), ui_tx(l, TX_WRITE_HELP), (unsigned)nlen);
        lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, 0);
        (void)qr;
        return;
    }
    if (s_mode == MODE_FEED) {
        cal_event_t events[8];
        char rows[8][72];
        int count = cal_job_copy(events, 8);
        int state = cal_job_state();
        if (count > 8) count = 8;
        if (state == 4) {
            ui_note(ui_tx(l, TX_CAL), ui_tx(l, TX_NO_SECRET), ui_tx(l, TX_BACK_HINT));
            return;
        }
        if (state == 1 && count == 0) {
            ui_note(ui_tx(l, TX_CAL), ui_tx(l, TX_SYNC), ui_tx(l, TX_BACK_HINT));
            ensure_timer();
            return;
        }
        if (state == 3 && count == 0) {
            ui_note(ui_tx(l, TX_CAL), ui_tx(l, TX_FAIL), ui_tx(l, TX_BACK_HINT));
            return;
        }
        if (count == 0) {
            ui_note(ui_tx(l, TX_CAL), ui_tx(l, TX_NO_EVENT), ui_tx(l, TX_BACK_HINT));
            return;
        }
        if (s_row >= count) s_row = count - 1;
        for (int i = 0; i < count; i++) {
            snprintf(rows[i], sizeof(rows[i]), "%02d/%02d %02d:%02d %s", events[i].month, events[i].day,
                     events[i].hour, events[i].minute, events[i].summary);
        }
        ui_menu(ui_tx(l, TX_CAL), ui_tx(l, TX_BACK_HINT), rows, count, s_row);
        ensure_timer();
        return;
    }
    if (s_mode == MODE_TESLA) {
        uint8_t pub[65] = {0};
        char hex[9] = "--------";
        char name[19] = "";
        if (tesla_ensure_key(pub) == ESP_OK) tesla_pubkey_hex(pub, hex);
        if (s_cfg.vin[0]) tesla_local_name_vin(s_cfg.vin, name);
        snprintf(s_note, sizeof(s_note), "%s\n%s\n%s",
                 ui_tx(l, TX_TESLA_BLOCK), ui_tx(l, TX_READER_OFF), ui_tx(l, TX_NEED_CAR));
        (void)hex;
        (void)name;
        (void)pub;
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
    net_bind((portal_bind_t){.cfg = &s_cfg, .badge = &s_badge, .pages = &s_pages});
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
    (void)cmd;
    snprintf(s_note, sizeof(s_note), "%s\n%s", ui_tx(lang(), TX_TESLA_BLOCK), ui_tx(lang(), TX_NEED_CAR));
    s_mode = MODE_NOTE;
    show_note_text(ui_tx(lang(), TX_TESLA));
}

static void hw_scan_task(void *arg)
{
    (void)arg;
    char text[160];
    text[0] = '\0';
    net_scan_report(text, sizeof(text));
    memcpy(s_hw_report, text, sizeof(s_hw_report) - 1);
    s_hw_report[sizeof(s_hw_report) - 1] = '\0';
    s_hw_scan = 2;
    vTaskDelete(NULL);
}

static void show_hw(void)
{
    int l = lang();
    static const int titles[] = {TX_DISPLAY, TX_BUTTONS, TX_AUDIO, TX_BATTERY, TX_WIFI_DEMO, TX_BLE, TX_LOW_POWER};
    const char *title = (s_demo >= 0 && s_demo < 7) ? ui_tx(l, titles[s_demo]) : ui_tx(l, TX_HW);
    if (s_demo == 0) {
        static const uint32_t colors[] = {0xC4552A, 0x2F6B4F, 0x1D4E89, 0xF4EFE4, 0x1C1A17};
        static const char *names[] = {"RED", "GREEN", "BLUE", "WHITE", "BLACK"};
        static const int levels[] = {100, 50, 10};
        lv_obj_t *body = ui_open(title, ui_tx(l, TX_BACK_HINT));
        lv_obj_set_style_bg_color(body, lv_color_hex(colors[s_hw_color % 5]), 0);
        lv_obj_t *label = lv_label_create(body);
        lv_obj_set_style_text_font(label, ui_font(), 0);
        lv_obj_set_style_text_color(label, s_hw_color == 3 ? lv_color_hex(0x1C1A17) : lv_color_white(), 0);
        lv_label_set_text_fmt(label, "%s\n%d%%", names[s_hw_color % 5], levels[s_hw_bl % 3]);
        lv_obj_center(label);
        return;
    }
    if (s_demo == 1) {
        int mv = bsp_button_read_mv();
        snprintf(s_note, sizeof(s_note), "%d mV\n%s", mv, s_hw_report);
        ui_note(title, s_note, ui_tx(l, TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (s_demo == 2) {
        ui_note(title, "OK", ui_tx(l, TX_BACK_HINT));
        return;
    }
    if (s_demo == 3) {
        snprintf(s_note, sizeof(s_note), "%d%%\n%d mV", bsp_battery_soc(), bsp_battery_mv());
        ui_note(title, s_note, ui_tx(l, TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (s_demo == 4) {
        snprintf(s_note, sizeof(s_note), "%s", s_hw_scan == 1 ? "..." : (s_hw_report[0] ? s_hw_report : "OK"));
        ui_note(title, s_note, ui_tx(l, TX_BACK_HINT));
        ensure_timer();
        return;
    }
    if (s_demo == 5) {
        ui_note(title, "AI-Passport", ui_tx(l, TX_BACK_HINT));
        return;
    }
    snprintf(s_note, sizeof(s_note), "%s\n%s", s_hw_choice ? "DEEP" : "LIGHT", s_hw_report);
    ui_note(title, s_note, ui_tx(l, TX_BACK_HINT));
}

static void enter_hw_item(int index)
{
    if (index < 0 || index > 6) return;
    badge_ble_stop();
    net_portal_stop();
    s_demo = index;
    s_mode = MODE_HW;
    s_hw_color = 0;
    s_hw_bl = 0;
    s_hw_choice = 0;
    s_hw_scan = 0;
    s_hw_report[0] = '\0';
    if (index == 0) bsp_display_backlight(100);
    if (index == 2) bsp_audio_init();
    if (index == 5) {
        badge_ble_set_carrier(s_cfg.carrier);
        badge_ble_start(&s_badge);
    }
    show_mode();
}

static void leave_hw_item(void)
{
    if (s_demo < 0) return;
    if (s_demo == 0) bsp_display_backlight(s_cfg.brightness);
    if (s_demo == 5) badge_ble_stop();
    s_demo = -1;
    s_hw_scan = 0;
    s_mode = MODE_MENU;
    show_menu();
}

static void run_light_sleep(void)
{
    if (s_mu) xSemaphoreGive(s_mu);
    bsp_lvgl_unlock();
    int64_t before = esp_timer_get_time();
    esp_err_t err = esp_sleep_enable_timer_wakeup(2ULL * 1000000ULL);
    if (err == ESP_OK) err = bsp_audio_sleep();
    if (err == ESP_OK) bsp_display_backlight(0);
    if (err == ESP_OK) err = esp_light_sleep_start();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    bsp_audio_wake();
    bsp_display_backlight(s_cfg.brightness);
    int64_t slept_ms = (esp_timer_get_time() - before) / 1000;
    if (err == ESP_OK) snprintf(s_hw_report, sizeof(s_hw_report), "light %lld ms", (long long)slept_ms);
    else snprintf(s_hw_report, sizeof(s_hw_report), "fail");
    if (!bsp_lvgl_lock(1000)) esp_restart();
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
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
        s_page = id == ACT_BADGE_CODE ? 2 : 0;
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
        s_pomo_us = esp_timer_get_time();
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
    if (id == ACT_NFC_INFO || id == ACT_NFC_QR || id == ACT_NAMECARD) {
        s_card_line = 0;
        s_mode = id == ACT_NAMECARD ? MODE_CARD : MODE_NFC;
        show_mode();
        return;
    }
    if (id == ACT_NOTIFY) {
        badge_ble_stop();
        s_row = 0;
        s_mode = MODE_NOTIFY;
        ancs_start();
        show_mode();
        return;
    }
    if (id == ACT_CAL_FEED) {
        s_row = 0;
        s_mode = MODE_FEED;
        cal_job_kick(0);
        show_mode();
        return;
    }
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
    if (s_mode == MODE_BADGE) bsp_display_backlight(s_cfg.brightness);
    if (s_mode == MODE_NOTIFY) ancs_stop();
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
    store_load_pages(&s_pages);
    setenv("TZ", "CST-8", 1);
    tzset();
    ui_font_init();
    bsp_display_backlight(s_cfg.brightness);
    const esp_timer_create_args_t args = {.callback = idle_timer_cb, .name = "idle"};
    esp_timer_create(&args, &s_idle);
    if (bsp_lvgl_lock(1000)) {
        s_depth = -1;
        push_menu(k_home, (int)(sizeof(k_home) / sizeof(k_home[0])), true);
        if (!s_idle_consumer) s_idle_consumer = lv_timer_create(idle_consume_cb, 500, NULL);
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
        if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
            leave_hw_item();
        } else if (ev == BSP_BTN_CLICK && s_demo == 0) {
            if (btn == BSP_BTN_OK) s_hw_color = (s_hw_color + 1) % 5;
            else {
                s_hw_bl = (s_hw_bl + (btn == BSP_BTN_UP ? 2 : 1)) % 3;
                static const int levels[] = {100, 50, 10};
                bsp_display_backlight(levels[s_hw_bl]);
            }
            show_mode();
        } else if (s_demo == 1) {
            const char *name = btn == BSP_BTN_UP ? "UP" : btn == BSP_BTN_DOWN ? "DOWN" : "OK";
            const char *kind = ev == BSP_BTN_LONG ? "LONG" : "CLICK";
            char line[24];
            snprintf(line, sizeof(line), "%s %s\n", name, kind);
            size_t used = strlen(s_hw_report);
            if (used + strlen(line) >= sizeof(s_hw_report)) {
                if (used > 16) {
                    memmove(s_hw_report, s_hw_report + 16, used - 15);
                    s_hw_report[used - 15] = '\0';
                } else {
                    s_hw_report[0] = '\0';
                }
            }
            strncat(s_hw_report, line, sizeof(s_hw_report) - strlen(s_hw_report) - 1);
            show_mode();
        } else if (ev == BSP_BTN_CLICK && s_demo == 2 && btn == BSP_BTN_OK) {
            xTaskCreate(beep_task, "beep", 3072, NULL, 4, NULL);
        } else if (ev == BSP_BTN_CLICK && s_demo == 4 && btn == BSP_BTN_OK && s_hw_scan != 1) {
            s_hw_scan = 1;
            s_hw_report[0] = '\0';
            xTaskCreate(hw_scan_task, "hwscan", 4096, NULL, 4, NULL);
            show_mode();
        } else if (ev == BSP_BTN_CLICK && s_demo == 6) {
            if (btn == BSP_BTN_UP || btn == BSP_BTN_DOWN) s_hw_choice = !s_hw_choice;
            if (btn == BSP_BTN_OK && s_hw_choice == 0) run_light_sleep();
            if (btn == BSP_BTN_OK && s_hw_choice == 1) {
                if (power_deep_sleep_now(true) != ESP_OK) snprintf(s_hw_report, sizeof(s_hw_report), "held");
            }
            show_mode();
        }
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
        if (btn == BSP_BTN_UP) s_page = (s_page + 2) % 3;
        else s_page = (s_page + 1) % 3;
        show_mode();
    } else if (s_mode == MODE_NOTIFY || s_mode == MODE_FEED) {
        if (btn == BSP_BTN_UP && s_row > 0) s_row--;
        if (btn == BSP_BTN_DOWN) s_row++;
        if (s_mode == MODE_FEED && btn == BSP_BTN_OK) cal_job_kick(1);
        show_mode();
    } else if (s_mode == MODE_CARD) {
        if (btn == BSP_BTN_OK) s_card_line = !s_card_line;
        show_mode();
    } else if (s_mode == MODE_MEMO) {
        char path[40];
        if (btn == BSP_BTN_UP) s_memo = s_memo > 0 ? s_memo - 1 : 0;
        if (btn == BSP_BTN_DOWN) s_memo++;
        if (btn == BSP_BTN_OK && store_memo_path(s_memo, path, sizeof(path)) == ESP_OK) voice_play(path, &s_cfg);
        show_mode();
    } else if (s_mode == MODE_POMO && btn == BSP_BTN_OK) {
        pomo_toggle(&s_pomo);
        if (s_pomo.running) s_pomo_us = esp_timer_get_time();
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
