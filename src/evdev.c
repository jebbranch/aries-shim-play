#include "io.h"
#include "input.h"
#include "game.h"
#include "evdev.h"

#define EV_KEY 1
#define EV_ABS 3
#define ABS_X 0x00
#define ABS_Y 0x01
#define ABS_MT_SLOT 0x2f
#define ABS_MT_POSITION_X 0x35
#define ABS_MT_POSITION_Y 0x36
#define ABS_MT_TRACKING_ID 0x39
#define BTN_TOUCH 330
#define KEY_HOME 102
#define KEY_VOLUMEDOWN 114
#define KEY_VOLUMEUP 115
#define KEY_POWER 116
#define KEY_BACK 158
#define KEY_MENU 139

/* struct input_event is 16 bytes on 32-bit ARM (two 32-bit timeval fields). */
struct input_event {
    u32 sec, usec;
    u16 type, code;
    s32 value;
};

static int fds[EVDEV_COUNT];
static long counts[EVDEV_COUNT];
static long total_events;
static int have_last, last_type, last_code, last_value;
static int cur_slot;

int evdev_fd(int i)
{
    return (i >= 0 && i < EVDEV_COUNT) ? fds[i] : -1;
}

long evdev_count(int i)
{
    return (i >= 0 && i < EVDEV_COUNT) ? counts[i] : 0;
}

long evdev_total(void)
{
    return total_events;
}

int evdev_last(int *type, int *code, int *value)
{
    if (!have_last)
        return 0;
    *type = last_type;
    *code = last_code;
    *value = last_value;
    return 1;
}

void evdev_init(void)
{
    char path[] = "/dev/input/event0";
    for (int i = 0; i < EVDEV_COUNT; i++) {
        path[16] = (char)('0' + i);
        fds[i] = (int)sys_open(path, O_RDONLY | O_NONBLOCK, 0);
    }
    cur_slot = 0;
}

static int scale_x(int v)
{
    int x = v * GAME_W / 1100;
    if (x < 0) x = 0;
    if (x >= GAME_W) x = GAME_W - 1;
    return x;
}

static int scale_y(int v)
{
    int y = v * GAME_H / 1900;
    if (y < 0) y = 0;
    if (y >= GAME_H) y = GAME_H - 1;
    return y;
}

static void feed(struct input *in, const struct input_event *ev)
{
    total_events++;
    have_last = 1;
    last_type = ev->type;
    last_code = ev->code;
    last_value = ev->value;

    if (ev->type == EV_ABS) {
        if (ev->code == ABS_MT_SLOT) {
            cur_slot = ev->value;
        } else if (cur_slot == 0) {
            if (ev->code == ABS_MT_POSITION_X || ev->code == ABS_X) {
                in->touch_x = scale_x(ev->value);
                in->touch_moved = 1;
            } else if (ev->code == ABS_MT_POSITION_Y || ev->code == ABS_Y) {
                in->touch_y = scale_y(ev->value);
            } else if (ev->code == ABS_MT_TRACKING_ID) {
                if (ev->value >= 0) {
                    if (!in->touching)
                        in->tap = 1;
                    in->touching = 1;
                } else {
                    in->touching = 0;
                }
            }
        }
    } else if (ev->type == EV_KEY) {
        if (ev->code == KEY_VOLUMEUP) {
            in->key_right = ev->value != 0;
        } else if (ev->code == KEY_VOLUMEDOWN) {
            in->key_left = ev->value != 0;
        } else if (ev->code == BTN_TOUCH) {
            if (ev->value != 0) {
                if (!in->touching)
                    in->tap = 1;
                in->touching = 1;
            } else {
                in->touching = 0;
            }
        } else if (ev->value) {
            if (ev->code == KEY_HOME)
                in->keys |= KEYBIT_HOME;
            else if (ev->code == KEY_MENU)
                in->keys |= KEYBIT_MENU;
            else if (ev->code == KEY_BACK)
                in->keys |= KEYBIT_BACK;
            else if (ev->code == KEY_POWER)
                in->keys |= KEYBIT_POWER;
            else
                in->tap = 1;
        }
    }
}

void evdev_poll(struct input *in)
{
    struct input_event buf[32];
    for (int i = 0; i < EVDEV_COUNT; i++) {
        if (fds[i] < 0)
            continue;
        for (;;) {
            long n = sys_read(fds[i], buf, sizeof buf);
            if (n <= 0)
                break;
            long got = n / (long)sizeof(struct input_event);
            counts[i] += got;
            for (long k = 0; k < got; k++)
                feed(in, &buf[k]);
        }
    }
}
