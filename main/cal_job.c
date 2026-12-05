#include "cal_job.h"

#include "net_portal.h"
#include "secrets.h"
#include "store.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cal_event_t s_events[CAL_MAX_EVENTS];
static int s_count;
static volatile int s_state;
static int64_t s_stamp;

static void cal_task(void *arg)
{
    passport_secrets_t secrets;
    FILE *file;
    char *buf;
    size_t n;
    (void)arg;
    if (!secrets_load(&secrets) || !secrets_ready(&secrets)) {
        s_state = 4;
        vTaskDelete(NULL);
        return;
    }
    if (net_fetch_ics_auth(secrets.wifi_ssid, secrets.wifi_pass, secrets.cal_ics_url) != ESP_OK) {
        s_state = 3;
        vTaskDelete(NULL);
        return;
    }
    file = fopen(store_ics_path(), "rb");
    buf = malloc(16384);
    if (file == NULL || buf == NULL) {
        if (file) fclose(file);
        free(buf);
        s_state = 3;
        vTaskDelete(NULL);
        return;
    }
    n = fread(buf, 1, 16383, file);
    fclose(file);
    buf[n] = '\0';
    s_count = ics_parse(buf, s_events, CAL_MAX_EVENTS);
    free(buf);
    s_stamp = esp_timer_get_time();
    s_state = 2;
    vTaskDelete(NULL);
}

int cal_job_state(void) { return s_state; }

int cal_job_kick(int force)
{
    if (s_state == 1) return 1;
    if (!force && s_state == 2 && esp_timer_get_time() - s_stamp < 15LL * 60 * 1000000) return 2;
    s_state = 1;
    if (xTaskCreate(cal_task, "cal", 12288, NULL, 4, NULL) != pdPASS) {
        s_state = 3;
        return 3;
    }
    return 1;
}

int cal_job_copy(cal_event_t *out, int max_events)
{
    int n = s_count;
    if (n > max_events) n = max_events;
    if (out != NULL && n > 0) memcpy(out, s_events, (size_t)n * sizeof(*out));
    return s_count;
}
