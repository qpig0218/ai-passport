#include "ics_parse.h"

#include <string.h>

int cal_stamp(int year, int month, int day, int hour, int minute)
{
    return (((year * 100 + month) * 100 + day) * 100 + hour) * 100 + minute;
}

static int parse_stamp(const char *value, cal_event_t *event)
{
    int year = 0, month = 0, day = 0, hour = 0, minute = 0;
    if (strlen(value) < 8) return 0;
    for (int i = 0; i < 8; i++) {
        if (value[i] < '0' || value[i] > '9') return 0;
    }
    year = (value[0] - '0') * 1000 + (value[1] - '0') * 100 + (value[2] - '0') * 10 + (value[3] - '0');
    month = (value[4] - '0') * 10 + (value[5] - '0');
    day = (value[6] - '0') * 10 + (value[7] - '0');
    if (value[8] == 'T' && strlen(value) >= 13) {
        hour = (value[9] - '0') * 10 + (value[10] - '0');
        minute = (value[11] - '0') * 10 + (value[12] - '0');
    }
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59) return 0;
    event->year = year;
    event->month = month;
    event->day = day;
    event->hour = hour;
    event->minute = minute;
    if (strchr(value, 'Z') != NULL) {
        static const int mdays[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        int leap = event->month == 2 && (event->year % 4 == 0 && (event->year % 100 != 0 || event->year % 400 == 0));
        event->hour += 8;
        if (event->hour >= 24) {
            event->hour -= 24;
            event->day++;
            if (event->day > mdays[event->month] + leap) {
                event->day = 1;
                event->month++;
                if (event->month > 12) {
                    event->month = 1;
                    event->year++;
                }
            }
        }
    }
    return 1;
}

static const char *field_value(const char *line, const char *name)
{
    size_t n = strlen(name);
    if (strncmp(line, name, n) != 0) return NULL;
    const char *p = line + n;
    if (*p == ';') {
        p = strchr(p, ':');
        return p ? p + 1 : NULL;
    }
    if (*p == ':') return p + 1;
    return NULL;
}

int ics_parse(const char *text, cal_event_t *out, int max_events)
{
    int count = 0;
    int in_event = 0;
    cal_event_t current;
    char line[160];
    size_t used = 0;
    if (text == NULL || out == NULL || max_events <= 0) return 0;
    memset(&current, 0, sizeof(current));
    for (const char *p = text;; p++) {
        char ch = *p;
        int flush = ch == '\n' || ch == '\0';
        if (!flush) {
            if (ch != '\r' && used + 1 < sizeof(line)) line[used++] = ch;
        } else {
            line[used] = '\0';
            if (used > 0 && line[0] != ' ') {
                if (strcmp(line, "BEGIN:VEVENT") == 0) {
                    in_event = 1;
                    memset(&current, 0, sizeof(current));
                } else if (strcmp(line, "END:VEVENT") == 0 && in_event) {
                    if (current.year > 0 && count < max_events) out[count++] = current;
                    in_event = 0;
                } else if (in_event) {
                    const char *summary = field_value(line, "SUMMARY");
                    const char *start = field_value(line, "DTSTART");
                    if (summary) {
                        size_t n = strlen(summary);
                        if (n >= CAL_SUMMARY_CAP) n = CAL_SUMMARY_CAP - 1;
                        memcpy(current.summary, summary, n);
                        current.summary[n] = '\0';
                    } else if (start) {
                        parse_stamp(start, &current);
                    }
                }
            }
            used = 0;
        }
        if (ch == '\0') break;
    }
    return count;
}

int cal_next_index(const cal_event_t *events, int count, int year, int month, int day,
                   int hour, int minute)
{
    int best = -1;
    int best_stamp = 0;
    int now = cal_stamp(year, month, day, hour, minute);
    for (int i = 0; i < count; i++) {
        int stamp = cal_stamp(events[i].year, events[i].month, events[i].day,
                              events[i].hour, events[i].minute);
        if (stamp < now) continue;
        if (best < 0 || stamp < best_stamp) {
            best = i;
            best_stamp = stamp;
        }
    }
    return best;
}
