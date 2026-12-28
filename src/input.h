/* Input state shared by the evdev reader (device) and the preview harness (host). */
#ifndef ARIES_INPUT_H
#define ARIES_INPUT_H

/* one-shot capacitive/system key presses (set on press edge, cleared by caller) */
#define KEYBIT_HOME 1u
#define KEYBIT_MENU 2u
#define KEYBIT_BACK 4u
#define KEYBIT_POWER 8u

struct input {
    int touch_x, touch_y;   /* last finger position in screen pixels */
    int touching;           /* a finger is currently down */
    int touch_moved;        /* X/Y arrived this frame (one-shot, cleared by caller) */
    int tap;                /* new touch-down this frame (one-shot) */
    int key_left, key_right;
    unsigned keys;          /* KEYBIT_* pressed this frame (one-shot) */
};

static inline void input_init(struct input *in)
{
    in->touch_x = 0; in->touch_y = 0; in->touching = 0; in->touch_moved = 0;
    in->tap = 0; in->key_left = 0; in->key_right = 0; in->keys = 0;
}

#endif
