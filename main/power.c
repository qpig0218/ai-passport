#include "power.h"

#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "store.h"

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "power";

esp_err_t power_deep_sleep_now(bool lvgl_already_locked)
{
    int mv = bsp_button_read_mv();
    if (mv >= 0 && mv < BSP_BTN_MV_RELEASED_MIN) {
        ESP_LOGW(TAG, "button held (%d mV), refuse sleep", mv);
        return ESP_ERR_INVALID_STATE;
    }
    store_unmount();
    int level = 0;
    esp_err_t err = bsp_button_prepare_deep_sleep(&level);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "button release failed: %s", esp_err_to_name(err));
        esp_restart();
    }
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(1ULL << BSP_BTN_GPIO, ESP_GPIO_WAKEUP_GPIO_LOW);
    if (bsp_battery_sleep() != ESP_OK) ESP_LOGW(TAG, "battery sleep failed");
    if (bsp_audio_sleep() != ESP_OK) ESP_LOGW(TAG, "audio sleep failed");
    if (bsp_audio_prepare_deep_sleep() != ESP_OK) ESP_LOGW(TAG, "i2s release failed");
    if (bsp_i2c_prepare_deep_sleep() != ESP_OK) ESP_LOGW(TAG, "i2c release failed");
    bool locked_here = false;
    if (!lvgl_already_locked) {
        if (!bsp_lvgl_lock(1000)) esp_restart();
        locked_here = true;
    }
    if (bsp_display_prepare_deep_sleep() != ESP_OK) ESP_LOGW(TAG, "display sleep failed");
    (void)locked_here;
    esp_deep_sleep_start();
    esp_restart();
    return ESP_FAIL;
}
