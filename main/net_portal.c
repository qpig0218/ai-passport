#include "net_portal.h"

#include "badge_img.h"
#include "demo_radio.h"
#include "portal_page.h"
#include "store.h"

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "net";
static portal_bind_t s_bind;
static httpd_handle_t s_http;
static bool s_wifi;
static bool s_up;
static esp_netif_t *s_netif;
static SemaphoreHandle_t s_radio_mu;

static void radio_lock(void)
{
    if (!s_radio_mu) s_radio_mu = xSemaphoreCreateMutex();
    if (s_radio_mu) xSemaphoreTake(s_radio_mu, portMAX_DELAY);
}

static void radio_unlock(void)
{
    if (s_radio_mu) xSemaphoreGive(s_radio_mu);
}

void net_bind(portal_bind_t bind) { s_bind = bind; }
bool net_portal_up(void) { return s_up; }

static void url_decode(char *text)
{
    char *out = text;
    for (char *in = text; *in; in++) {
        if (*in == '+') {
            *out++ = ' ';
        } else if (*in == '%' && in[1] && in[2]) {
            char hex[3] = {in[1], in[2], 0};
            *out++ = (char)strtol(hex, NULL, 16);
            in += 2;
        } else {
            *out++ = *in;
        }
    }
    *out = '\0';
}

static void field_copy(const char *body, const char *key, char *out, size_t cap)
{
    out[0] = '\0';
    size_t klen = strlen(key);
    const char *p = body;
    while (p && *p) {
        if ((p == body || p[-1] == '&') && strncmp(p, key, klen) == 0 && p[klen] == '=') {
            p += klen + 1;
            size_t n = 0;
            while (p[n] && p[n] != '&' && n + 1 < cap) {
                out[n] = p[n];
                n++;
            }
            out[n] = '\0';
            url_decode(out);
            return;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
}

static esp_err_t read_body(httpd_req_t *req, char **out, size_t limit)
{
    if (req->content_len <= 0 || (size_t)req->content_len > limit) return ESP_ERR_INVALID_SIZE;
    char *buf = calloc(1, (size_t)req->content_len + 1);
    if (!buf) return ESP_ERR_NO_MEM;
    size_t got = 0;
    while (got < (size_t)req->content_len) {
        int n = httpd_req_recv(req, buf + got, (size_t)req->content_len - got);
        if (n <= 0) {
            free(buf);
            return ESP_FAIL;
        }
        got += (size_t)n;
    }
    *out = buf;
    return ESP_OK;
}

static void persist(void)
{
    if (s_bind.cfg) store_save_cfg(s_bind.cfg);
    if (s_bind.badge) store_save_badge(s_bind.badge);
}

static esp_err_t send_html(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, portal_html, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handle_root(httpd_req_t *req)
{
    if (!s_bind.cfg || !s_bind.badge) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no bind");
    if (req->method == HTTP_GET) return send_html(req);
    char *body = NULL;
    esp_err_t err = read_body(req, &body, 4096);
    if (err != ESP_OK) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "body");
    badge_profile_t *badge = s_bind.badge;
    char tmp[96];
    field_copy(body, "name", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_NAME, tmp, strlen(tmp));
    field_copy(body, "latin", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_NAME_LATIN, tmp, strlen(tmp));
    field_copy(body, "title", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_TITLE, tmp, strlen(tmp));
    field_copy(body, "org", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_ORG, tmp, strlen(tmp));
    field_copy(body, "cred", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_CREDENTIALS, tmp, strlen(tmp));
    field_copy(body, "status", tmp, sizeof(tmp));
    if (tmp[0]) badge_profile_set(badge, BADGE_FIELD_STATUS, tmp, strlen(tmp));
    field_copy(body, "carrier", tmp, sizeof(tmp));
    cfg_set_text(s_bind.cfg, CFG_TEXT_CARRIER, tmp, strlen(tmp));
    field_copy(body, "ssid", tmp, sizeof(tmp));
    if (tmp[0]) cfg_set_text(s_bind.cfg, CFG_TEXT_SSID, tmp, strlen(tmp));
    field_copy(body, "pass", tmp, sizeof(tmp));
    if (tmp[0]) cfg_set_text(s_bind.cfg, CFG_TEXT_PASS, tmp, strlen(tmp));
    field_copy(body, "ics", tmp, sizeof(tmp));
    cfg_set_text(s_bind.cfg, CFG_TEXT_ICS, tmp, strlen(tmp));
    field_copy(body, "vin", tmp, sizeof(tmp));
    if (tmp[0]) cfg_set_text(s_bind.cfg, CFG_TEXT_VIN, tmp, strlen(tmp));
    field_copy(body, "event_title", tmp, sizeof(tmp));
    char date[16], clock[8];
    field_copy(body, "event_date", date, sizeof(date));
    field_copy(body, "event_time", clock, sizeof(clock));
    if (tmp[0] && strlen(date) == 10) {
        FILE *file = fopen(store_local_ics_path(), "a");
        if (file) {
            int hour = 0, minute = 0;
            if (strlen(clock) >= 5) {
                hour = (clock[0] - '0') * 10 + (clock[1] - '0');
                minute = (clock[3] - '0') * 10 + (clock[4] - '0');
            }
            fprintf(file, "BEGIN:VEVENT\nSUMMARY:%s\nDTSTART:%c%c%c%c%c%c%c%cT%02d%02d00\nEND:VEVENT\n",
                    tmp, date[0], date[1], date[2], date[3], date[5], date[6], date[8], date[9], hour, minute);
            fclose(file);
        }
    }
    free(body);
    if (s_bind.pages) {
        static const char *keys[] = {"p1b", "p1n", "p1o", "p1r", "p2b", "p2n", "p2o", "p2r"};
        for (int i = 0; i < 8; i++) {
            tmp[0] = '\0';
            field_copy(body, keys[i], tmp, sizeof(tmp));
            badge_pages_set(s_bind.pages, i / 4, i % 4, tmp, strlen(tmp));
        }
        store_save_pages(s_bind.pages);
    }
    persist();
    return send_html(req);
}

static esp_err_t write_image(httpd_req_t *req, const char *path, int expect_w, int expect_h)
{
    size_t limit = (size_t)(8 + expect_w * expect_h * 2);
    if (req->content_len != (int)limit) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    char *body = NULL;
    esp_err_t err = read_body(req, &body, limit);
    if (err != ESP_OK || !body) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    uint16_t w = (uint8_t)body[4] | ((uint16_t)(uint8_t)body[5] << 8);
    uint16_t h = (uint8_t)body[6] | ((uint16_t)(uint8_t)body[7] << 8);
    int ok = memcmp(body, "PPIM", 4) == 0 && w == expect_w && h == expect_h;
    if (ok) {
        FILE *file = fopen(path, "wb");
        if (file) {
            fwrite(body, 1, limit, file);
            fclose(file);
        } else {
            ok = 0;
        }
    }
    free(body);
    if (!ok) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "format");
    httpd_resp_sendstr(req, "ok");
    return ESP_OK;
}

static esp_err_t write_image_bounds(httpd_req_t *req, const char *path, int max_w, int max_h)
{
    if (req->content_len < 8 || req->content_len > 8 + max_w * max_h * 2) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    }
    char *body = NULL;
    esp_err_t err = read_body(req, &body, (size_t)req->content_len);
    if (err != ESP_OK || !body) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    uint16_t w = (uint8_t)body[4] | ((uint16_t)(uint8_t)body[5] << 8);
    uint16_t h = (uint8_t)body[6] | ((uint16_t)(uint8_t)body[7] << 8);
    int ok = memcmp(body, "PPIM", 4) == 0 && w >= 16 && h >= 16 && w <= max_w && h <= max_h &&
             req->content_len == 8 + (int)w * (int)h * 2;
    if (ok) {
        FILE *file = fopen(path, "wb");
        if (file) {
            fwrite(body, 1, (size_t)req->content_len, file);
            fclose(file);
        } else {
            ok = 0;
        }
    }
    free(body);
    if (!ok) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "format");
    httpd_resp_sendstr(req, "ok");
    return ESP_OK;
}

static esp_err_t read_exact(httpd_req_t *req, uint8_t *dst, size_t len)
{
    size_t got = 0;
    while (got < len) {
        int n = httpd_req_recv(req, (char *)dst + got, len - got);
        if (n <= 0) return ESP_FAIL;
        got += (size_t)n;
    }
    return ESP_OK;
}

static esp_err_t handle_badgeimg(httpd_req_t *req)
{
    int slot = 0;
    char query[24];
    uint8_t hdr[BADGE_IMG_HDR];
    uint8_t buf[1024];
    size_t left;
    if (httpd_req_get_url_query_len(req) > 0 &&
        httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char value[8];
        if (httpd_query_key_value(query, "i", value, sizeof(value)) == ESP_OK) slot = atoi(value);
    }
    if (req->content_len != BADGE_IMG_BYTES) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    if (read_exact(req, hdr, sizeof(hdr)) != ESP_OK || badge_img_begin(slot, hdr) != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "image");
    }
    left = BADGE_IMG_PIXELS;
    while (left > 0) {
        size_t chunk = left > sizeof(buf) ? sizeof(buf) : left;
        if (read_exact(req, buf, chunk) != ESP_OK || badge_img_write(buf, chunk) != ESP_OK) {
            return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "write");
        }
        left -= chunk;
    }
    if (badge_img_commit() != ESP_OK) return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "write");
    httpd_resp_sendstr(req, "ok");
    return ESP_OK;
}

static esp_err_t handle_avatar(httpd_req_t *req)
{
    return write_image_bounds(req, store_avatar_path(), 160, 220);
}

static esp_err_t handle_photo(httpd_req_t *req)
{
    char query[16];
    int index = 0;
    if (httpd_req_get_url_query_len(req) > 0 &&
        httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
        char value[8];
        if (httpd_query_key_value(query, "i", value, sizeof(value)) == ESP_OK) index = atoi(value);
    }
    if (index < 0 || index > 5) index = 0;
    return write_image(req, store_photo_path(index), 120, 160);
}

static void wifi_stop(void)
{
    if (s_http) {
        httpd_stop(s_http);
        s_http = NULL;
    }
    if (s_wifi) {
        esp_wifi_stop();
        esp_wifi_deinit();
        s_wifi = false;
    }
    if (s_netif) {
        esp_netif_destroy(s_netif);
        s_netif = NULL;
    }
    s_up = false;
}

static esp_err_t wifi_prepare(void)
{
    esp_err_t err = demo_radio_nvs_prepare();
    if (err != ESP_OK) return err;
    err = demo_radio_network_prepare();
    if (err != ESP_OK) return err;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&config);
    if (err != ESP_OK) return err;
    s_wifi = true;
    return ESP_OK;
}

static esp_err_t portal_start_unlocked(void)
{
    if (s_up) return ESP_OK;
    wifi_stop();
    esp_err_t err = wifi_prepare();
    if (err != ESP_OK) return err;
    s_netif = esp_netif_create_default_wifi_ap();
    wifi_config_t ap = {0};
    memcpy(ap.ap.ssid, "Passport", 8);
    ap.ap.ssid_len = 8;
    ap.ap.authmode = WIFI_AUTH_OPEN;
    ap.ap.max_connection = 2;
    ap.ap.channel = 1;
    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_AP, &ap);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err != ESP_OK) {
        wifi_stop();
        return err;
    }
    httpd_config_t http = HTTPD_DEFAULT_CONFIG();
    http.stack_size = 6144;
    http.max_uri_handlers = 8;
    http.lru_purge_enable = true;
    if (httpd_start(&s_http, &http) != ESP_OK) {
        wifi_stop();
        return ESP_FAIL;
    }
    httpd_uri_t root = {.uri = "/", .method = HTTP_GET, .handler = handle_root};
    httpd_uri_t post = {.uri = "/", .method = HTTP_POST, .handler = handle_root};
    httpd_uri_t avatar = {.uri = "/avatar", .method = HTTP_POST, .handler = handle_avatar};
    httpd_uri_t photo = {.uri = "/photo", .method = HTTP_POST, .handler = handle_photo};
    httpd_register_uri_handler(s_http, &root);
    httpd_register_uri_handler(s_http, &post);
    httpd_register_uri_handler(s_http, &avatar);
    httpd_register_uri_handler(s_http, &photo);
    httpd_uri_t badgeimg = {.uri = "/badgeimg", .method = HTTP_POST, .handler = handle_badgeimg};
    httpd_register_uri_handler(s_http, &badgeimg);
    s_up = true;
    ESP_LOGI(TAG, "hotspot Passport at 192.168.4.1");
    return ESP_OK;
}

static void portal_stop_unlocked(void)
{
    wifi_stop();
}

esp_err_t net_portal_start(void)
{
    radio_lock();
    esp_err_t err = portal_start_unlocked();
    radio_unlock();
    return err;
}

void net_portal_stop(void)
{
    radio_lock();
    portal_stop_unlocked();
    radio_unlock();
}

esp_err_t net_scan_report(char *out, size_t cap)
{
    if (!out || cap < 8) return ESP_ERR_INVALID_ARG;
    radio_lock();
    portal_stop_unlocked();
    esp_err_t err = wifi_prepare();
    esp_netif_t *sta = NULL;
    out[0] = '\0';
    if (err == ESP_OK) {
        sta = esp_netif_create_default_wifi_sta();
        err = esp_wifi_set_mode(WIFI_MODE_STA);
        if (err == ESP_OK) err = esp_wifi_start();
        if (err == ESP_OK) err = esp_wifi_scan_start(NULL, true);
    }
    if (err == ESP_OK) {
        uint16_t count = 4;
        wifi_ap_record_t records[4] = {0};
        err = esp_wifi_scan_get_ap_records(&count, records);
        size_t used = 0;
        if (err == ESP_OK) {
            for (uint16_t i = 0; i < count && used + 24 < cap; i++) {
                int written = snprintf(out + used, cap - used, "%d %.16s\n", records[i].rssi,
                                       (const char *)records[i].ssid);
                if (written < 0) break;
                used += (size_t)written;
            }
            if (count == 0) snprintf(out, cap, "0");
        }
    }
    if (err != ESP_OK && out[0] == '\0') snprintf(out, cap, "fail");
    if (sta) esp_netif_destroy_default_wifi(sta);
    portal_stop_unlocked();
    radio_unlock();
    return err;
}

static bool sta_wait(void)
{
    for (int i = 0; i < 80; i++) {
        wifi_ap_record_t info;
        if (esp_wifi_sta_get_ap_info(&info) == ESP_OK) return true;
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    return false;
}

static esp_err_t sta_start_cred(const char *ssid, const char *pass)
{
    if (ssid == NULL || ssid[0] == '\0') return ESP_ERR_INVALID_STATE;
    wifi_stop();
    esp_err_t err = wifi_prepare();
    if (err != ESP_OK) return err;
    s_netif = esp_netif_create_default_wifi_sta();
    wifi_config_t sta = {0};
    strncpy((char *)sta.sta.ssid, ssid, sizeof(sta.sta.ssid) - 1);
    if (pass != NULL) strncpy((char *)sta.sta.password, pass, sizeof(sta.sta.password) - 1);
    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_STA, &sta);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err == ESP_OK) err = esp_wifi_connect();
    if (err != ESP_OK || !sta_wait()) {
        wifi_stop();
        return ESP_FAIL;
    }
    return ESP_OK;
}

static esp_err_t sta_start(const passport_cfg_t *cfg)
{
    return sta_start_cred(cfg->sta_ssid, cfg->sta_pass);
}

static esp_err_t sync_unlocked(const passport_cfg_t *cfg)
{
    esp_err_t err = sta_start(cfg);
    if (err != ESP_OK) return err;
    setenv("TZ", "CST-8", 1);
    tzset();
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();
    bool ok = false;
    for (int i = 0; i < 40; i++) {
        time_t now = 0;
        time(&now);
        if (now > 1700000000) {
            ok = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    esp_sntp_stop();
    wifi_stop();
    return ok ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t net_sync_clock(const passport_cfg_t *cfg)
{
    radio_lock();
    esp_err_t err = sync_unlocked(cfg);
    radio_unlock();
    return err;
}

static esp_err_t fetch_unlocked(const passport_cfg_t *cfg)
{
    if (cfg->ics_url[0] == '\0') return ESP_ERR_INVALID_STATE;
    esp_err_t err = sta_start(cfg);
    if (err != ESP_OK) return err;
    esp_http_client_config_t config = {
        .url = cfg->ics_url,
        .timeout_ms = 8000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    err = client ? esp_http_client_open(client, 0) : ESP_FAIL;
    FILE *file = NULL;
    if (err == ESP_OK) file = fopen(store_ics_path(), "wb");
    if (!file) err = ESP_FAIL;
    char buf[512];
    while (err == ESP_OK) {
        int n = esp_http_client_read(client, buf, sizeof(buf));
        if (n < 0) err = ESP_FAIL;
        else if (n == 0) break;
        else fwrite(buf, 1, (size_t)n, file);
    }
    if (file) fclose(file);
    if (client) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
    }
    wifi_stop();
    return err;
}

esp_err_t net_fetch_ics(const passport_cfg_t *cfg)
{
    radio_lock();
    esp_err_t err = fetch_unlocked(cfg);
    radio_unlock();
    return err;
}

static esp_err_t fetch_auth_unlocked(const char *ssid, const char *pass, const char *url)
{
    if (url == NULL || url[0] == '\0') return ESP_ERR_INVALID_STATE;
    esp_err_t err = sta_start_cred(ssid, pass);
    if (err != ESP_OK) return err;
    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = 12000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    err = client ? esp_http_client_open(client, 0) : ESP_FAIL;
    FILE *file = NULL;
    if (err == ESP_OK) file = fopen(store_ics_path(), "wb");
    if (!file) err = ESP_FAIL;
    char buf[512];
    while (err == ESP_OK) {
        int n = esp_http_client_read(client, buf, sizeof(buf));
        if (n < 0) err = ESP_FAIL;
        else if (n == 0) break;
        else fwrite(buf, 1, (size_t)n, file);
    }
    if (file) fclose(file);
    if (client) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
    }
    wifi_stop();
    return err;
}

esp_err_t net_fetch_ics_auth(const char *ssid, const char *pass, const char *url)
{
    radio_lock();
    esp_err_t err = fetch_auth_unlocked(ssid, pass, url);
    radio_unlock();
    return err;
}
