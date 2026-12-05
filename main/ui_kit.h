#pragma once

#include "lvgl.h"
#include "menu_model.h"

void ui_font_init(void);
void ui_close(void);
lv_obj_t *ui_stage(uint32_t bg_hex);
lv_obj_t *ui_open(const char *title, const char *hint);
void ui_menu(const char *title, const char *hint, const char rows[][72], int count, int selected);
void ui_note(const char *title, const char *body, const char *hint);
void ui_battery(lv_obj_t *parent);
lv_obj_t *ui_root(void);
const lv_font_t *ui_font(void);
const lv_font_t *ui_font_mono(void);
const lv_font_t *ui_font_display(void);
