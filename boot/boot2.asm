; Qwnix stage 2 loader - loaded at 0x8000 (3 sectors), runs in
; real mode with DL = boot drive (preserved by stage 1).
;
; Loads the kernel (up to 1020 sectors at LBA 4..1023) to 0x10000,
; enables A20, builds a flat GDT, switches to protected mode and
; jumps to the kernel entry point (kernel_start, linked at 0x10000).

org 0x8000
bits 16

KERNEL_BASE   equ 0x10000
KERNEL_LBA    equ 4
KERNEL_SECTS  equ 1020        ; kernel region: LBA 4..1023 (510 KiB).
                              ; The kernel image is ~557 sectors even with
                              ; the embedded ELF blobs; mkimage.py enforces
                              ; the same 1020-sector limit. NEVER grow this
                              ; window past the first megabyte: the load runs
                              ; in real mode with A20 still OFF (it is enabled
                              ; below, after the load), so buffer segments past
                              ; 0x1000 wrap into low memory - chunk 31 would
                              ; land on 0x8000 and overwrite this loader
                              ; mid-load, producing a #UD storm and a hang.

stage2:
    cli
    xor ax, ax
    mov ds, ax              ; absolute addressing from 0 (spec says the
                            ; BIOS already sets DS=0; be explicit)
    mov [bootdrv], dl
    mov [0x500], dl         ; expose the boot drive to the kernel's
                            ; BIOS disk layer (kernel/disk.c)

    xor ax, ax
    mov ss, ax
    mov sp, 0x7A00          ; stack below the boot areas

    ; ---- load the kernel in <=64-sector chunks ----
    mov word [load_lba], KERNEL_LBA
    mov word [load_seg], KERNEL_BASE >> 4      ; 0x1000
    mov word [remaining], KERNEL_SECTS

.load_loop:
    mov ax, [remaining]
    mov [chunk], ax
    cmp ax, 64
    jbe .chunk_ok
    mov word [chunk], 64
.chunk_ok:
    mov si, kdap
    mov ax, [chunk]
    mov [kdap+2], ax        ; sector count
    mov ax, [load_seg]
    mov [kdap+6], ax        ; buffer segment (offset stays 0)
    mov ax, [load_lba]
    mov [kdap+8], ax        ; LBA low
    mov word [kdap+10], 0   ; LBA high

    mov ah, 0x42
    mov dl, [bootdrv]
    int 0x13
    jc .hang

    mov ax, [load_lba]
    add ax, [chunk]
    mov [load_lba], ax
    mov ax, [load_seg]
    mov bx, [chunk]
    shl bx, 5               ; chunk sectors * 32 = segment advance
    add ax, bx
    mov [load_seg], ax
    mov ax, [remaining]
    sub ax, [chunk]
    mov [remaining], ax
    jnz .load_loop

    ; ---- enable A20 via the system control port A ----
    in al, 0x92
    or al, 0x02
    out 0x92, al

    ; ---- mask all PIC interrupts (IRQ 0..15) ----
    ; The BIOS leaves the master PIC enabled and IRQ0 (the PIT timer)
    ; fires ~18 times a second. Once the kernel enables interrupts, every
    ; timer tick becomes a hardware interrupt the kernel has no handler
    ; for, and the storm starves everything else (the shell prompt never
    ; gets to run). Masking here means the kernel only ever sees the
    ; interrupts it deliberately unmasks. The slave sits behind a masked
    ; master IRQ2 line, so it stays hidden and its mask needs no unhook.
    mov al, 0xFF
    out 0x21, al             ; master PIC: mask all
    mov al, 0xFF
    out 0xA1, al             ; slave PIC: mask all

    ; ---- load GDT and enter protected mode ----
    lgdt [gdt_ptr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    ; Point DS/ES/SS at the data descriptor; the kernel sets up its
    ; own stack immediately in kernel_start.
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7000

    db 0x66, 0xEA           ; jmp far off32:sel16 -> kernel entry
    dd KERNEL_BASE
    dw 0x08

.hang:
    cli
    hlt
    jmp .hang

bootdrv:  db 0
load_lba: dw 0
load_seg: dw 0
remaining: dw 0
chunk:    dw 0

kdap:
    db 0x10                 ; DAP size
    db 0                    ; reserved
    dw 0                    ; patched: sector count
    dw 0x0000               ; buffer offset (always 0)
    dw 0                    ; patched: buffer segment
    dw 0                    ; patched: LBA low
    dw 0                    ; LBA high (always 0)

gdt_start:
    dq 0                    ; null descriptor
    ; code segment: base 0, limit 4 GiB, 32-bit
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 0x9A                 ; present, ring 0, code/exec-read
    db 0xCF                 ; 32-bit, 4 KiB granularity
    db 0x00
    ; data segment: base 0, limit 4 GiB, 32-bit
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 0x92                 ; present, ring 0, data/read-write
    db 0xCF
    db 0x00
    ; 16-bit code segment: base 0, limit 64 KiB, 16-bit (D=0).
    ; The kernel's real-mode trampoline far-jumps through THIS selector
    ; when dropping to real mode: loading a descriptor with D=0 refreshes
    ; the CPU's (and QEMU's) instruction-decode flag to 16-bit, so the
    ; stub below 64 KiB executes as real-mode code. Without it the stale
    ; 32-bit descriptor cache makes the CPU decode the stub as 32-bit.
    dw 0xFFFF               ; limit 0xFFFF (byte granularity)
    dw 0x0000
    db 0x00
    db 0x9A                 ; present, ring 0, code/exec-read, D=0
    db 0x00                 ; 16-bit, byte granularity
    db 0x00
gdt_end:

gdt_ptr:
    dw gdt_end - gdt_start - 1
    dd gdt_start

times 1536 - ($ - $$) db 0