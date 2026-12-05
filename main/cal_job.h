#pragma once

#include "ics_parse.h"

int cal_job_state(void);
int cal_job_kick(int force);
int cal_job_copy(cal_event_t *out, int max_events);
