#pragma once

typedef struct {
    int phase;
    int remaining_sec;
    int cycle;
    int running;
} pomo_t;

void pomo_start(pomo_t *state, int work_min);
void pomo_toggle(pomo_t *state);
int pomo_tick(pomo_t *state, int work_min, int break_min, int long_min, int cycles);
