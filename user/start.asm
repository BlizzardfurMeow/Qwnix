; Qwnix userspace startup.
;
; The kernel enters the program at the ELF entry with ESP pointing at
; the user stack built by proc.c: [ESP] = argc, [ESP+4..] = argv
; pointers, then the argument strings, then a NULL terminator.
;
; _start pulls argc/argv off that stack, calls main(argc, argv) (cdecl),
; and raises SYS_EXIT with main's return value. Written in asm rather
; than C because a C prologue would move ESP before argc could be read.

bits 32
section .text
global _start
extern main

_start:
    mov  eax, [esp]           ; argc
    lea  ecx, [esp + 4]       ; argv pointer array
    push ecx                  ; cdecl: args right to left
    push eax
    call main
    add  esp, 8

    mov  ebx, eax             ; exit status
    mov  eax, 1               ; SYS_EXIT
    int  0x81                 ; syscall vector (0x80 is reserved by Intel)
    ; SYS_EXIT never returns; if it somehow does, spin.
.hang:
    jmp  .hang