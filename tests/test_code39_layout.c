#include "code39_layout.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 240
#define H 320

int main(int argc, char **argv)
{
    code39_bar_t bars[80];
    code39_metrics_t metrics;
    uint8_t frame[W * H];
    FILE *file;
    int count;
    int i;
    const char *path = argc > 1 ? argv[1] : "/tmp/code39.pgm";

    memset(frame, 255, sizeof(frame));
    count = code39_layout_vertical("/LG7TX35", 0, 22, W, 298, 100, bars, 80, &metrics);
    assert(count > 10);
    assert(metrics.narrow == 2);
    assert(metrics.wide == 4);
    assert(metrics.quiet >= 20);
    assert(metrics.origin_y >= 22 + 20);
    assert(metrics.bar_length > 0);
    for (i = 0; i < count; i++) {
        assert(bars[i].x >= 0 && bars[i].y >= 22);
        assert(bars[i].x + bars[i].w <= W);
        assert(bars[i].y + bars[i].h <= H);
        assert(bars[i].w == metrics.bar_length);
        for (int y = bars[i].y; y < bars[i].y + bars[i].h; y++) {
            for (int x = bars[i].x; x < bars[i].x + bars[i].w; x++) frame[y * W + x] = 0;
        }
    }
    file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P5\n%d %d\n255\n", W, H);
    assert(fwrite(frame, 1, sizeof(frame), file) == sizeof(frame));
    fclose(file);
    return 0;
}
