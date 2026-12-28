/* Portable 32-bpp framebuffer drawing (no syscalls; host-preview friendly). */
#ifndef ARIES_FB_H
#define ARIES_FB_H

#include "types.h"

struct surface {
    u32 *px;
    int w, h;          /* visible resolution */
    u32 stride;        /* pixels per line (>= w) */
    u8 roff, goff, boff;
    u8 rlen, glen, blen;
};

u32 surf_rgb(const struct surface *s, u32 r, u32 g, u32 b);
void surf_clear(struct surface *s, u32 color);
void surf_fill(struct surface *s, int x, int y, int w, int h, u32 color);
void surf_text(struct surface *s, int x, int y, int scale, u32 color, const char *str);
int text_width(const char *str, int scale);

#endif
