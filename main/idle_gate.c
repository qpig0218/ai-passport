#include "idle_gate.h"

void idle_gate_arm(idle_gate_t *gate, uint32_t idle_sec, uint32_t sleep_sec)
{
    gate->idle_due = 0;
    gate->sleep_due = 0;
    gate->rearm_sec = 0;
    gate->phase = 0;
    if (idle_sec > 0) {
        gate->phase = 1;
        gate->rearm_sec = idle_sec;
    } else if (sleep_sec > 0) {
        gate->phase = 2;
        gate->rearm_sec = sleep_sec;
    }
}

void idle_gate_on_fire(idle_gate_t *gate, uint32_t idle_sec, uint32_t sleep_sec)
{
    gate->rearm_sec = 0;
    if (gate->phase == 1) {
        gate->idle_due = 1;
        if (sleep_sec > idle_sec) {
            gate->phase = 2;
            gate->rearm_sec = sleep_sec - idle_sec;
        } else if (sleep_sec > 0) {
            gate->sleep_due = 1;
            gate->phase = 0;
        } else {
            gate->phase = 0;
        }
        return;
    }
    if (gate->phase == 2) {
        gate->sleep_due = 1;
        gate->phase = 0;
    }
}
