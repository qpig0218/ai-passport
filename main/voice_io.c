#include "voice_io.h"

#include "bsp_audio.h"
#include "pitch.h"
#include "store.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "voice";
static volatile voice_state_t s_state;
static volatile bool s_stop;
static TaskHandle_t s_task;
static int s_seconds;
static int s_volume;
static int s_pitch;
static char s_path[32];

typedef struct __attribute__((packed)) {
    char magic[4];
    uint32_t rate;
    uint16_t step_q8;
    uint32_t frames;
} memo_hdr_t;

voice_state_t voice_state(void) { return s_state; }

static void wait_task(void)
{
    for (int i = 0; i < 50 && s_task; i++) vTaskDelay(pdMS_TO_TICKS(100));
}

void voice_request_stop(void) { s_stop = true; }

void voice_stop(void)
{
    s_stop = true;
    wait_task();
    s_state = VOICE_IDLE;
}

static int next_slot(char *path, size_t cap)
{
    char names[MEMO_SLOTS][16];
    int count = store_memo_list(names, MEMO_SLOTS);
    if (count >= MEMO_SLOTS) {
        char old[40];
        snprintf(old, sizeof(old), "/store/%s", names[0]);
        remove(old);
    }
    for (int i = 0; i < MEMO_SLOTS; i++) {
        snprintf(path, cap, "/store/M%d.PCM", i);
        FILE *file = fopen(path, "rb");
        if (!file) return i;
        fclose(file);
    }
    snprintf(path, cap, "/store/M0.PCM");
    return 0;
}

static void record_task(void *arg)
{
    (void)arg;
    if (bsp_audio_init() != ESP_OK || bsp_audio_set_format(16000, 16, 1) != ESP_OK) {
        s_state = VOICE_FAILED;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    bsp_audio_set_volume((uint8_t)s_volume);
    FILE *file = fopen(s_path, "wb+");
    if (!file) {
        s_state = VOICE_FAILED;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    memo_hdr_t hdr = {.magic = {'P', 'C', 'M', '1'}, .rate = 16000, .step_q8 = pitch_step_q8(s_pitch), .frames = 0};
    fwrite(&hdr, 1, sizeof(hdr), file);
    int16_t chunk[512];
    uint32_t frames = 0;
    uint32_t target = (uint32_t)s_seconds * 16000u;
    s_state = VOICE_RECORDING;
    while (frames < target && !s_stop) {
        size_t want = target - frames;
        if (want > 512) want = 512;
        if (bsp_audio_read(chunk, want * sizeof(int16_t)) != ESP_OK) break;
        if (fwrite(chunk, sizeof(int16_t), want, file) != want) break;
        frames += (uint32_t)want;
    }
    hdr.frames = frames;
    fseek(file, 0, SEEK_SET);
    fwrite(&hdr, 1, sizeof(hdr), file);
    fclose(file);
    s_state = frames ? VOICE_IDLE : VOICE_FAILED;
    s_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t voice_record_start(const passport_cfg_t *cfg)
{
    if (s_task) return ESP_ERR_INVALID_STATE;
    s_stop = false;
    s_seconds = cfg->memo_seconds > 0 ? cfg->memo_seconds : 2;
    s_volume = cfg->memo_volume;
    s_pitch = cfg->memo_save_pitch ? cfg->memo_pitch : 0;
    next_slot(s_path, sizeof(s_path));
    if (xTaskCreate(record_task, "memo_rec", 4096, NULL, 5, &s_task) != pdPASS) {
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static void play_task(void *arg)
{
    (void)arg;
    FILE *file = fopen(s_path, "rb");
    memo_hdr_t hdr;
    if (!file || fread(&hdr, 1, sizeof(hdr), file) != sizeof(hdr) || memcmp(hdr.magic, "PCM1", 4) != 0) {
        if (file) fclose(file);
        s_state = VOICE_FAILED;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    if (bsp_audio_init() != ESP_OK || bsp_audio_set_format(hdr.rate ? hdr.rate : 16000, 16, 1) != ESP_OK) {
        fclose(file);
        s_state = VOICE_FAILED;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    bsp_audio_set_volume((uint8_t)s_volume);
    uint16_t step = hdr.step_q8 ? hdr.step_q8 : 256;
    if (step == 256) step = pitch_step_q8(s_pitch);
    int16_t chunk[512];
    s_state = VOICE_PLAYING;
    while (!s_stop) {
        size_t got = fread(chunk, sizeof(int16_t), 512, file);
        if (got == 0) break;
        size_t out_n = pitch_output_frames(step, got);
        int16_t *out = malloc(out_n * sizeof(int16_t));
        if (!out) break;
        for (size_t i = 0; i < out_n; i++) {
            size_t src = pitch_source_index(step, i);
            out[i] = src < got ? chunk[src] : 0;
        }
        bsp_audio_write(out, out_n * sizeof(int16_t));
        free(out);
    }
    fclose(file);
    s_state = VOICE_IDLE;
    s_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t voice_play(const char *path, const passport_cfg_t *cfg)
{
    if (s_task) return ESP_ERR_INVALID_STATE;
    s_stop = false;
    s_volume = cfg->memo_volume;
    s_pitch = cfg->memo_pitch;
    snprintf(s_path, sizeof(s_path), "%s", path);
    if (xTaskCreate(play_task, "memo_play", 4096, NULL, 5, &s_task) != pdPASS) {
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t voice_delete_path(const char *path)
{
    voice_stop();
    return remove(path) == 0 ? ESP_OK : ESP_FAIL;
}
