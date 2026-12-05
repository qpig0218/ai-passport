#pragma once

#include <stdbool.h>

/* Offline Chinese calendar for 1900-01-31 through the end of lunar 2101.
 * Solar-term dates cover Gregorian years 1900-2100. */

typedef struct {
    int year;
    int month;
    int day;
    int leap;
    int year_gan;
    int year_zhi;
    int month_gan;
    int month_zhi;
    int day_gan;
    int day_zhi;
    int jianchu;
    int solar_term;
} lunar_day_t;

bool lunar_from_solar(int year, int month, int day, lunar_day_t *out);

/* Compact original 建除 rule: three suitable and three unsuitable activity
 * indexes into the shared activity list (see lunar_activity_count). */
#define LUNAR_ACTIVITY_COUNT 12
void lunar_jianchu_rule(int jianchu, int yi[3], int ji[3]);
