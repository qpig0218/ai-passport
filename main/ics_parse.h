#pragma once

#include <stddef.h>

#define CAL_SUMMARY_CAP 48
#define CAL_MAX_EVENTS 32

typedef struct {
    int year;
    int month;
    int day;
    int hour;
    int minute;
    char summary[CAL_SUMMARY_CAP];
} cal_event_t;

int ics_parse(const char *text, cal_event_t *out, int max_events);
int cal_next_index(const cal_event_t *events, int count, int year, int month, int day,
                   int hour, int minute);
int cal_stamp(int year, int month, int day, int hour, int minute);
