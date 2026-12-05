#include "snake.h"

static int occupied(const snake_t *game, int x, int y, int except_tail)
{
    int limit = game->len - (except_tail ? 1 : 0);
    for (int i = 0; i < limit; i++) {
        if (game->x[i] == x && game->y[i] == y) return 1;
    }
    return 0;
}

static void place_food(snake_t *game)
{
    for (int n = 0; n < SNAKE_MAX; n++) {
        game->rng = game->rng * 1664525u + 1013904223u;
        int x = (int)((game->rng >> 16) % SNAKE_W);
        int y = (int)((game->rng >> 24) % SNAKE_H);
        if (!occupied(game, x, y, 0)) {
            game->food_x = x;
            game->food_y = y;
            return;
        }
    }
    game->food_x = -1;
    game->food_y = -1;
}

void snake_init(snake_t *game, uint32_t seed)
{
    game->len = 3;
    game->dir = 1;
    game->alive = 1;
    game->score = 0;
    game->rng = seed ? seed : 1u;
    for (int i = 0; i < 3; i++) {
        game->x[i] = (int8_t)(4 - i);
        game->y[i] = 8;
    }
    place_food(game);
}

void snake_turn(snake_t *game, int delta)
{
    if (!game->alive || delta == 0) return;
    if (delta > 0) game->dir = (game->dir + 1) & 3;
    else game->dir = (game->dir + 3) & 3;
}

bool snake_step(snake_t *game)
{
    if (!game->alive) return false;
    static const int dx[] = {0, 1, 0, -1};
    static const int dy[] = {-1, 0, 1, 0};
    int nx = game->x[0] + dx[game->dir];
    int ny = game->y[0] + dy[game->dir];
    if (nx < 0 || ny < 0 || nx >= SNAKE_W || ny >= SNAKE_H || occupied(game, nx, ny, 1)) {
        game->alive = 0;
        return false;
    }
    int grow = nx == game->food_x && ny == game->food_y;
    int last = grow ? game->len : game->len - 1;
    for (int i = last; i > 0; i--) {
        int from = i - 1;
        if (from >= game->len) from = game->len - 1;
        game->x[i] = game->x[from];
        game->y[i] = game->y[from];
    }
    game->x[0] = (int8_t)nx;
    game->y[0] = (int8_t)ny;
    if (grow) {
        if (game->len < SNAKE_MAX) game->len++;
        game->score++;
        place_food(game);
    }
    return true;
}
