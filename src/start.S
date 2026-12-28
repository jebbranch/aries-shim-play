/* Entry point for the device `init` (PID 1) of aries-play. Raw ARM32, no libc. */
        .syntax unified
        .arm
        .section .text.start, "ax"
        .global _start
        .type _start, %function
_start:
        ldr     sp, =stack_top
        bl      kmain
1:      b       1b
        .ltorg

        .section .bss
        .balign 16
        .space  0x8000
stack_top:
