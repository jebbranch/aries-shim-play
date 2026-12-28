#include "game.h"

#define FX(v) ((v) << 8)
#define SPEED_BASE (6 * 256)
#define SPEED_STEP (160)
#define SPEED_MAX (10 * 256)

static u32 rng_state = 0x2545f491u;

static u32 rng_next(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static int isqrt(u32 v)
{
    u32 r = 0, bit = 1u << 30;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (int)r;
}

static u32 mix(u32 a, u32 b, int pct)
{
    /* linear blend of two channel-packed RGB triples (kept in 0..255 per channel) */
    u32 ar = (a >> 16) & 0xff, ag = (a >> 8) & 0xff, ab = a & 0xff;
    u32 br = (b >> 16) & 0xff, bg = (b >> 8) & 0xff, bb = b & 0xff;
    u32 r = ar + (br - ar) * (u32)pct / 100;
    u32 g = ag + (bg - ag) * (u32)pct / 100;
    u32 bl = ab + (bb - ab) * (u32)pct / 100;
    return (r << 16) | (g << 8) | bl;
}

void palette_init(struct palette *p, const struct surface *s)
{
    static const u32 row_rgb[BRICK_ROWS] = {
        0xff5a4d, 0xff943f, 0xffe14d, 0x4dd97a, 0x46c8ff
    };
    p->bg = surf_rgb(s, 10, 14, 26);
    p->hud_line = surf_rgb(s, 34, 44, 66);
    p->hud = surf_rgb(s, 232, 238, 248);
    p->dim = surf_rgb(s, 96, 108, 132);
    p->hint = surf_rgb(s, 150, 164, 190);
    p->paddle = surf_rgb(s, 240, 244, 252);
    p->paddle_edge = surf_rgb(s, 70, 200, 255);
    p->paddle_shadow = surf_rgb(s, 22, 30, 52);
    p->ball = surf_rgb(s, 255, 245, 200);
    p->ball_hi = surf_rgb(s, 255, 255, 255);
    p->trail = surf_rgb(s, 122, 96, 48);
    p->panel = surf_rgb(s, 16, 24, 44);
    p->panel_edge = surf_rgb(s, 70, 200, 255);
    p->accent = surf_rgb(s, 255, 225, 77);
    for (int r = 0; r < BRICK_ROWS; r++) {
        u32 rgb = row_rgb[r];
        p->brick[r] = surf_rgb(s, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
        u32 hi = mix(rgb, 0xffffff, 42);
        u32 lo = mix(rgb, 0x101828, 38);
        p->brick_hi[r] = surf_rgb(s, (hi >> 16) & 0xff, (hi >> 8) & 0xff, hi & 0xff);
        p->brick_lo[r] = surf_rgb(s, (lo >> 16) & 0xff, (lo >> 8) & 0xff, lo & 0xff);
    }
}

static void clear_particles(struct game *g)
{
    for (int i = 0; i < MAX_PARTS; i++)
        g->parts[i].life = 0;
}

static void spawn_particles(struct game *g, int cx, int cy, u32 color, int count)
{
    for (int i = 0; i < MAX_PARTS && count > 0; i++) {
        struct particle *pt = &g->parts[i];
        if (pt->life > 0)
            continue;
        pt->x = cx - 2;
        pt->y = cy - 2;
        pt->vx = (int)(rng_next() % 9) - 4;
        pt->vy = (int)(rng_next() % 7) - 4;
        pt->life = 16 + (int)(rng_next() % 14);
        pt->color = color;
        count--;
    }
}

static void update_particles(struct game *g)
{
    for (int i = 0; i < MAX_PARTS; i++) {
        struct particle *pt = &g->parts[i];
        if (pt->life <= 0)
            continue;
        pt->x += pt->vx;
        pt->y += pt->vy;
        pt->vy += 1;
        pt->life--;
    }
}

static void reset_ball(struct game *g)
{
    g->fx = FX(g->paddle_x + PADDLE_W / 2 - BALL / 2);
    g->fy = FX(PADDLE_Y - BALL - 4);
    g->vx = 0;
    g->vy = 0;
}

static void launch_ball(struct game *g)
{
    int vx = g->speed * 42 / 100;
    if (rng_next() & 1)
        vx = -vx;
    g->vx = vx;
    g->vy = -isqrt((u32)(g->speed * g->speed - vx * vx));
}

static void start_level(struct game *g, int level, int score, int lives)
{
    g->level = level;
    g->score = score;
    g->lives = lives;
    g->state = ST_READY;
    g->timer = 0;
    g->flash = 0;
    g->speed = SPEED_BASE + (level - 1) * SPEED_STEP;
    if (g->speed > SPEED_MAX)
        g->speed = SPEED_MAX;
    for (int r = 0; r < BRICK_ROWS; r++)
        for (int c = 0; c < BRICK_COLS; c++)
            g->bricks[r][c] = 1;
    g->bricks_left = BRICK_ROWS * BRICK_COLS;
    clear_particles(g);
    reset_ball(g);
}

void game_init(struct game *g, const struct palette *p)
{
    g->pal = p;
    g->paddle_x = (GAME_W - PADDLE_W) / 2;
    g->paused_from = ST_READY;
    g->paused_timer = 0;
    g->quit_request = 0;
    g->fps = 0;
    rng_state = 0x2545f491u;
    start_level(g, 1, 0, 3);
}

static void enter_pause(struct game *g)
{
    if (g->state == ST_PAUSE)
        return;
    g->paused_from = g->state;
    g->paused_timer = g->timer;
    g->state = ST_PAUSE;
}

static void leave_pause(struct game *g)
{
    if (g->state != ST_PAUSE)
        return;
    g->state = g->paused_from;
    g->timer = g->paused_timer;
}

static void normalize_speed(struct game *g)
{
    int m = isqrt((u32)(g->vx * g->vx + g->vy * g->vy));
    if (m == 0)
        return;
    g->vx = g->vx * g->speed / m;
    g->vy = g->vy * g->speed / m;
}

static void step_play(struct game *g)
{
    g->fx += g->vx;
    g->fy += g->vy;

    int left = g->fx >> 8;
    if (left < 0) {
        g->fx = 0;
        if (g->vx < 0)
            g->vx = -g->vx;
    }
    left = g->fx >> 8;
    if (left + BALL > GAME_W) {
        g->fx = FX(GAME_W - BALL);
        if (g->vx > 0)
            g->vx = -g->vx;
    }
    int top = g->fy >> 8;
    if (top < HUD_H) {
        g->fy = FX(HUD_H);
        if (g->vy < 0)
            g->vy = -g->vy;
    }

    /* paddle */
    if (g->vy > 0) {
        int bt = g->fy >> 8, bb = bt + BALL;
        int bl = g->fx >> 8, br = bl + BALL;
        if (bb >= PADDLE_Y && bt < PADDLE_Y + PADDLE_H &&
            br > g->paddle_x && bl < g->paddle_x + PADDLE_W) {
            g->fy = FX(PADDLE_Y - BALL);
            int offset = (bl + BALL / 2) - (g->paddle_x + PADDLE_W / 2);
            int nvx = offset * 22;
            int maxvx = g->speed * 86 / 100;
            if (nvx > maxvx)
                nvx = maxvx;
            if (nvx < -maxvx)
                nvx = -maxvx;
            g->vx = nvx;
            g->vy = -isqrt((u32)(g->speed * g->speed - nvx * nvx));
            g->flash = 6;
            spawn_particles(g, bl + BALL / 2, PADDLE_Y, g->pal->paddle_edge, 3);
        }
    }

    /* bricks */
    int bl = g->fx >> 8, bt = g->fy >> 8;
    int br = bl + BALL, bb = bt + BALL;
    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            if (!g->bricks[r][c])
                continue;
            int x0 = BRICK_X0 + c * (BRICK_W + BRICK_GAP);
            int y0 = BRICK_Y0 + r * (BRICK_H + BRICK_GAP);
            if (br <= x0 || bl >= x0 + BRICK_W || bb <= y0 || bt >= y0 + BRICK_H)
                continue;
            int ovx = (br < x0 + BRICK_W ? br : x0 + BRICK_W) - (bl > x0 ? bl : x0);
            int ovy = (bb < y0 + BRICK_H ? bb : y0 + BRICK_H) - (bt > y0 ? bt : y0);
            if (ovx < ovy) {
                if (bl + BALL / 2 < x0 + BRICK_W / 2) {
                    g->fx -= FX(ovx);
                    if (g->vx > 0)
                        g->vx = -g->vx;
                } else {
                    g->fx += FX(ovx);
                    if (g->vx < 0)
                        g->vx = -g->vx;
                }
            } else {
                if (bt + BALL / 2 < y0 + BRICK_H / 2) {
                    g->fy -= FX(ovy);
                    if (g->vy > 0)
                        g->vy = -g->vy;
                } else {
                    g->fy += FX(ovy);
                    if (g->vy < 0)
                        g->vy = -g->vy;
                }
            }
            g->bricks[r][c] = 0;
            g->bricks_left--;
            g->score += 10 * (r + 1);
            g->speed += g->speed / 64;
            if (g->speed > SPEED_MAX)
                g->speed = SPEED_MAX;
            normalize_speed(g);
            spawn_particles(g, x0 + BRICK_W / 2, y0 + BRICK_H / 2, g->pal->brick[r], 7);
            if (g->bricks_left == 0) {
                g->state = ST_CLEAR;
                g->timer = 24;
                return;
            }
            goto bricks_done;
        }
    }
bricks_done:

    /* fell off the bottom */
    if ((g->fy >> 8) > GAME_H) {
        g->lives--;
        spawn_particles(g, g->fx >> 8, GAME_H - 6, g->pal->ball, 10);
        if (g->lives <= 0) {
            g->state = ST_OVER;
            g->timer = 28;
        } else {
            g->state = ST_MISS;
            g->timer = 40;
        }
    }
}

void game_update(struct game *g, const struct input *in)
{
    /* pause menu: MENU quits (main reboots to Android); tap/HOME/BACK/POWER resume */
    if (g->state == ST_PAUSE) {
        if (in->keys & KEYBIT_MENU)
            g->quit_request = 1;
        else if ((in->keys & (KEYBIT_HOME | KEYBIT_BACK | KEYBIT_POWER)) || in->tap)
            leave_pause(g);
        return;
    }
    /* HOME / BACK / POWER / MENU pause the game; MENU again inside the pause
     * menu quits to Android */
    if (in->keys & (KEYBIT_HOME | KEYBIT_BACK | KEYBIT_POWER | KEYBIT_MENU)) {
        enter_pause(g);
        return;
    }

    if (in->key_left)
        g->paddle_x -= PADDLE_KEY_SPEED;
    else if (in->key_right)
        g->paddle_x += PADDLE_KEY_SPEED;
    else if (in->touch_moved)
        g->paddle_x = in->touch_x - PADDLE_W / 2;
    if (g->paddle_x < 10)
        g->paddle_x = 10;
    if (g->paddle_x > GAME_W - 10 - PADDLE_W)
        g->paddle_x = GAME_W - 10 - PADDLE_W;

    switch (g->state) {
    case ST_READY:
        reset_ball(g);
        if (in->tap || in->key_left || in->key_right) {
            g->state = ST_PLAY;
            launch_ball(g);
        }
        break;
    case ST_PLAY:
        step_play(g);
        break;
    case ST_MISS:
        if (--g->timer <= 0) {
            g->state = ST_READY;
            reset_ball(g);
        }
        break;
    case ST_OVER:
        if (g->timer > 0)
            g->timer--;
        else if (in->tap)
            start_level(g, 1, 0, 3);
        break;
    case ST_CLEAR:
        if (g->timer > 0)
            g->timer--;
        else if (in->tap)
            start_level(g, g->level + 1, g->score, g->lives);
        break;
    default:
        break;
    }
    update_particles(g);
    if (g->flash > 0)
        g->flash--;
}

/* ---------- drawing ---------- */

static char *put_dec(char *dst, int v, int min_digits)
{
    char tmp[12];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n < min_digits)
        tmp[n++] = '0';
    while (n)
        *dst++ = tmp[--n];
    return dst;
}

static char *put_str(char *dst, const char *s)
{
    while (*s)
        *dst++ = *s++;
    return dst;
}

static char *put_end(char *dst)
{
    *dst = 0;
    return dst;
}

static void draw_centered(struct surface *s, int y, int scale, u32 color, const char *text)
{
    surf_text(s, (GAME_W - text_width(text, scale)) / 2, y, scale, color, text);
}

static void draw_panel(struct surface *s, const struct palette *p, const char *title,
                       int score, const char *hint)
{
    const int px = 40, py = 520, pw = GAME_W - 80, ph = 262;
    surf_fill(s, px, py, pw, ph, p->panel);
    surf_fill(s, px, py, pw, 3, p->panel_edge);
    surf_fill(s, px, py + ph - 3, pw, 3, p->panel_edge);
    surf_fill(s, px, py, 3, ph, p->panel_edge);
    surf_fill(s, px + pw - 3, py, 3, ph, p->panel_edge);

    char buf[32];
    draw_centered(s, py + 38, 5, p->hud, title);
    char *e = put_str(buf, "SCORE ");
    put_end(put_dec(e, score, 4));
    draw_centered(s, py + 132, 3, p->accent, buf);
    draw_centered(s, py + 200, 2, p->hint, hint);
}

static void draw_pause(struct surface *s, const struct palette *p)
{
    const int px = 40, py = 512, pw = GAME_W - 80, ph = 280;
    surf_fill(s, px, py, pw, ph, p->panel);
    surf_fill(s, px, py, pw, 3, p->panel_edge);
    surf_fill(s, px, py + ph - 3, pw, 3, p->panel_edge);
    surf_fill(s, px, py, 3, ph, p->panel_edge);
    surf_fill(s, px + pw - 3, py, 3, ph, p->panel_edge);

    draw_centered(s, py + 34, 5, p->hud, "PAUSED");
    draw_centered(s, py + 130, 2, p->accent, "TAP OR HOME : RESUME");
    draw_centered(s, py + 180, 2, p->hint, "MENU : QUIT TO ANDROID");
}

void game_draw(const struct game *g, struct surface *s)
{
    const struct palette *p = g->pal;
    const int st = (g->state == ST_PAUSE) ? g->paused_from : g->state;
    surf_clear(s, p->bg);

    char buf[32];
    char *e = put_str(buf, "SCORE ");
    put_end(put_dec(e, g->score, 4));
    surf_text(s, 28, 24, 4, p->hud, buf);

    e = put_str(buf, "LIVES ");
    put_end(put_dec(e, g->lives, 1));
    surf_text(s, GAME_W - 28 - text_width(buf, 4), 24, 4, p->hud, buf);

    e = put_str(buf, "LEVEL ");
    put_end(put_dec(e, g->level, 1));
    surf_text(s, GAME_W - 28 - text_width(buf, 2), 92, 2, p->dim, buf);

    e = put_str(buf, "FPS ");
    put_end(put_dec(e, g->fps, 1));
    surf_text(s, 28, 92, 2, p->dim, buf);

    surf_fill(s, 0, HUD_H - 8, GAME_W, 3, p->hud_line);

    /* bricks */
    for (int r = 0; r < BRICK_ROWS; r++) {
        for (int c = 0; c < BRICK_COLS; c++) {
            if (!g->bricks[r][c])
                continue;
            int x0 = BRICK_X0 + c * (BRICK_W + BRICK_GAP);
            int y0 = BRICK_Y0 + r * (BRICK_H + BRICK_GAP);
            surf_fill(s, x0, y0, BRICK_W, BRICK_H, p->brick[r]);
            surf_fill(s, x0, y0, BRICK_W, 4, p->brick_hi[r]);
            surf_fill(s, x0, y0, 4, BRICK_H, p->brick_hi[r]);
            surf_fill(s, x0, y0 + BRICK_H - 5, BRICK_W, 5, p->brick_lo[r]);
            surf_fill(s, x0 + BRICK_W - 3, y0, 3, BRICK_H, p->brick_lo[r]);
        }
    }

    /* particles */
    for (int i = 0; i < MAX_PARTS; i++) {
        const struct particle *pt = &g->parts[i];
        if (pt->life <= 0)
            continue;
        int sz = pt->life > 14 ? 5 : (pt->life > 6 ? 4 : 2);
        surf_fill(s, pt->x, pt->y, sz, sz, pt->color);
    }

    /* paddle */
    int px = g->paddle_x, py = PADDLE_Y;
    surf_fill(s, px + 4, py + 6, PADDLE_W, PADDLE_H, p->paddle_shadow);
    surf_fill(s, px, py, PADDLE_W, PADDLE_H, p->paddle);
    surf_fill(s, px, py + PADDLE_H - 6, PADDLE_W, 6, g->flash > 0 ? p->ball : p->paddle_edge);

    /* ball + trail */
    if (st == ST_PLAY || st == ST_READY) {
        if (st == ST_PLAY) {
            for (int k = 3; k >= 1; k--) {
                int tx = (g->fx - g->vx * k) >> 8;
                int ty = (g->fy - g->vy * k) >> 8;
                int sz = 12 - k * 3;
                surf_fill(s, tx + (BALL - sz) / 2, ty + (BALL - sz) / 2, sz, sz, p->trail);
            }
        }
        int bx = g->fx >> 8, by = g->fy >> 8;
        surf_fill(s, bx, by, BALL, BALL, p->ball);
        surf_fill(s, bx + 2, by + 2, 5, 5, p->ball_hi);
    }

    /* hints and overlays */
    if (st == ST_READY)
        draw_centered(s, 1236, 2, p->accent, "TAP TO LAUNCH");
    else if (st == ST_PLAY)
        draw_centered(s, 1240, 2, p->dim, "DRAG OR VOL+/-");
    else if (st == ST_OVER)
        draw_panel(s, p, "GAME OVER", g->score, "TAP TO RETRY");
    else if (st == ST_CLEAR)
        draw_panel(s, p, "STAGE CLEAR", g->score, "TAP FOR NEXT LEVEL");
    if (g->state == ST_PAUSE)
        draw_pause(s, p);
}
