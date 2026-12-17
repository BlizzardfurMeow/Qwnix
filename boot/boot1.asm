; Qwnix boot sector (stage 1) - exactly 512 bytes, at LBA 0.
; The BIOS loads it at 0x7C00 with DL = boot drive number.
; It loads stage 2 (3 sectors at LBA 1..3) to 0x8000 and jumps there,
; leaving the boot drive in DL for the stage-2 loader.

org 0x7C00
bits 16

entry:
    cli
    xor ax, ax
    mov ss, ax
    mov sp, 0x7B00          ; stack grows down from 0x7B00

    mov [bootdrv], dl       ; remember the BIOS boot drive

    ; Reset the drive (best effort; ignore errors)
    mov dl, [bootdrv]
    xor ah, ah
    int 0x13

    ; Extended read: 3 sectors from LBA 1 to 0x8000:0x0000
    mov si, dap
    mov ah, 0x42
    mov dl, [bootdrv]
    int 0x13
    jc .hang

    jmp 0x0800:0x0000       ; jump to stage 2 (DL preserved)

.hang:
    cli
    hlt
    jmp .hang

bootdrv: db 0

dap:
    db 0x10                 ; DAP size
    db 0                    ; reserved
    dw 3                    ; sectors to read
    dw 0x0000               ; buffer offset
    dw 0x0800               ; buffer segment  -> 0x8000
    dd 1                    ; LBA low
    dd 0                    ; LBA high

times 510 - ($ - $$) db 0
dw 0xAA55