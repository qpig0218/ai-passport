#include "launcher_nav.h"

void launcher_nav_init(launcher_nav_t *nav, int count)
{
    nav->selected = 0;
    nav->count = count > 0 ? count : 0;
    nav->in_app = false;
    if (nav->count == 0) nav->selected = 0;
}

launcher_nav_action_t launcher_nav_handle(launcher_nav_t *nav, launcher_input_t input)
{
    if (nav->in_app) {
        if (input == LAUNCHER_INPUT_BACK) {
            nav->in_app = false;
            return LAUNCHER_NAV_EXIT;
        }
        return LAUNCHER_NAV_NONE;
    }

    if (nav->count <= 0) {
        return input == LAUNCHER_INPUT_BACK ? LAUNCHER_NAV_SLEEP : LAUNCHER_NAV_NONE;
    }

    switch (input) {
    case LAUNCHER_INPUT_UP:
        nav->selected = (nav->selected + nav->count - 1) % nav->count;
        return LAUNCHER_NAV_REDRAW;
    case LAUNCHER_INPUT_DOWN:
        nav->selected = (nav->selected + 1) % nav->count;
        return LAUNCHER_NAV_REDRAW;
    case LAUNCHER_INPUT_OK:
        nav->in_app = true;
        return LAUNCHER_NAV_ENTER;
    case LAUNCHER_INPUT_BACK:
        return LAUNCHER_NAV_SLEEP;
    default:
        return LAUNCHER_NAV_NONE;
    }
}
