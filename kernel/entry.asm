; Qwnix kernel entry - the stage-2 loader jumps here (linked at
; 0x10000). Sets up the kernel stack and calls kmain.

section .bss align=16
global kernel_stack_top
kernel_stack_top: resd 1      ; filled in by kernel_start before kmain
stack_bottom:
    resb 16384                ; 16 KiB kernel stack. The kernel now uses
                              ; far more .bss (embedded ELF blobs, fs
                              ; buffers, console pipes), and the old 32 KiB
                              ; stack pushed stack_top past __bss_end -
                              ; the first deep call would clobber .bss.
                              ; kernel_start sets ESP to stack_top right
                              ; after zeroing .bss.
stack_top:

; .text.entry is matched first by linker.ld, so kernel_start lands at
; the very beginning of the image (0x10000) - exactly where the stage-2
; loader jumps to.
section .text.entry
global kernel_start
extern kmain
extern __bss_start
extern __bss_end

kernel_start:
    ; The stage-2 loader copies only file-backed sections; .bss (all
    ; globals, buffers and the kernel stack itself) holds leftover
    ; boot-loader garbage until we zero it here.
    cld
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    shr ecx, 2              ; dword count
    xor eax, eax
    rep stosd
    mov esp, stack_top
    mov [kernel_stack_top], esp

    call kmain

.hang:
    cli
    hlt
    jmp .hang