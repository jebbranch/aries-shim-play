#include "fb.h"
#include "font.h"

u32 surf_rgb(const struct surface *s, u32 r, u32 g, u32 b)
{
    u32 c = 0;
    if (s->rlen) c |= ((r >> (8 - s->rlen)) & ((1u << s->rlen) - 1u)) << s->roff;
    if (s->glen) c |= ((g >> (8 - s->glen)) & ((1u << s->glen) - 1u)) << s->goff;
    if (s->blen) c |= ((b >> (8 - s->blen)) & ((1u << s->blen) - 1u)) << s->boff;
    return c;
}

void surf_clear(struct surface *s, u32 color)
{
    for (int y = 0; y < s->h; y++) {
        u32 *p = s->px + (u32)y * s->stride;
        for (int x = 0; x < s->w; x++)
            p[x] = color;
    }
}

void surf_fill(struct surface *s, int x, int y, int w, int h, u32 color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > s->w) w = s->w - x;
    if (y + h > s->h) h = s->h - y;
    if (w <= 0 || h <= 0)
        return;
    for (int row = 0; row < h; row++) {
        u32 *p = s->px + (u32)(y + row) * s->stride + (u32)x;
        for (int col = 0; col < w; col++)
            p[col] = color;
    }
}

int text_width(const char *str, int scale)
{
    int n = 0;
    while (str[n])
        n++;
    return n * FONT_W * scale;
}

void surf_text(struct surface *s, int x, int y, int scale, u32 color, const char *str)
{
    for (; *str; str++, x += FONT_W * scale) {
        int code = (unsigned char)*str;
        if (code < FONT_FIRST || code > FONT_LAST)
            continue;
        const unsigned char *glyph = font_glyphs[code - FONT_FIRST];
        for (int row = 0; row < FONT_H; row++) {
            u32 bits = glyph[row];
            for (int col = 0; col < FONT_W; col++) {
                if (bits & (1u << (FONT_W - 1 - col)))
                    surf_fill(s, x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}
