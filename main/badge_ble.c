#include "badge_ble.h"

#include "carrier.h"
#include "demo_radio.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include <stdio.h>
#include <string.h>

static const char *TAG = "badge_ble";
static badge_profile_t *s_profile;
static char s_carrier[9];
static bool s_up;
static bool s_dirty;
static uint8_t s_addr_type;
static SemaphoreHandle_t s_stopped;
static TaskHandle_t s_host;
static bool s_host_done;

static const ble_uuid16_t s_svc = BLE_UUID16_INIT(0xFFF0);
static const ble_uuid16_t s_chr[] = {
    BLE_UUID16_INIT(0xFFF1), BLE_UUID16_INIT(0xFFF2), BLE_UUID16_INIT(0xFFF3),
    BLE_UUID16_INIT(0xFFF4), BLE_UUID16_INIT(0xFFF5), BLE_UUID16_INIT(0xFFF6),
};
static const int s_field[] = {
    BADGE_FIELD_NAME, BADGE_FIELD_NAME_LATIN, BADGE_FIELD_TITLE,
    BADGE_FIELD_ORG, BADGE_FIELD_STATUS, -1,
};

static int gatt_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn;
    (void)attr;
    int index = (int)(uintptr_t)arg;
    if (!s_profile || index < 0 || index >= 6) return BLE_ATT_ERR_UNLIKELY;
    int field = s_field[index];
    const char *text = field < 0 ? s_carrier : s_profile->field[field];
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        int rc = os_mbuf_append(ctxt->om, text, strlen(text));
        return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        char tmp[BADGE_FIELD_CAP];
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len >= sizeof(tmp)) len = sizeof(tmp) - 1;
        if (ble_hs_mbuf_to_flat(ctxt->om, tmp, len, NULL) != 0) return BLE_ATT_ERR_UNLIKELY;
        tmp[len] = '\0';
        if (field < 0) {
            if (tmp[0] != '\0' && !carrier_valid(tmp)) return BLE_ATT_ERR_UNLIKELY;
            size_t copy = strlen(tmp);
            if (copy >= sizeof(s_carrier)) copy = sizeof(s_carrier) - 1;
            memcpy(s_carrier, tmp, copy);
            s_carrier[copy] = '\0';
        } else if (!badge_profile_set(s_profile, field, tmp, strlen(tmp))) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        s_dirty = true;
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static struct ble_gatt_chr_def s_defs[7];
static const struct ble_gatt_svc_def s_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &s_svc.u,
        .characteristics = s_defs,
    },
    {0},
};

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    if (event->type == BLE_GAP_EVENT_CONNECT && event->connect.status != 0) {
        ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &(struct ble_gap_adv_params){
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        }, gap_event, NULL);
    } else if (event->type == BLE_GAP_EVENT_DISCONNECT) {
        ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &(struct ble_gap_adv_params){
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        }, gap_event, NULL);
    }
    return 0;
}

static void start_adv(void)
{
    struct ble_hs_adv_fields fields = {0};
    const char *name = "AI-Passport";
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (const uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);
    struct ble_gap_adv_params params = {0};
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_addr_type);
    start_adv();
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    if (s_stopped) xSemaphoreGive(s_stopped);
    for (;;) vTaskSuspend(NULL);
}

void badge_ble_set_carrier(const char *text)
{
    const char *src = text ? text : "";
    size_t copy = strlen(src);
    if (copy >= sizeof(s_carrier)) copy = sizeof(s_carrier) - 1;
    memcpy(s_carrier, src, copy);
    s_carrier[copy] = '\0';
}

const char *badge_ble_carrier(void) { return s_carrier; }

esp_err_t badge_ble_start(badge_profile_t *profile)
{
    if (s_up) return ESP_OK;
    s_profile = profile;
    s_dirty = false;
    for (int i = 0; i < 6; i++) {
        memset(&s_defs[i], 0, sizeof(s_defs[i]));
        s_defs[i].uuid = &s_chr[i].u;
        s_defs[i].access_cb = gatt_access;
        s_defs[i].arg = (void *)(uintptr_t)i;
        s_defs[i].flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE;
    }
    memset(&s_defs[6], 0, sizeof(s_defs[6]));
    esp_err_t err = demo_radio_nvs_prepare();
    if (err != ESP_OK) return err;
    err = nimble_port_init();
    if (err != ESP_OK) return err;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set("AI-Passport");
    ble_gatts_count_cfg(s_svcs);
    ble_gatts_add_svcs(s_svcs);
    ble_hs_cfg.sync_cb = on_sync;
    s_stopped = xSemaphoreCreateBinary();
    if (xTaskCreate(host_task, "nimble_host", 4096, NULL, 5, &s_host) != pdPASS) {
        badge_ble_stop();
        return ESP_ERR_NO_MEM;
    }
    s_up = true;
    ESP_LOGI(TAG, "badge GATT 0xFFF1-0xFFF6");
    return ESP_OK;
}

void badge_ble_stop(void)
{
    if (!s_up && !s_host) return;
    ble_gap_adv_stop();
    if (s_host && nimble_port_stop() == 0 && s_stopped) {
        xSemaphoreTake(s_stopped, pdMS_TO_TICKS(2000));
        s_host_done = true;
    }
    if (s_host) {
        vTaskDelete(s_host);
        s_host = NULL;
    }
    nimble_port_deinit();
    if (s_stopped) {
        vSemaphoreDelete(s_stopped);
        s_stopped = NULL;
    }
    s_up = false;
    s_host_done = false;
}

bool badge_ble_up(void) { return s_up; }

bool badge_ble_take_dirty(void)
{
    bool dirty = s_dirty;
    s_dirty = false;
    return dirty;
}
