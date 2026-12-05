#include "secrets.h"

#include "nvs.h"

#include <string.h>

static void read_str(nvs_handle_t handle, const char *key, char *out, size_t cap)
{
    size_t len = cap;
    out[0] = '\0';
    if (nvs_get_str(handle, key, out, &len) != ESP_OK) out[0] = '\0';
    out[cap - 1] = '\0';
}

bool secrets_load(passport_secrets_t *out)
{
    nvs_handle_t handle;
    if (out == NULL) return false;
    memset(out, 0, sizeof(*out));
    if (nvs_open("passport", NVS_READONLY, &handle) != ESP_OK) return false;
    read_str(handle, "wifi_ssid", out->wifi_ssid, sizeof(out->wifi_ssid));
    read_str(handle, "wifi_pass", out->wifi_pass, sizeof(out->wifi_pass));
    read_str(handle, "cal_ics_url", out->cal_ics_url, sizeof(out->cal_ics_url));
    nvs_close(handle);
    return true;
}

bool secrets_ready(const passport_secrets_t *secrets)
{
    if (secrets == NULL) return false;
    if (secret_placeholder(secrets->wifi_ssid) || secret_placeholder(secrets->wifi_pass)) return false;
    if (secret_placeholder(secrets->cal_ics_url)) return false;
    if (strncmp(secrets->cal_ics_url, "https://", 8) != 0) return false;
    return true;
}
