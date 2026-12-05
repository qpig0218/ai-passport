#pragma once

#include <stdbool.h>
#include <string.h>

#define SECRET_SSID_CAP 33
#define SECRET_PASS_CAP 65
#define SECRET_URL_CAP 161

typedef struct {
    char wifi_ssid[SECRET_SSID_CAP];
    char wifi_pass[SECRET_PASS_CAP];
    char cal_ics_url[SECRET_URL_CAP];
} passport_secrets_t;

static inline bool secret_placeholder(const char *value)
{
    if (value == NULL || value[0] == '\0') return true;
    return strncmp(value, "PLACEHOLDER", 11) == 0;
}

bool secrets_load(passport_secrets_t *out);
bool secrets_ready(const passport_secrets_t *secrets);
