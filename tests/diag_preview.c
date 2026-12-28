/* Host preview of the diagnostic page with the values the device is expected
 * to report (720x1280, RGBX 0/8/16, stride 736...). */
#include <stdio.h>
#include <stdlib.h>

#include "../src/fb.h"
#include "../src/input.h"
#include "../src/diag.h"

static u32 buffer[720 * 1280];

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "out/preview/diag.ppm";
    struct surface s = { buffer, 720, 1280, 720, 0, 8, 16, 8, 8, 8 };
    struct input in;
    input_init(&in);
    in.touch_x = 312; in.touch_y = 845;

    struct diag_info d;
    d.xres = 720; d.yres = 1280; d.xres_virtual = 720; d.yres_virtual = 3840; d.bpp = 32;
    d.roff = 0; d.rlen = 8; d.goff = 8; d.glen = 8; d.boff = 16; d.blen = 8;
    d.toff = 24; d.tlen = 8;
    d.line_length = 2944; d.smem_len = 11304960; d.visual = 2;
    static const char *nm[7] = { "pmic8", "senso", "senso", "apq80", "apq80", "h2w", "gpio-" };
    for (int i = 0; i < 7; i++) {
        d.evfd[i] = 3 + i; d.evcount[i] = (i == 2) ? 12 : 0;
        for (int k = 0; k < 6; k++) d.names[i][k] = nm[i][k];
    }
    d.evtotal = 12;
    d.have_last = 1; d.last_type = 3; d.last_code = 0x39; d.last_value = 0;
    d.pan_ret = 0; d.ns_ret = 0; d.fps = 60;

    diag_draw(&d, &s, &in, 1234);

    FILE *f = fopen(out, "wb");
    if (!f) { perror(out); return 1; }
    fprintf(f, "P6\n720 1280\n255\n");
    for (int i = 0; i < 720 * 1280; i++) {
        u32 c = buffer[i];
        unsigned char rgb[3] = { (unsigned char)(c & 0xff), (unsigned char)((c >> 8) & 0xff),
                                 (unsigned char)((c >> 16) & 0xff) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
