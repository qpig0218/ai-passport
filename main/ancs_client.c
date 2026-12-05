#include "ancs_client.h"

#include "demo_radio.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "host/ble_sm.h"
#include "host/ble_hs_adv.h"
#include "host/ble_store.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"

#include <string.h>

static const char *TAG = "ancs";

/* 128-bit UUIDs are little-endian on the air. */
static const ble_uuid128_t UUID_SVC = BLE_UUID128_INIT(
    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4,
    0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79);
static const ble_uuid128_t UUID_NS = BLE_UUID128_INIT(
    0xBD, 0x1D, 0xA2, 0x99, 0xE6, 0x25, 0x58, 0x8C,
    0xD9, 0x42, 0x01, 0x63, 0x0D, 0x12, 0xBF, 0x9F);
static const ble_uuid128_t UUID_CP = BLE_UUID128_INIT(
    0xD9, 0xD9, 0xAA, 0xFD, 0xBD, 0x9B, 0x21, 0x98,
    0xA8, 0x49, 0xE1, 0x45, 0xF3, 0xD8, 0xD1, 0x69);
static const ble_uuid128_t UUID_DS = BLE_UUID128_INIT(
    0xFB, 0x7B, 0x7C, 0xCE, 0x6A, 0xB3, 0x44, 0xBE,
    0xB5, 0x4B, 0xD6, 0x24, 0xE9, 0xC6, 0xEA, 0x22);

static SemaphoreHandle_t s_mu;
static SemaphoreHandle_t s_stopped;
static TaskHandle_t s_host;
static uint8_t s_addr_type;
static uint16_t s_conn = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_svc_start;
static uint16_t s_svc_end;
static uint16_t s_ns;
static uint16_t s_cp;
static uint16_t s_ds;
static volatile ancs_phase_t s_phase = ANCS_OFF;
static bool s_outgoing;
static ancs_note_t s_notes[ANCS_SLOTS];
static int s_count;
static bool s_up;

static void copy_field(char *dst, size_t cap, const uint8_t *src, size_t len)
{
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void note_push(uint32_t uid)
{
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    memmove(&s_notes[1], &s_notes[0], sizeof(s_notes) - sizeof(s_notes[0]));
    memset(&s_notes[0], 0, sizeof(s_notes[0]));
    s_notes[0].uid = uid;
    if (s_count < ANCS_SLOTS) s_count++;
    if (s_mu) xSemaphoreGive(s_mu);
}

static void note_fill(uint32_t uid, int field, const uint8_t *src, size_t len)
{
    int i;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    for (i = 0; i < s_count; i++) {
        if (s_notes[i].uid != uid) continue;
        if (field == 0) copy_field(s_notes[i].app, sizeof(s_notes[i].app), src, len);
        else if (field == 1) copy_field(s_notes[i].title, sizeof(s_notes[i].title), src, len);
        else if (field == 3) copy_field(s_notes[i].message, sizeof(s_notes[i].message), src, len);
        break;
    }
    if (s_mu) xSemaphoreGive(s_mu);
}

static void note_drop(uint32_t uid)
{
    int i;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    for (i = 0; i < s_count; i++) {
        if (s_notes[i].uid != uid) continue;
        memmove(&s_notes[i], &s_notes[i + 1], (size_t)(s_count - i - 1) * sizeof(s_notes[0]));
        s_count--;
        memset(&s_notes[s_count], 0, sizeof(s_notes[0]));
        break;
    }
    if (s_mu) xSemaphoreGive(s_mu);
}

static void request_attrs(uint32_t uid)
{
    uint8_t cmd[12];
    if (s_cp == 0 || s_conn == BLE_HS_CONN_HANDLE_NONE) return;
    cmd[0] = 0;
    cmd[1] = (uint8_t)uid;
    cmd[2] = (uint8_t)(uid >> 8);
    cmd[3] = (uint8_t)(uid >> 16);
    cmd[4] = (uint8_t)(uid >> 24);
    cmd[5] = 0;
    cmd[6] = 1;
    cmd[7] = 32;
    cmd[8] = 0;
    cmd[9] = 3;
    cmd[10] = 40;
    cmd[11] = 0;
    ble_gattc_write_flat(s_conn, s_cp, cmd, sizeof(cmd), NULL, NULL);
}

static void parse_source(const uint8_t *buf, size_t len)
{
    uint32_t uid;
    if (len < 8) return;
    uid = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) | ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
    if (buf[0] == 2) {
        note_drop(uid);
        return;
    }
    if (buf[0] == 0) {
        note_push(uid);
        request_attrs(uid);
    }
}

static void parse_data(const uint8_t *buf, size_t len)
{
    uint32_t uid;
    size_t i;
    if (len < 5 || buf[0] != 0) return;
    uid = (uint32_t)buf[1] | ((uint32_t)buf[2] << 8) | ((uint32_t)buf[3] << 16) | ((uint32_t)buf[4] << 24);
    i = 5;
    while (i + 3 <= len) {
        uint8_t id = buf[i];
        uint16_t alen = (uint16_t)(buf[i + 1] | (buf[i + 2] << 8));
        i += 3;
        if (i + alen > len) break;
        note_fill(uid, id, buf + i, alen);
        i += alen;
    }
}

static void subscribe(uint16_t value_handle)
{
    uint8_t cccd[2] = {0x01, 0x00};
    if (value_handle == 0) return;
    ble_gattc_write_flat(s_conn, (uint16_t)(value_handle + 1), cccd, sizeof(cccd), NULL, NULL);
}

static int on_chr(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_chr *chr, void *arg)
{
    (void)conn;
    (void)arg;
    if (error->status == 0 && chr != NULL) {
        if (ble_uuid_cmp(&chr->uuid.u, &UUID_NS.u) == 0) s_ns = chr->val_handle;
        else if (ble_uuid_cmp(&chr->uuid.u, &UUID_CP.u) == 0) s_cp = chr->val_handle;
        else if (ble_uuid_cmp(&chr->uuid.u, &UUID_DS.u) == 0) s_ds = chr->val_handle;
    }
    if (error->status == BLE_HS_EDONE) {
        subscribe(s_ns);
        subscribe(s_ds);
        s_phase = ANCS_READY;
        ESP_LOGI(TAG, "ANCS ready ns=%u cp=%u ds=%u", s_ns, s_cp, s_ds);
    }
    return 0;
}

static int on_svc(uint16_t conn, const struct ble_gatt_error *error, const struct ble_gatt_svc *svc, void *arg)
{
    (void)arg;
    if (error->status == 0 && svc != NULL) {
        s_svc_start = svc->start_handle;
        s_svc_end = svc->end_handle;
    }
    if (error->status == BLE_HS_EDONE) {
        if (s_svc_start == 0) {
            s_phase = ANCS_NOT_PAIRED;
            return 0;
        }
        ble_gattc_disc_all_chrs(conn, s_svc_start, s_svc_end, on_chr, NULL);
    }
    return 0;
}

static int gap_event(struct ble_gap_event *event, void *arg);

static void start_adv(void)
{
    struct ble_hs_adv_fields fields;
    struct ble_gap_adv_params adv;
    const char *name = "AI-Passport";
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (const uint8_t *)name;
    fields.name_len = 11;
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);
    memset(&adv, 0, sizeof(adv));
    adv.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv.disc_mode = BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &adv, gap_event, NULL);
}

static void start_scan(void)
{
    struct ble_gap_disc_params disc;
    memset(&disc, 0, sizeof(disc));
    disc.passive = 0;
    disc.filter_duplicates = 0;
    s_phase = ANCS_SCANNING;
    ble_gap_adv_stop();
    ble_gap_disc(s_addr_type, 20000, &disc, gap_event, NULL);
    start_adv();
}

static bool adv_has_ancs(const uint8_t *data, uint8_t len)
{
    struct ble_hs_adv_fields fields;
    int i;
    if (ble_hs_adv_parse_fields(&fields, data, len) != 0) return false;
    for (i = 0; i < fields.num_uuids128; i++) {
        if (ble_uuid_cmp(&fields.uuids128[i].u, &UUID_SVC.u) == 0) return true;
    }
    return false;
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    struct os_mbuf *om;
    uint8_t buf[160];
    uint16_t len;
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        if (!adv_has_ancs(event->disc.data, event->disc.length_data)) break;
        ble_gap_disc_cancel();
        ble_gap_adv_stop();
        s_outgoing = true;
        ble_gap_connect(s_addr_type, &event->disc.addr, 30000, NULL, gap_event, NULL);
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        if (s_conn == BLE_HS_CONN_HANDLE_NONE && s_phase == ANCS_SCANNING) s_phase = ANCS_NOT_PAIRED;
        if (s_up && s_conn == BLE_HS_CONN_HANDLE_NONE) start_scan();
        break;
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status != 0) {
            s_phase = ANCS_NOT_PAIRED;
            if (s_up) start_scan();
            break;
        }
        s_conn = event->connect.conn_handle;
        ble_gap_disc_cancel();
        ble_gap_adv_stop();
        ble_gattc_exchange_mtu(s_conn, NULL, NULL);
        ble_gap_security_initiate(s_conn);
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        if (event->enc_change.status != 0) {
            s_phase = ANCS_NOT_PAIRED;
            s_outgoing = false;
            break;
        }
        if (!s_outgoing) {
            ble_gap_terminate(s_conn, BLE_ERR_REM_USER_CONN_TERM);
            break;
        }
        s_svc_start = 0;
        ble_gattc_disc_svc_by_uuid(s_conn, &UUID_SVC.u, on_svc, NULL);
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        om = event->notify_rx.om;
        len = OS_MBUF_PKTLEN(om);
        if (len > sizeof(buf)) len = sizeof(buf);
        if (os_mbuf_copydata(om, 0, len, buf) != 0) break;
        if (event->notify_rx.attr_handle == s_ns) parse_source(buf, len);
        else if (event->notify_rx.attr_handle == s_ds) parse_data(buf, len);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        s_phase = ANCS_NOT_PAIRED;
        if (s_up) start_scan();
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
            ble_store_util_delete_peer(&desc.peer_id_addr);
        }
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    default:
        break;
    }
    return 0;
}

static void on_sync(void)
{
    ble_hs_id_infer_auto(0, &s_addr_type);
    start_scan();
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    if (s_stopped) xSemaphoreGive(s_stopped);
    vTaskSuspend(NULL);
}

void ancs_start(void)
{
    if (s_up) return;
    if (s_mu == NULL) s_mu = xSemaphoreCreateMutex();
    s_count = 0;
    memset(s_notes, 0, sizeof(s_notes));
    s_conn = BLE_HS_CONN_HANDLE_NONE;
    s_ns = s_cp = s_ds = 0;
    s_phase = ANCS_SCANNING;
    if (demo_radio_nvs_prepare() != ESP_OK) {
        s_phase = ANCS_FAILED;
        return;
    }
    if (nimble_port_init() != ESP_OK) {
        s_phase = ANCS_FAILED;
        return;
    }
    ble_svc_gap_init();
    ble_svc_gap_device_name_set("AI-Passport");
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    s_stopped = xSemaphoreCreateBinary();
    if (xTaskCreate(host_task, "ancs_host", 4096, NULL, 5, &s_host) != pdPASS) {
        nimble_port_deinit();
        s_phase = ANCS_FAILED;
        return;
    }
    s_up = true;
}

void ancs_stop(void)
{
    if (!s_up && s_host == NULL) return;
    s_up = false;
    ble_gap_disc_cancel();
    if (s_conn != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(s_conn, BLE_ERR_REM_USER_CONN_TERM);
    if (s_host && nimble_port_stop() == 0 && s_stopped) xSemaphoreTake(s_stopped, pdMS_TO_TICKS(2000));
    if (s_host) {
        vTaskDelete(s_host);
        s_host = NULL;
    }
    nimble_port_deinit();
    if (s_stopped) {
        vSemaphoreDelete(s_stopped);
        s_stopped = NULL;
    }
    s_conn = BLE_HS_CONN_HANDLE_NONE;
    s_phase = ANCS_OFF;
}

ancs_phase_t ancs_phase(void) { return s_phase; }

int ancs_copy(int newest_index, ancs_note_t *out)
{
    int count;
    if (s_mu) xSemaphoreTake(s_mu, portMAX_DELAY);
    count = s_count;
    if (out != NULL && newest_index >= 0 && newest_index < s_count) *out = s_notes[newest_index];
    if (s_mu) xSemaphoreGive(s_mu);
    return count;
}
