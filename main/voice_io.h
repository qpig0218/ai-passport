#pragma once

#include "esp_err.h"
#include "passport_cfg.h"

typedef enum {
    VOICE_IDLE = 0,
    VOICE_RECORDING,
    VOICE_PLAYING,
    VOICE_FAILED,
} voice_state_t;

esp_err_t voice_record_start(const passport_cfg_t *cfg);
void voice_request_stop(void);
voice_state_t voice_state(void);
esp_err_t voice_play(const char *path, const passport_cfg_t *cfg);
esp_err_t voice_delete_path(const char *path);
void voice_stop(void);
