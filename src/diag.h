/* Boot-time diagnostic screen: shows fb var/fix values, open fds, event counters,
 * primary colour bars, gray ramp and a y ruler so a photo says exactly what the
 * panel shows. Any tap/key leaves it for the game. Portable (host previewable). */
#ifndef ARIES_DIAG_H
#define ARIES_DIAG_H

#include "types.h"
#include "fb.h"
#include "input.h"

struct diag_info {
    int xres, yres, xres_virtual, yres_virtual, bpp;
    int roff, rlen, goff, glen, boff, blen, toff, tlen;
    int line_length, smem_len, visual;
    int evfd[7];
    int evcount[7];
    char names[7][8];          /* first 5 chars of /sys/class/input/eventN/device/name, "-" if absent */
    long evtotal;
    int have_last, last_type, last_code, last_value;
    int pan_ret, ns_ret;       /* last FBIOPAN_DISPLAY / nanosleep return codes */
    int fps;                   /* measured frames per second */
};

void diag_draw(const struct diag_info *d, struct surface *s, const struct input *in, unsigned frame);

#endif
