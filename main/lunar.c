#include "lunar.h"

#include <stddef.h>

#include "lunar_tables.c"

static int leap_gregorian(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int month_length(int year, int month)
{
    static const int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && leap_gregorian(year)) return 29;
    return days[month];
}

/* Howard Hinnant's civil-from-days inverse, days since 1970-01-01. */
static int civil_days(int year, int month, int day)
{
    year -= month <= 2;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = (unsigned)(year - era * 400);
    const unsigned doy = (153u * (unsigned)(month + (month > 2 ? -3 : 9)) + 2u) / 5u + (unsigned)day - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + (int)doe - 719468;
}

static int lunar_month_days(const lunar_year_info_t *info, int month)
{
    return (info->bits & (1u << (month - 1))) ? 30 : 29;
}

static int lunar_year_days(const lunar_year_info_t *info)
{
    int total = 0;
    for (int month = 1; month <= 12; month++) total += lunar_month_days(info, month);
    if (info->leap) total += info->leap_days;
    return total;
}

bool lunar_from_solar(int year, int month, int day, lunar_day_t *out)
{
    if (out == NULL || month < 1 || month > 12 || day < 1 || day > month_length(year, month)) {
        return false;
    }
    const int delta = civil_days(year, month, day) - civil_days(1900, 1, 31);
    if (delta < 0) return false;

    int remain = delta;
    int lunar_year = LUNAR_YEAR0;
    const lunar_year_info_t *info = NULL;
    for (int i = 0; i < LUNAR_YEAR_COUNT; i++) {
        info = &k_lunar_years[i];
        const int span = lunar_year_days(info);
        if (remain < span) {
            lunar_year = LUNAR_YEAR0 + i;
            break;
        }
        remain -= span;
        info = NULL;
    }
    if (info == NULL) return false;

    int lunar_month = 1;
    int leap = 0;
    for (;;) {
        const int regular = lunar_month_days(info, lunar_month);
        if (remain < regular) break;
        remain -= regular;
        if (info->leap == lunar_month) {
            if (remain < info->leap_days) {
                leap = 1;
                break;
            }
            remain -= info->leap_days;
        }
        lunar_month++;
        if (lunar_month > 12) return false;
    }

    int year_index = lunar_year - 1984;
    year_index %= 60;
    if (year_index < 0) year_index += 60;
    const int year_gan = year_index % 10;
    const int year_zhi = year_index % 12;
    static const int first_month_stem[5] = {2, 4, 6, 8, 0};
    const int month_gan = (first_month_stem[year_gan % 5] + lunar_month - 1) % 10;
    const int month_zhi = (lunar_month + 1) % 12;

    int day_index = (delta + 40) % 60;
    if (day_index < 0) day_index += 60;

    out->year = lunar_year;
    out->month = lunar_month;
    out->day = remain + 1;
    out->leap = leap;
    out->year_gan = year_gan;
    out->year_zhi = year_zhi;
    out->month_gan = month_gan;
    out->month_zhi = month_zhi;
    out->day_gan = day_index % 10;
    out->day_zhi = day_index % 12;
    out->jianchu = (out->day_zhi - month_zhi + 12) % 12;
    out->solar_term = -1;
    if (year >= SOLAR_TERM_YEAR0 && year < SOLAR_TERM_YEAR0 + SOLAR_TERM_YEAR_COUNT) {
        const uint16_t *row = k_solar_terms[year - SOLAR_TERM_YEAR0];
        for (int i = 0; i < 24; i++) {
            if ((row[i] >> 8) == (unsigned)month && (row[i] & 0xFF) == (unsigned)day) {
                out->solar_term = i;
                break;
            }
        }
    }
    return true;
}

void lunar_jianchu_rule(int jianchu, int yi[3], int ji[3])
{
    /* Activity indexes: 0祭祀 1祈福 2出行 3嫁娶 4開市 5交易 6修造 7動土
     * 8安葬 9詞訟 10納財 11掃舍. This is a short original 建除 summary,
     * not a commercial almanac. */
    static const int yi_table[12][3] = {
        {2, 1, 10}, {6, 11, 0}, {4, 5, 10}, {0, 1, 11},
        {6, 3, 2}, {4, 5, 0}, {8, 9, 11}, {1, 0, 2},
        {6, 4, 3}, {10, 11, 0}, {2, 4, 1}, {0, 11, 8},
    };
    static const int ji_table[12][3] = {
        {7, 8, 9}, {8, 9, 7}, {8, 7, 9}, {9, 7, 8},
        {9, 8, 7}, {7, 8, 6}, {3, 4, 2}, {7, 6, 8},
        {9, 8, 7}, {7, 8, 6}, {8, 9, 7}, {4, 5, 2},
    };
    if (jianchu < 0 || jianchu > 11) jianchu = 0;
    for (int i = 0; i < 3; i++) {
        yi[i] = yi_table[jianchu][i];
        ji[i] = ji_table[jianchu][i];
    }
}
