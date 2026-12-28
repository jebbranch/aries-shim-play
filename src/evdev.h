/* /dev/input/event0..6 reader: Atmel mXT touchscreen + key devices. */
#ifndef ARIES_EVDEV_H
#define ARIES_EVDEV_H

#include "input.h"

#define EVDEV_COUNT 7

void evdev_init(void);
void evdev_poll(struct input *in);
int evdev_fd(int i);        /* opened fd or negative errno */
long evdev_count(int i);    /* events read from fd i */
long evdev_total(void);
int evdev_last(int *type, int *code, int *value);   /* 1 if any event seen */

#endif
