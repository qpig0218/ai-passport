#pragma once

typedef struct {
    int x;
    int y;
    int w;
    int h;
} code39_bar_t;

typedef struct {
    int narrow;
    int wide;
    int quiet;
    int origin_x;
    int origin_y;
    int bar_length;
    int span;
    int text_x;
    int text_y;
} code39_metrics_t;

/* Vertical Code 39 along box_h. Bars are pixel-exact and centered, with at
 * least 10 narrow modules of quiet zone at both ends. Wide:narrow is 3:1,
 * then 2.5:1, then 2:1, using a 2 px narrow module. */
int code39_layout_vertical(const char *text, int box_x, int box_y, int box_w, int box_h,
                           int text_reserve, code39_bar_t *bars, int cap, code39_metrics_t *metrics);
