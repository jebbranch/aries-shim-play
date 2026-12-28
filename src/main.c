/*
 * aries-play: PID 1 of a tiny initramfs that replaces Android's ramdisk while
 * keeping the phone's stock Linux 3.4 kernel. Creates device nodes (this
 * kernel has no devtmpfs), unblanks/backs the panel, shows a diagnostic page
 * until the first tap/key, then runs the game.
 */
#include "io.h"
#include "fb.h"
#include "input.h"
#include "game.h"
#include "evdev.h"
#include "diag.h"

struct fb_bitfield { u32 offset, length, msb_right; };

struct fb_var_screeninfo {
    u32 xres, yres, xres_virtual, yres_virtual, xoffset, yoffset;
    u32 bits_per_pixel, grayscale;
    struct fb_bitfield red, green, blue, transp;
    u32 nonstd, activate, height, width, accel_flags;
    u32 pixclock, left_margin, right_margin, upper_margin, lower_margin;
    u32 hsync_len, vsync_len, sync, vmode, rotate, colorspace;
    u32 reserved[4];
};

struct fb_fix_screeninfo {
    char id[16];
    u32 smem_start, smem_len, type, type_aux, visual;
    u16 xpanstep, ypanstep, ywrapstep, pad0;
    u32 line_length, mmio_start, mmio_len, accel;
    u16 reserved[3], pad1;
};

#define FBIOGET_VSCREENINFO 0x4600
#define FBIOGET_FSCREENINFO 0x4602
#define FBIOPAN_DISPLAY 0x4606
#define FBIOBLANK 0x4611

static void make_node(const char *path, int mode, u32 major, u32 minor)
{
    sys_mknod(path, S_IFCHR | mode, devno(major, minor));
}

static void write_file(const char *path, const char *text)
{
    int fd = (int)sys_open(path, O_WRONLY, 0);
    if (fd < 0)
        return;
    sys_write(fd, text, strlen(text));
    sys_close(fd);
}

static void kmsg(const char *text)
{
    int fd = (int)sys_open("/dev/kmsg", O_WRONLY, 0);
    if (fd < 0)
        return;
    sys_write(fd, text, strlen(text));
    sys_close(fd);
}

/* Read up to max-1 bytes of a sysfs file into buf; returns 0 on failure. */
static int read_small(const char *path, char *buf, int max)
{
    int fd = (int)sys_open(path, O_RDONLY, 0);
    if (fd < 0)
        return 0;
    long n = sys_read(fd, buf, (usize)(max - 1));
    sys_close(fd);
    if (n <= 0)
        return 0;
    buf[n] = 0;
    for (int i = 0; i < (int)n; i++) {
        char c = buf[i];
        if (c == '\n' || c == ' ' || c == '\r')
            buf[i] = 0;
        if (buf[i] == 0)
            break;
    }
    return buf[0] != 0;
}

void kmain(void)
{
    /* This kernel is built without CONFIG_DEVTMPFS, so nodes come from here. */
    sys_mkdir("/dev/input", 0755);           /* also present in cpio; belt and braces */
    make_node("/dev/console", 0600, 5, 1);
    make_node("/dev/null", 0666, 1, 3);
    make_node("/dev/kmsg", 0600, 1, 11);
    make_node("/dev/fb0", 0600, 29, 0);
    make_node("/dev/input/event0", 0600, 13, 64);
    make_node("/dev/input/event1", 0600, 13, 65);
    make_node("/dev/input/event2", 0600, 13, 66);
    make_node("/dev/input/event3", 0600, 13, 67);
    make_node("/dev/input/event4", 0600, 13, 68);
    make_node("/dev/input/event5", 0600, 13, 69);
    make_node("/dev/input/event6", 0600, 13, 70);
    kmsg("[aries-play] init running\n");

    /* Panel backlight: main LED class first, then the LM3530 fallback. */
    write_file("/sys/class/leds/lcd-backlight/brightness", "255\n");
    write_file("/sys/class/leds/lm3530-backlight/brightness", "127\n");

    int fb = (int)sys_open("/dev/fb0", O_RDWR, 0);
    if (fb < 0)
        halt_forever();

    struct fb_var_screeninfo var;
    struct fb_fix_screeninfo fix;
    memset(&var, 0, sizeof var);
    memset(&fix, 0, sizeof fix);
    if (sys_ioctl(fb, FBIOGET_VSCREENINFO, &var) < 0)
        halt_forever();
    if (sys_ioctl(fb, FBIOGET_FSCREENINFO, &fix) < 0)
        halt_forever();

    u32 stride = fix.line_length / 4;
    if (stride == 0)
        stride = var.xres_virtual ? var.xres_virtual : var.xres;
    u32 rows = var.yres_virtual ? var.yres_virtual : var.yres;
    u32 line = fix.line_length ? fix.line_length : var.xres * 4;
    u32 map_len = (line * rows + 4095u) & ~4095u;

    long mem = sys_mmap2(NULL, map_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    if ((u32)mem >= 0xfffff000u)
        halt_forever();

    /* v3 tried FBIOBLANK(POWERDOWN)+UNBLANK and a per-frame FBIOPAN_DISPLAY here:
     * that blacked the panel (backlight/pipe not restored, or pan blocked). Back
     * to the v2 sequence that displayed: single unblank + single pan to buffer 0. */
    sys_ioctl(fb, FBIOBLANK, NULL);           /* FB_BLANK_UNBLANK */
    write_file("/sys/class/leds/lcd-backlight/brightness", "255\n");
    var.xoffset = 0;
    var.yoffset = 0;
    sys_ioctl(fb, FBIOPAN_DISPLAY, &var);     /* make buffer 0 the visible one */

    struct surface s;
    s.px = (u32 *)mem;
    s.w = (int)var.xres;
    s.h = (int)var.yres;
    s.stride = stride;
    /* The driver reports r24/g16/b8 (see diag CLR line) but the MDP scans out
     * RGBX with red in bits 0..7: colour bars proved G(0x00FF0000)->blue,
     * B(0x0000FF00)->green, R(0xFF000000)->black. Hard-code the real layout. */
    s.roff = 0;
    s.goff = 8;
    s.boff = 16;
    s.rlen = 8;
    s.glen = 8;
    s.blen = 8;

    static struct palette pal;
    static struct game g;
    palette_init(&pal, &s);
    game_init(&g, &pal);
    struct input in;
    input_init(&in);
    evdev_init();

    static struct diag_info d;
    d.xres = (int)var.xres; d.yres = (int)var.yres;
    d.xres_virtual = (int)var.xres_virtual; d.yres_virtual = (int)var.yres_virtual;
    d.bpp = (int)var.bits_per_pixel;
    d.roff = (int)var.red.offset; d.rlen = (int)var.red.length;
    d.goff = (int)var.green.offset; d.glen = (int)var.green.length;
    d.boff = (int)var.blue.offset; d.blen = (int)var.blue.length;
    d.toff = (int)var.transp.offset; d.tlen = (int)var.transp.length;
    d.line_length = (int)fix.line_length;
    d.smem_len = (int)fix.smem_len;
    d.visual = (int)fix.visual;
    for (int i = 0; i < EVDEV_COUNT; i++) {
        d.evfd[i] = evdev_fd(i);
        d.names[i][0] = 0;
    }

    /* /sys for the input device names shown on the diagnostic page. */
    sys_mount("sysfs", "/sys", "sysfs", 0, NULL);
    {
        char path[] = "/sys/class/input/event0/device/name";
        char tmp[8];
        for (int i = 0; i < EVDEV_COUNT; i++) {
            path[22] = (char)('0' + i);      /* "/sys/class/input/event0/..." */

            if (read_small(path, tmp, 6)) {
                for (int k = 0; k < 5; k++)
                    d.names[i][k] = tmp[k] ? tmp[k] : 0;
                d.names[i][5] = 0;
            }
        }
    }

    int diag_mode = 1;
    unsigned frame = 0;
    int last_pan = -777, last_ns = -777, led_state = -1;
    int fps = 0;
    u32 fps_t0 = now_us();
    u32 fps_frames = 0;
    u32 deadline = now_us();
    u32 *vram = (u32 *)mem;
    u32 rows_per_buf = (u32)s.h;                 /* 1280; yres_virtual = 3 * yres */

    /* Triple-buffered flip (buffer k at yoffset k*1280) + FBIOPAN_DISPLAY every
     * frame; paced to an absolute 60 Hz schedule, with the red LED blinking
     * every 16 frames as a display-independent heartbeat. */
    for (;;) {
        evdev_poll(&in);
        d.evtotal = evdev_total();
        d.have_last = evdev_last(&d.last_type, &d.last_code, &d.last_value);
        for (int i = 0; i < EVDEV_COUNT; i++)
            d.evcount[i] = (int)evdev_count(i);
        d.pan_ret = last_pan;
        d.ns_ret = last_ns;
        d.fps = fps;

        u32 buf = frame % 3u;
        s.px = vram + buf * rows_per_buf * (u32)s.stride;
        if (diag_mode) {
            diag_draw(&d, &s, &in, frame);
            if (in.tap || in.key_left || in.key_right || in.keys) {
                diag_mode = 0;              /* first input leaves the diag page */
                in.tap = 0;
                in.touch_moved = 0;
                in.keys = 0;
            }
        } else {
            game_update(&g, &in);
            in.tap = 0;
            in.touch_moved = 0;
            in.keys = 0;
            if (g.quit_request) {
                /* Pause menu MENU -> reboot. The RAM-only session ends and the
                 * bootloader boots the untouched Android system. */
                sys_reboot((int)0xfee1deadu, 672274793, 0x01234567u, NULL);
                halt_forever();
            }
            game_draw(&g, &s);
        }

        var.xoffset = 0;
        var.yoffset = buf * rows_per_buf;
        last_pan = (int)sys_ioctl(fb, FBIOPAN_DISPLAY, &var);

        int want = (int)((frame >> 4) & 1u);
        if (want != led_state) {
            led_state = want;
            write_file("/sys/class/leds/red/brightness", want ? "255\n" : "0\n");
        }

        /* fps over ~0.5 s, then wait for the next 60 Hz slot */
        u32 now = now_us();
        fps_frames++;
        if ((u32)(now - fps_t0) >= 500000u) {
            u32 el = (u32)(now - fps_t0);
            fps = (int)(fps_frames * 1000000u / el);
            fps_t0 = now;
            fps_frames = 0;
        }
        deadline += 16667u;
        if ((s32)(deadline - now) < -16667)
            deadline = now + 16667u;         /* fell behind: resync */
        s32 remain = (s32)(deadline - now);
        if (remain > 1500) {
            u32 req[2];
            req[0] = 0;
            req[1] = (u32)remain * 1000u;
            last_ns = (int)sys_nanosleep(req);
        } else {
            last_ns = 0;
            while ((s32)(deadline - now_us()) > 0) {
                /* sub-1.5 ms busy wait (none when pan already blocks on vsync) */
            }
        }
        frame++;
    }
}
