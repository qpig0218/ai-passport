#include "launcher_nav.h"

#include <assert.h>

int main(void)
{
    launcher_nav_t nav;
    launcher_nav_init(&nav, 6);
    assert(nav.selected == 0);
    assert(!nav.in_app);

    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_UP) == LAUNCHER_NAV_REDRAW);
    assert(nav.selected == 5);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_DOWN) == LAUNCHER_NAV_REDRAW);
    assert(nav.selected == 0);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_OTHER) == LAUNCHER_NAV_NONE);

    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_OK) == LAUNCHER_NAV_ENTER);
    assert(nav.in_app);
    assert(nav.selected == 0);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_OK) == LAUNCHER_NAV_NONE);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_DOWN) == LAUNCHER_NAV_NONE);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_BACK) == LAUNCHER_NAV_EXIT);
    assert(!nav.in_app);

    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_BACK) == LAUNCHER_NAV_SLEEP);
    assert(!nav.in_app);

    launcher_nav_init(&nav, 0);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_OK) == LAUNCHER_NAV_NONE);
    assert(launcher_nav_handle(&nav, LAUNCHER_INPUT_BACK) == LAUNCHER_NAV_SLEEP);
    return 0;
}
