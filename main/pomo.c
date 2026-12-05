#include "pomo.h"

enum { POMO_WORK = 0, POMO_BREAK = 1, POMO_LONG = 2 };

void pomo_start(pomo_t *state, int work_min)
{
    state->phase = POMO_WORK;
    state->remaining_sec = work_min * 60;
    state->cycle = 0;
    state->running = 1;
}

void pomo_toggle(pomo_t *state)
{
    state->running = !state->running;
}

int pomo_tick(pomo_t *state, int work_min, int break_min, int long_min, int cycles)
{
    if (!state->running) return 0;
    if (state->remaining_sec > 0) {
        state->remaining_sec--;
        if (state->remaining_sec > 0) return 0;
    }
    if (state->phase == POMO_WORK) {
        state->cycle++;
        if (cycles > 0 && state->cycle % cycles == 0) {
            state->phase = POMO_LONG;
            state->remaining_sec = long_min * 60;
        } else {
            state->phase = POMO_BREAK;
            state->remaining_sec = break_min * 60;
        }
        return 1;
    }
    state->phase = POMO_WORK;
    state->remaining_sec = work_min * 60;
    return 1;
}
