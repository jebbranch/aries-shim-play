/* Basic freestanding types shared by host preview and on-device code. */
#ifndef ARIES_TYPES_H
#define ARIES_TYPES_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef signed short s16;
typedef signed int s32;
typedef unsigned int usize;

#ifndef NULL
#define NULL ((void *)0)
#endif

/* Provided by util.c on device (the host preview uses libc's versions). */
#ifdef ARIES_FREESTANDING
void *memcpy(void *dst, const void *src, usize n);
void *memset(void *dst, int c, usize n);
usize strlen(const char *s);
#endif

#endif
