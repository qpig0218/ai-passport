#pragma once

#include <stdbool.h>
#include <stddef.h>

#define MENU_MAX_ITEMS 24

typedef enum {
    MENU_KIND_ACTION = 0,
    MENU_KIND_TOGGLE,
    MENU_KIND_NUMBER,
    MENU_KIND_ENUM,
    MENU_KIND_TEXT,
} menu_kind_t;

typedef enum {
    MENU_IN_UP = 0,
    MENU_IN_DOWN,
    MENU_IN_OK,
    MENU_IN_BACK,
} menu_input_t;

typedef enum {
    MENU_EV_NONE = 0,
    MENU_EV_REDRAW,
    MENU_EV_ACTIVATE,
    MENU_EV_CHANGED,
    MENU_EV_BACK,
} menu_event_kind_t;

typedef struct {
    int id;
    unsigned char kind;
    unsigned char visible;
    short min_value;
    short max_value;
    short step;
} menu_item_t;

typedef struct {
    menu_item_t items[MENU_MAX_ITEMS];
    int count;
    int cursor;
    int editing;
    int draft;
} menu_state_t;

typedef struct {
    menu_event_kind_t kind;
    int id;
    int value;
} menu_event_t;

bool menu_load(menu_state_t *state, const menu_item_t *items, int count);
int menu_visible_count(const menu_state_t *state);
int menu_visible_pos(const menu_state_t *state);
int menu_nth_visible(const menu_state_t *state, int nth);
menu_event_t menu_handle(menu_state_t *state, menu_input_t input, int current_value);
