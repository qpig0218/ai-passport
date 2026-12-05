#include "ui_kit.h"

#include "bsp_battery.h"

#include <stdio.h>

LV_FONT_DECLARE(passport_tc_16);

static lv_font_t s_font;
static lv_obj_t *s_root;

void ui_font_init(void)
{
    s_font = passport_tc_16;
    s_font.fallback = &lv_font_montserrat_14;
}

const lv_font_t *ui_font(void)
{
    return &s_font;
}

static void style_label(lv_obj_t *label)
{
    lv_obj_set_style_text_font(label, &s_font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0x1C1A17), 0);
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
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0x10233F), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title_label = lv_label_create(s_root);
    style_label(title_label);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0xF4EFE4), 0);
    lv_label_set_text(title_label, title ? title : "");
    lv_obj_set_pos(title_label, 14, 10);
    lv_obj_set_width(title_label, 150);

    ui_battery(s_root);

    lv_obj_t *body = lv_obj_create(s_root);
    lv_obj_set_pos(body, 10, 40);
    lv_obj_set_size(body, 220, 236);
    lv_obj_set_style_bg_color(body, lv_color_hex(0xF4EFE4), 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_radius(body, 12, 0);
    lv_obj_set_style_pad_all(body, 8, 0);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hint_label = lv_label_create(s_root);
    style_label(hint_label);
    lv_obj_set_style_text_color(hint_label, lv_color_hex(0xD7E2F0), 0);
    lv_label_set_text(hint_label, hint ? hint : "");
    lv_obj_set_width(hint_label, 212);
    lv_obj_set_pos(hint_label, 14, 284);

    lv_screen_load(s_root);
    return body;
}

void ui_battery(lv_obj_t *parent)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, &s_font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xF4EFE4), 0);
    int soc = bsp_battery_soc();
    if (soc < 0) lv_label_set_text(label, "--");
    else lv_label_set_text_fmt(label, "%d%%", soc);
    lv_obj_align(label, LV_ALIGN_TOP_RIGHT, -12, 10);
}

void ui_menu(const char *title, const char *hint, const char rows[][72], int count, int selected)
{
    lv_obj_t *body = ui_open(title, hint);
    int window = 8;
    int start = 0;
    if (count > window) {
        start = selected - 3;
        if (start < 0) start = 0;
        if (start > count - window) start = count - window;
    }
    int shown = count - start;
    if (shown > window) shown = window;
    for (int i = 0; i < shown; i++) {
        int index = start + i;
        lv_obj_t *row = lv_obj_create(body);
        lv_obj_set_pos(row, 0, i * 26);
        lv_obj_set_size(row, 204, 24);
        lv_obj_set_style_radius(row, 6, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 2, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(index == selected ? 0x8C2F2F : 0xE7D7C3), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *label = lv_label_create(row);
        style_label(label);
        if (index == selected) lv_obj_set_style_text_color(label, lv_color_hex(0xF4EFE4), 0);
        lv_label_set_text(label, rows[index]);
        lv_obj_set_width(label, 196);
        lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 4, 0);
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
