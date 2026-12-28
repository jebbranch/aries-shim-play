/* Raw ARM EABI syscalls (r7 = number, svc #0). No libc, no errno. */
#ifndef ARIES_IO_H
#define ARIES_IO_H

#include "types.h"

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_NONBLOCK 0x800

#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1

#define S_IFCHR 0020000
#define S_IFREG 0100000
#define S_IFDIR 0040000

static inline long sys_call(long n, long a, long b, long c, long d, long e, long f)
{
    register long r7 __asm__("r7") = n;
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r3 __asm__("r3") = d;
    register long r4 __asm__("r4") = e;
    register long r5 __asm__("r5") = f;
    __asm__ volatile("svc #0"
                     : "+r"(r0)
                     : "r"(r7), "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5)
                     : "memory");
    return r0;
}

static inline long sys_write(int fd, const void *buf, usize n)
{ return sys_call(4, fd, (long)buf, (long)n, 0, 0, 0); }

static inline long sys_read(int fd, void *buf, usize n)
{ return sys_call(3, fd, (long)buf, (long)n, 0, 0, 0); }

static inline long sys_open(const char *path, int flags, int mode)
{ return sys_call(5, (long)path, flags, mode, 0, 0, 0); }

static inline long sys_close(int fd)
{ return sys_call(6, fd, 0, 0, 0, 0, 0); }

static inline long sys_ioctl(int fd, unsigned long req, void *arg)
{ return sys_call(54, fd, (long)req, (long)arg, 0, 0, 0); }

static inline long sys_mmap2(void *addr, usize len, int prot, int flags, int fd, usize pgoff)
{ return sys_call(192, (long)addr, (long)len, prot, flags, fd, (long)pgoff); }

static inline long sys_mkdir(const char *path, int mode)
{ return sys_call(39, (long)path, mode, 0, 0, 0, 0); }

static inline long sys_mknod(const char *path, int mode, u32 dev)
{ return sys_call(14, (long)path, mode, (long)dev, 0, 0, 0); }

static inline long sys_mount(const char *src, const char *tgt, const char *fstype,
                             unsigned long flags, const void *data)
{ return sys_call(21, (long)src, (long)tgt, (long)fstype, (long)flags, (long)data, 0); }

struct aries_timeval { u32 sec, usec; };

static inline long sys_gettimeofday(struct aries_timeval *tv, void *tz)
{ return sys_call(78, (long)tv, (long)tz, 0, 0, 0, 0); }

/* Microseconds since epoch, truncated to 32 bits: only use differences. */
static inline u32 now_us(void)
{
    struct aries_timeval tv;
    sys_gettimeofday(&tv, NULL);
    return tv.sec * 1000000u + tv.usec;
}

static inline long sys_reboot(int magic1, int magic2, unsigned int cmd, void *arg)
{ return sys_call(88, magic1, magic2, (long)cmd, (long)arg, 0, 0); }

static inline long sys_nanosleep(const u32 *req)
{ return sys_call(162, (long)req, 0, 0, 0, 0, 0); }

static inline void sys_exit(int code)
{ sys_call(248, code, 0, 0, 0, 0, 0); for (;;) { } }

/* 8-bit-major/minor encoding accepted by the mknod syscall. */
static inline u32 devno(u32 major, u32 minor)
{ return (major << 8) | (minor & 0xffu); }

static inline void halt_forever(void)
{
    for (;;)
        __asm__ volatile("wfe");
}

#endif
