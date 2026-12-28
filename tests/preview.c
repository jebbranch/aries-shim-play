/*
 * Host preview harness: runs the exact fb/game code on a plain memory buffer,
 * drives it with a scripted player and dumps PPM frames for eyeballing.
 * Build: clang -O2 -Wall -Wextra -Werror -o build/preview tests/preview.c src/fb.c src/game.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/fb.h"
#include "../src/input.h"
#include "../src/game.h"

static u32 buffer[GAME_W * GAME_H];

static void dump_ppm(const char *outdir, int frame)
{
    char path[512];
    snprintf(path, sizeof path, "%s/frame_%04d.ppm", outdir, frame);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", GAME_W, GAME_H);
    for (int y = 0; y < GAME_H; y++) {
        for (int x = 0; x < GAME_W; x++) {
            u32 c = buffer[y * GAME_W + x];
            /* host surface: red at bit 0, green at bit 8, blue at bit 16 */
            unsigned char rgb[3] = { (unsigned char)(c & 0xff),
                                     (unsigned char)((c >> 8) & 0xff),
                                     (unsigned char)((c >> 16) & 0xff) };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
}

static int want_dump(int frame, const int *dumps, int ndumps)
{
    for (int i = 0; i < ndumps; i++)
        if (dumps[i] == frame)
            return 1;
    return 0;
}

/* Scripted player. pro: tracks the ball closely; sloppy: wanders so it misses. */
static void autoplay(struct input *in, const struct game *g, int frame, int sloppy)
{
    int ball_cx = (g->fx >> 8) + BALL / 2;
    int wob;
    if (sloppy) {
        /* purposeful drift so the game reaches a miss and eventually game over */
        wob = ((frame / 43) % 2) ? 150 : -150;
    } else {
        wob = ((frame / 61) % 3) - 1;
    }
    int target = ball_cx + wob;
    if (target < 40) target = 40;
    if (target > GAME_W - 40) target = GAME_W - 40;
    if (target != in->touch_x) {
        in->touch_x = target;
        in->touch_moved = 1;
    }
    in->touching = 1;
    if (g->state == ST_READY && frame > 20)
        in->tap = 1;
    if ((g->state == ST_OVER || g->state == ST_CLEAR) && g->timer == 0 && (frame % 3 == 0))
        in->tap = 1;
}

int main(int argc, char **argv)
{
    const char *outdir = argc > 1 ? argv[1] : "out/preview";
    int frames = argc > 2 ? atoi(argv[2]) : 1200;
    int sloppy = argc > 3 ? atoi(argv[3]) : 1;
    int dumps[32];
    int ndumps = 0;
    if (argc > 4) {
        const char *p = argv[4];
        while (*p && ndumps < 32) {
            dumps[ndumps++] = atoi(p);
            while (*p && *p != ',') p++;
            if (*p == ',') p++;
        }
    }
    int pause_at = argc > 5 ? atoi(argv[5]) : -1;   /* frame to simulate HOME (pause) */

    struct surface s = { buffer, GAME_W, GAME_H, GAME_W, 0, 8, 16, 8, 8, 8 };
    struct palette pal;
    palette_init(&pal, &s);
    struct game g;
    game_init(&g, &pal);
    struct input in;
    input_init(&in);

    g.fps = 60;
    int last_state = g.state, last_score = g.score, last_lives = g.lives;
    for (int frame = 0; frame < frames; frame++) {
        autoplay(&in, &g, frame, sloppy);
        if (frame == pause_at)
            in.keys = KEYBIT_HOME;
        game_update(&g, &in);
        in.tap = 0;
        in.touch_moved = 0;
        in.keys = 0;
        g.fps = 60;
        game_draw(&g, &s);
        if (g.state != last_state || g.score != last_score || g.lives != last_lives) {
            printf("frame %5d: state %d->%d score %d lives %d bricks_left %d level %d\n",
                   frame, last_state, g.state, g.score, g.lives, g.bricks_left, g.level);
            last_state = g.state; last_score = g.score; last_lives = g.lives;
        }
        if (want_dump(frame, dumps, ndumps))
            dump_ppm(outdir, frame);
    }
    printf("end: state=%d score=%d lives=%d bricks_left=%d level=%d\n",
           g.state, g.score, g.lives, g.bricks_left, g.level);
    return 0;
}
