#pragma once

#include <stddef.h>
#include <stdint.h>

#define ANCS_SLOTS 6
#define ANCS_TITLE_CAP 40
#define ANCS_MSG_CAP 48
#define ANCS_APP_CAP 24

typedef enum {
    ANCS_OFF = 0,
    ANCS_SCANNING,
    ANCS_READY,
    ANCS_NOT_PAIRED,
    ANCS_FAILED
} ancs_phase_t;

typedef struct {
    uint32_t uid;
    char app[ANCS_APP_CAP];
    char title[ANCS_TITLE_CAP];
    char message[ANCS_MSG_CAP];
} ancs_note_t;

void ancs_start(void);
void ancs_stop(void);
ancs_phase_t ancs_phase(void);
int ancs_copy(int newest_index, ancs_note_t *out);
