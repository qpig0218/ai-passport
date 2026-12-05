#include "code39_layout.h"

#include "carrier.h"

#include <stdio.h>

static int symbol_span(int narrow, int wide)
{
    return 6 * narrow + 3 * wide;
}

static int total_span(int symbols, int narrow, int wide)
{
    int body = symbols * symbol_span(narrow, wide) + (symbols - 1) * narrow;
    return body + 20 * narrow;
}

int code39_layout_vertical(const char *text, int box_x, int box_y, int box_w, int box_h,
                           int text_reserve, code39_bar_t *bars, int cap, code39_metrics_t *metrics)
{
    char coded[16];
    int symbols;
    int narrow = 2;
    int wide = 0;
    static const int wide_try[] = {6, 5, 4};
    int sym_px;
    int body;
    int quiet;
    int extra;
    int y;
    int count = 0;
    int bar_len;
    int x0;

    if (text == NULL || bars == NULL || cap <= 0 || box_w <= 0 || box_h <= 0) return 0;
    symbols = snprintf(coded, sizeof(coded), "*%s*", text);
    if (symbols < 3 || symbols >= (int)sizeof(coded)) return 0;
    for (int i = 0; i < symbols; i++) {
        if (code39_pattern(coded[i]) == NULL) return 0;
    }
    for (int i = 0; i < 3; i++) {
        if (total_span(symbols, narrow, wide_try[i]) <= box_h) {
            wide = wide_try[i];
            break;
        }
    }
    if (wide == 0) return 0;

    sym_px = symbol_span(narrow, wide);
    body = symbols * sym_px + (symbols - 1) * narrow;
    extra = box_h - (body + 20 * narrow);
    quiet = 10 * narrow + extra / 2;
    y = box_y + quiet;

    if (text_reserve < 0) text_reserve = 0;
    if (text_reserve + 40 > box_w) text_reserve = 0;
    bar_len = box_w - text_reserve - (text_reserve > 0 ? 8 : 0);
    x0 = box_x + (box_w - bar_len - (text_reserve > 0 ? text_reserve + 8 : 0)) / 2;

    for (int s = 0; s < symbols; s++) {
        const char *pattern = code39_pattern(coded[s]);
        int ink = 1;
        for (int el = 0; el < 9; el++) {
            int width = pattern[el] == 'w' ? wide : narrow;
            if (ink && count < cap) {
                bars[count].x = x0;
                bars[count].y = y;
                bars[count].w = bar_len;
                bars[count].h = width;
                count++;
            }
            y += width;
            ink = !ink;
        }
        if (s + 1 < symbols) y += narrow;
    }

    if (metrics != NULL) {
        metrics->narrow = narrow;
        metrics->wide = wide;
        metrics->quiet = quiet;
        metrics->origin_x = x0;
        metrics->origin_y = box_y + quiet;
        metrics->bar_length = bar_len;
        metrics->span = body;
        metrics->text_x = x0 + bar_len + 8;
        metrics->text_y = box_y + box_h / 2 - 10;
    }
    return count;
}
