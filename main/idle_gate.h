#pragma once

#include <stdint.h>

typedef struct {
    int phase;
    int idle_due;
    int sleep_due;
    uint32_t rearm_sec;
} idle_gate_t;

void idle_gate_arm(idle_gate_t *gate, uint32_t idle_sec, uint32_t sleep_sec);
void idle_gate_on_fire(idle_gate_t *gate, uint32_t idle_sec, uint32_t sleep_sec);
