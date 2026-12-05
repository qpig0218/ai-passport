#include "ui_kit.h"

#include "bsp_battery.h"

#include <stdio.h>

LV_FONT_DECLARE(passport_cjk_22);
LV_FONT_DECLARE(passport_mono_16);
LV_FONT_DECLARE(passport_display_44);

static lv_font_t s_font;
static lv_font_t s_mono;
static lv_font_t s_display;
static lv_obj_t *s_root;

void ui_font_init(void)
{
    s_font = passport_cjk_22;
    s_mono = passport_mono_16;
    s_display = passport_display_44;
    s_display.fallback = &s_font;
    s_mono.fallback = &s_font;
    s_font.fallback = &lv_font_montserrat_14;
}

const lv_font_t *ui_font(void)
{
    return &s_font;
}

const lv_font_t *ui_font_mono(void)
{
    return &s_mono;
}

const lv_font_t *ui_font_display(void)
{
    return &s_display;
}

static void style_label(lv_obj_t *label)
{
    lv_obj_set_style_text_font(label, &s_font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF4EFE6), 0);
}

lv_obj_t *ui_stage(uint32_t bg_hex)
{
    ui_close();
    s_root = lv_obj_create(NULL);
    lv_obj_set_size(s_root, 240, 320);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(bg_hex), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(s_root);
    return s_root;
}

void ui_close(void)
{
    if (s_root) {
        lv_obj_delete(s_root);
        s_root = NULL;
    }
}

lv_obj_t *ui_root(void)
{
    return s_root;
}

lv_obj_t *ui_open(const char *title, const char *hint)
{
    ui_close();
    s_root = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0x101216), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title_label = lv_label_create(s_root);
    style_label(title_label);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF4EFE4), 0);
    lv_label_set_text(title_label, title ? title : "");
    lv_obj_set_pos(title_label, 12, 6);
    lv_obj_set_width(title_label, 140);

    ui_battery(s_root);

    lv_obj_t *body = lv_obj_create(s_root);
    lv_obj_set_pos(body, 8, 36);
    lv_obj_set_size(body, 224, 248);
    lv_obj_set_style_bg_color(body, lv_color_hex(0x1A1D22), 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_radius(body, 12, 0);
    lv_obj_set_style_pad_all(body, 8, 0);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hint_label = lv_label_create(s_root);
    style_label(hint_label);
    lv_obj_set_style_text_color(hint_label, lv_color_hex(0xC8C2B6), 0);
    lv_label_set_text(hint_label, hint ? hint : "");
    lv_obj_set_width(hint_label, 216);
    lv_obj_set_pos(hint_label, 12, 288);

    lv_screen_load(s_root);
    return body;
}

void ui_battery(lv_obj_t *parent)
{
    int soc = bsp_battery_soc();
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, &s_mono, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF4EFE6), 0);
    if (soc < 0) lv_label_set_text(label, "--");
    else lv_label_set_text_fmt(label, "%d%%", soc);
    lv_obj_align(label, LV_ALIGN_TOP_RIGHT, -36, 8);

    lv_obj_t *shell = lv_obj_create(parent);
    lv_obj_set_size(shell, 18, 10);
    lv_obj_align(shell, LV_ALIGN_TOP_RIGHT, -12, 12);
    lv_obj_set_style_bg_opa(shell, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(shell, lv_color_hex(0xF4EFE6), 0);
    lv_obj_set_style_border_width(shell, 1, 0);
    lv_obj_set_style_radius(shell, 1, 0);
    lv_obj_set_style_pad_all(shell, 1, 0);
    lv_obj_remove_flag(shell, LV_OBJ_FLAG_SCROLLABLE);
    if (soc >= 0) {
        int width = soc * 14 / 100;
        if (width < 1) width = 1;
        lv_obj_t *fill = lv_obj_create(shell);
        lv_obj_set_size(fill, width, 6);
        lv_obj_align(fill, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_bg_color(fill, lv_color_hex(soc < 20 ? 0xE25B4A : 0xF4EFE6), 0);
        lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(fill, 0, 0);
        lv_obj_set_style_radius(fill, 0, 0);
        lv_obj_set_style_pad_all(fill, 0, 0);
        lv_obj_remove_flag(fill, LV_OBJ_FLAG_SCROLLABLE);
    }
}

void ui_menu(const char *title, const char *hint, const char rows[][72], int count, int selected)
{
    lv_obj_t *body = ui_open(title, hint);
    int window = 6;
    int start = 0;
    if (count > window) {
        start = selected - 2;
        if (start < 0) start = 0;
        if (start > count - window) start = count - window;
    }
    int shown = count - start;
    if (shown > window) shown = window;
    for (int i = 0; i < shown; i++) {
        int index = start + i;
        bool on = index == selected;
        lv_obj_t *row = lv_obj_create(body);
        lv_obj_set_pos(row, 0, i * 38);
        lv_obj_set_size(row, 208, 36);
        lv_obj_set_style_radius(row, 4, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 2, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(on ? 0xE6B15A : 0x2A3038), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *label = lv_label_create(row);
        style_label(label);
        if (on) lv_obj_set_style_text_color(label, lv_color_hex(0x1A140C), 0);
        lv_label_set_text(label, rows[index]);
        lv_obj_set_width(label, 196);
        lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 6, 0);
    }
}

void ui_note(const char *title, const char *body_text, const char *hint)
{
    lv_obj_t *body = ui_open(title, hint);
    lv_obj_t *label = lv_label_create(body);
    style_label(label);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(label, 200);
    lv_label_set_text(label, body_text ? body_text : "");
}
