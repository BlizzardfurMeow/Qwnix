; Dummy entry symbol so lld treats the libc blob link as a complete
; executable. The blob is never run as a program - cc copies its
; loadable image into every program it compiles - but lld needs an
; entry to lay out sections normally.
global _start
section .text
_start:
    ret