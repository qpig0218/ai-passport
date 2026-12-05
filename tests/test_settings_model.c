#include "settings_model.h"
#include "voice_memo.h"

#include <assert.h>

int main(void)
{
    assert(settings_brightness_step(80, 1) == 100);
    assert(settings_brightness_step(100, 1) == 100);
    assert(settings_brightness_step(20, -1) == 20);
    /* Equal distance keeps the earlier level, then steps once. */
    assert(settings_brightness_step(50, 1) == 60);
    assert(settings_brightness_step(SETTINGS_BRIGHTNESS_DEFAULT, 0) == 80);

    assert(settings_sleep_step(120, 1) == 300);
    assert(settings_sleep_step(300, 1) == 300);
    assert(settings_sleep_step(0, -1) == 0);
    assert(settings_sleep_step(90, -1) == 30);
    assert(settings_sleep_step(SETTINGS_SLEEP_DEFAULT_SEC, 0) == 120);

    assert(settings_language_toggle(SETTINGS_LANG_ZH_TW) == SETTINGS_LANG_EN);
    assert(settings_language_toggle(SETTINGS_LANG_EN) == SETTINGS_LANG_ZH_TW);
    assert(voice_memo_nbytes() == 64000u);
    return 0;
}
