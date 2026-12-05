#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SNAKE_W 12
#define SNAKE_H 16
#define SNAKE_MAX (SNAKE_W * SNAKE_H)

typedef struct {
    int8_t x[SNAKE_MAX];
    int8_t y[SNAKE_MAX];
    int len;
    int dir;
    int alive;
    int score;
    int food_x;
    int food_y;
    uint32_t rng;
} snake_t;

void snake_init(snake_t *game, uint32_t seed);
void snake_turn(snake_t *game, int delta);
bool snake_step(snake_t *game);
