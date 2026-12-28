/* Brick-breaker for the 720x1280 Mi 2S panel. Portable: no syscalls in here. */
#ifndef ARIES_GAME_H
#define ARIES_GAME_H

#include "fb.h"
#include "input.h"

#define GAME_W 720
#define GAME_H 1280

#define BALL 14
#define PADDLE_W 132
#define PADDLE_H 22
#define PADDLE_Y 1180
#define PADDLE_KEY_SPEED 16
#define HUD_H 140
#define BRICK_COLS 7
#define BRICK_ROWS 5
#define BRICK_W 84
#define BRICK_H 44
#define BRICK_GAP 10
#define BRICK_X0 36
#define BRICK_Y0 172
#define MAX_PARTS 48

#define ST_READY 0
#define ST_PLAY 1
#define ST_MISS 2
#define ST_OVER 3
#define ST_CLEAR 4
#define ST_PAUSE 5

struct palette {
    u32 bg, hud_line, hud, dim, hint;
    u32 paddle, paddle_edge, paddle_shadow;
    u32 ball, ball_hi, trail;
    u32 panel, panel_edge, accent;
    u32 brick[BRICK_ROWS], brick_hi[BRICK_ROWS], brick_lo[BRICK_ROWS];
};

struct particle {
    int x, y, vx, vy, life;
    u32 color;
};

struct game {
    const struct palette *pal;
    int state;
    int paused_from, paused_timer, quit_request;
    int fps;                    /* set by main */
    int score, lives, level, timer, flash;
    int bricks_left;
    u8 bricks[BRICK_ROWS][BRICK_COLS];
    int paddle_x;
    int fx, fy;        /* ball top-left, 8.8 fixed point */
    int vx, vy;        /* 8.8 pixels per frame */
    int speed;         /* |v| in 8.8 */
    struct particle parts[MAX_PARTS];
};

void palette_init(struct palette *p, const struct surface *s);
void game_init(struct game *g, const struct palette *p);
void game_update(struct game *g, const struct input *in);
void game_draw(const struct game *g, struct surface *s);

#endif
