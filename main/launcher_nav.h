#pragma once

#include <stdbool.h>

/* Home-screen selection for the passport launcher. In-app pages keep their
 * own state; this module only tracks which home row is highlighted and
 * whether an application is currently entered. */

typedef enum {
    LAUNCHER_INPUT_UP = 0,
    LAUNCHER_INPUT_DOWN,
    LAUNCHER_INPUT_OK,
    LAUNCHER_INPUT_BACK,
    LAUNCHER_INPUT_OTHER,
} launcher_input_t;

typedef enum {
    LAUNCHER_NAV_NONE = 0,
    LAUNCHER_NAV_REDRAW,
    LAUNCHER_NAV_ENTER,
    LAUNCHER_NAV_EXIT,
    LAUNCHER_NAV_SLEEP,
} launcher_nav_action_t;

typedef struct {
    int selected;
    int count;
    bool in_app;
} launcher_nav_t;

void launcher_nav_init(launcher_nav_t *nav, int count);
launcher_nav_action_t launcher_nav_handle(launcher_nav_t *nav, launcher_input_t input);
