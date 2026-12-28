#include "diag.h"

static char *d_str(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    return p;
}

static char *d_int(char *p, int v)
{
    char tmp[12];
    int n = 0, neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    if (neg)
        *p++ = '-';
    while (n)
        *p++ = tmp[--n];
    return p;
}

static char *d_end(char *p)
{
    *p = 0;
    return p;
}

#define NLINES 9
#define DUP_FIRST 0   /* ruler gap 0 shows lines[0]..; gaps show lines 0..7 */

void diag_draw(const struct diag_info *d, struct surface *s, const struct input *in, unsigned frame)
{
    u32 white = surf_rgb(s, 232, 236, 242);
    u32 dim = surf_rgb(s, 140, 150, 168);
    u32 acc = surf_rgb(s, 255, 220, 80);
    u32 bg = surf_rgb(s, 16, 18, 22);
    surf_clear(s, bg);

    /* Summary lines are drawn twice: a top block and again between the y-ruler
     * lines below, so even a partially hidden/overdrawn top region still reports. */
    char lines[NLINES][96];
    char *p;

    p = d_str(lines[0], "FB  x"); p = d_int(p, d->xres);
    p = d_str(p, " y"); p = d_int(p, d->yres);
    p = d_str(p, " xv"); p = d_int(p, d->xres_virtual);
    p = d_str(p, " yv"); p = d_int(p, d->yres_virtual);
    p = d_str(p, " bpp"); p = d_end(d_int(p, d->bpp));

    p = d_str(lines[1], "CLR r"); p = d_int(p, d->roff); p = d_str(p, "/"); p = d_int(p, d->rlen);
    p = d_str(p, " g"); p = d_int(p, d->goff); p = d_str(p, "/"); p = d_int(p, d->glen);
    p = d_str(p, " b"); p = d_int(p, d->boff); p = d_str(p, "/"); p = d_int(p, d->blen);
    p = d_str(p, " t"); p = d_int(p, d->toff); p = d_str(p, "/"); p = d_end(d_int(p, d->tlen));

    p = d_str(lines[2], "FIX stride"); p = d_int(p, d->line_length / 4);
    p = d_str(p, " len"); p = d_int(p, d->smem_len);
    p = d_str(p, " vis"); p = d_end(d_int(p, d->visual));

    p = d_str(lines[3], "EVFD");
    for (int i = 0; i < 7; i++) {
        p = d_str(p, " "); p = d_int(p, i); p = d_str(p, ":");
        p = d_int(p, d->evfd[i]);
    }
    d_end(p);

    p = d_str(lines[4], "NEV");
    for (int i = 0; i < 7; i++) {
        p = d_str(p, " "); p = d_int(p, d->evcount[i]);
    }
    p = d_str(p, " T"); p = d_end(d_int(p, (int)d->evtotal));

    if (d->have_last) {
        p = d_str(lines[5], "LAST ");
        p = d_int(p, d->last_type); p = d_str(p, ":");
        p = d_int(p, d->last_code); p = d_str(p, ":");
        p = d_end(d_int(p, d->last_value));
    } else {
        d_end(d_str(lines[5], "LAST none"));
    }

    p = d_str(lines[6], "IN x"); p = d_int(p, in->touch_x);
    p = d_str(p, " y"); p = d_int(p, in->touch_y);
    p = d_str(p, " dn"); p = d_int(p, in->touching);
    p = d_str(p, " tap"); p = d_int(p, in->tap);
    p = d_str(p, " mv"); p = d_end(d_int(p, in->touch_moved));

    p = d_str(lines[7], "NM 0-6");
    for (int i = 0; i < 7; i++) {
        p = d_str(p, " ");
        p = d_str(p, d->names[i][0] ? d->names[i] : "-");
    }
    d_end(p);

    p = d_str(lines[8], "FRAME "); p = d_int(p, (int)(frame % 100000));
    p = d_str(p, " PN "); p = d_int(p, d->pan_ret);
    p = d_str(p, " NS "); p = d_int(p, d->ns_ret);
    p = d_str(p, " FPS "); p = d_end(d_int(p, d->fps));

    surf_text(s, 20, 12, 3, acc, "ARIES PLAY DIAG");
    for (int i = 0; i < NLINES - 1; i++)
        surf_text(s, 16, 56 + i * 31, 2, (i == 5 && d->have_last) ? acc : white, lines[i]);
    surf_text(s, 16, 56 + 8 * 31, 2, dim, lines[8]);
    surf_fill(s, 480 + (int)(frame * 3u % 180u), 56 + 8 * 31, 16, 16, white);

    /* primary/secondary colour bars */
    {
        static const int bars[8][3] = {
            {255,0,0}, {0,255,0}, {0,0,255}, {0,255,255},
            {255,0,255}, {255,255,0}, {255,255,255}, {0,0,0},
        };
        static const char *names = "RGBCMYKW";
        for (int i = 0; i < 8; i++) {
            int x = 10 + i * 85;
            surf_fill(s, x, 352, 80, 100, surf_rgb(s, (u32)bars[i][0], (u32)bars[i][1], (u32)bars[i][2]));
            char c[2] = { names[i], 0 };
            surf_text(s, x + 33, 458, 2, white, c);
        }
    }

    /* gray ramp 0..255 */
    for (int i = 0; i < 16; i++) {
        u32 v = (u32)(i * 17);
        surf_fill(s, i * 45, 496, 45, 36, surf_rgb(s, v, v, v));
    }

    /* y ruler every 80 px; between the lines 8 of the summary lines repeat */
    for (int k = 0; k < 8; k++) {
        int y = 600 + k * 80;
        surf_fill(s, 0, y, 720, 3, dim);
        surf_fill(s, 0, y - 3, 120, 9, acc);
        char ylabel[16];
        p = d_str(ylabel, "Y"); p = d_end(d_int(p, y));
        surf_text(s, 10, y - 36, 2, acc, ylabel);
        surf_text(s, 16, y + 12, 2, white, lines[k]);
    }

    /* right-edge gauge: alternating green/yellow blocks every 20 px, y=0..1279,
     * so a photo shows exactly which screen rows are actually being displayed */
    {
        u32 g1 = surf_rgb(s, 0, 255, 120), g2 = surf_rgb(s, 255, 230, 0);
        for (int i = 0; i < 64; i++)
            surf_fill(s, 702, i * 20, 18, 20, (i & 1) ? g1 : g2);
    }

    surf_text(s, (720 - 21 * 14) / 2, 1226, 2, acc, "TAP / KEY TO PLAY");
}
