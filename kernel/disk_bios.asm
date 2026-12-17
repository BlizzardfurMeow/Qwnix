; Qwnix BIOS int 13h trampoline.
;
; Real-mode BIOS handlers cannot run through a protected-mode IDT gate
; (their segment loads would be reinterpreted as selectors, their IRET
; would pop the wrong frame). So disk_bios_call() does the classic
; full excursion: save state, far jump into a 16-bit stub through a
; 16-bit code descriptor, let the stub clear CR0.PE and execute int
; 13h / int 15h against the normal real-mode IVT, then set PE again
; and far jump back to 32-bit code. This is the same CR0 pattern
; boot2.asm uses to enter protected mode in the first place.
;
; The decoding subtlety (proven empirically in QEMU): the CPU keeps
; decoding already-fetched instructions in the mode that was active
; when they were fetched, and loading a NULL CS does not refresh the
; 32-bit decode flag. So the jump into the stub goes through a real
; 16-bit code descriptor (selector 0x18 in boot2.asm's GDT, D=0)
; while still in protected mode: the D=0 load refreshes the decode
; flag, and the stub's bytes below 64 KiB then execute as real-mode
; code. CR0.PE is cleared by the stub itself - it must stay in
; protected mode until the decode mode is safe to switch, and the
; segment registers must stay valid (a null segment load in protected
; mode would #GP).
;
; Low-memory layout (conventional memory, all below 64 KiB):
;   0x500  boot drive number (saved by boot2.asm)
;   0x501  interrupt vector for the stub: 0x13 (disk) or 0x15 (EDD)
;   0x502  saved EFLAGS      0x506  saved SS       0x508  saved ESP
;   0x50C  saved DS          0x50E  saved ES
;   0x510  input box: AX BX CX DX SI DI BP (7 words, 0x510..0x51D)
;   0x520  output: AX        0x522  output: FLAGS  (CF set = error)
;   0x524  output: DX        0x526  output: CX     0x528  output: BX
;   0x530  Disk Address Packet (16 bytes) for the AH=42h services
;   0x5800 CHS bounce buffer (512 bytes) - ES:BX cannot reach above
;          64 KiB, and the stub fixes ES = 0, so the CHS paths in
;          kernel/disk.c bounce each sector through here.
;   0x6000 copy of the 16-bit stub
;   0x7A00 scratch stack top (grows downward). This reuses the stack
;         area boot2 used while loading the kernel; ~6.5 KiB before it
;         could ever reach the stub at 0x6000, far more than any BIOS
;         disk service needs.

; Address the 16-bit stub is copied to and executed from (mirrors
; STUB_ADDR in kernel/disk.c). The stub's own branches must target
; RUN-TIME addresses, so they compute them from this.
STUB_BASE   equ 0x6000

section .text
bits 32
global disk_bios_call
global stub16_start
global stub16_end

disk_bios_call:
    ; preserve callee-saved registers across the real-mode excursion:
    ; the BIOS call clobbers every general-purpose register
    push ebx
    push esi
    push edi
    push ebp

    pushfd
    pop  eax
    mov  [0x502], eax        ; save EFLAGS
    cli                      ; no interrupts during a real-mode excursion
    mov  ax, ss
    mov  [0x506], ax
    mov  eax, esp
    mov  [0x508], eax
    mov  ax, ds
    mov  [0x50C], ax
    mov  ax, es
    mov  [0x50E], ax

    ; ---- drop into real mode ----
    ; Far jump to the real-mode stub THROUGH THE 16-BIT CODE DESCRIPTOR
    ; (selector 0x18 in boot2.asm's GDT: base 0, limit 64 KiB, D=0).
    ; Loading a descriptor with D=0 refreshes the instruction-decode
    ; flag to 16-bit, so the stub below 64 KiB executes as real-mode
    ; code. QEMU (like the classic prefetch behaviour) still decodes
    ; this very jmp in the pre-switch 32-bit mode, so it must be the
    ; off32:sel16 form - which is what `db 0xEA / dd / dw` gives.
    ; CR0.PE is cleared by the stub itself, once it runs 16-bit code:
    ; the segment registers must stay valid until PE is actually clear,
    ; because loading a null segment in protected mode would #GP.
    db   0xEA
    dd   STUB_BASE           ; stub entry point (descriptor base = 0)
    dw   0x0018              ; 16-bit code selector

; ---- return path: reached by a far jmp from the 16-bit stub ----
bits 32
stub32_back:
    mov  ax, [0x50C]
    mov  ds, ax
    mov  ax, [0x50E]
    mov  es, ax
    mov  ax, [0x506]
    mov  ss, ax
    mov  esp, [0x508]
    push dword [0x502]
    popfd                    ; restore EFLAGS (re-enables interrupts)
    pop  ebp
    pop  edi
    pop  esi
    pop  ebx
    ret

; ---- 16-bit stub: copied to 0x6000 by disk_init(), executed in
; ---- real mode (PE = 0, all segment bases 0) ----
bits 16
stub16_start:
    ; ---- clear CR0.PE: real mode starts here ----
    ; Control-register moves are always 32-bit regardless of the
    ; operand size; `and al, 0xFE` is an 8-bit op that decodes
    ; identically in 16- and 32-bit mode and clears exactly CR0.PE,
    ; leaving the rest of CR0 untouched. PE is cleared BEFORE the
    ; segment loads below because a null segment load in protected
    ; mode would #GP.
    mov  eax, cr0
    and  al, 0xFE
    mov  cr0, eax
    ; Real mode now bases instruction fetches on CS << 4, and CS is
    ; still 0x18 from the descriptor load. Re-point CS:IP with a
    ; null-selector far jmp so fetches become absolute again (this
    ; jmp decodes as off16:seg16 - the decode flag is already 16-bit
    ; thanks to the D=0 descriptor, so the RM form is what runs).
    db   0xEA
    dw   .rm_entry - stub16_start + STUB_BASE
    dw   0x0000              ; null selector -> base 0
.rm_entry:
    cld                      ; DF must be clear for the BIOS services
                             ; (some buffer-copy paths assume DF = 0;
                             ; kernel code may have left it set)
    xor  ax, ax
    mov  ds, ax              ; the stale PM selectors would be
    mov  es, ax              ; reinterpreted as bases (sel << 4)
    mov  ss, ax
    mov  sp, 0x7A00          ; scratch stack, grows away from the stub

    mov  ax, [0x510]
    mov  bx, [0x512]
    mov  cx, [0x514]
    mov  dx, [0x516]
    mov  si, [0x518]
    mov  di, [0x51A]
    mov  bp, [0x51C]
    mov  al, [0x501]         ; interrupt vector: 0x13 (disk) or 0x15 (EDD)
    cmp  al, 0x15
    je   .use15
    mov  ax, [0x510]         ; restore AX: AH=02h/03h read the sector count
                             ; from AL, which the vector load above just
                             ; clobbered to 0x13 (= 19 sectors!). Without
                             ; this every CHS write spills 19 sectors from
                             ; the 512-byte bounce buffer into whatever
                             ; follows it in memory.
    int  0x13
    jmp  .done
.use15:
    int  0x15
.done:
    mov  [0x520], ax         ; result AX
    mov  [0x524], dx
    mov  [0x526], cx
    mov  [0x528], bx
    pushf                    ; 16-bit mode: pushes the 16-bit FLAGS
    pop  ax
    mov  [0x522], ax         ; result FLAGS (CF = error)

    ; ---- back into protected mode ----
.back:
    mov  eax, cr0
    or   al, 1               ; set PE (8-bit op: decodes identically
                             ;  in either mode, like `and al` above)
    mov  cr0, eax
    db   0x66, 0xEA          ; off32:sel16 far jmp -> 32-bit code
    dd   stub32_back
    dw   0x0008              ; 32-bit code descriptor (D=1): refreshes the
                             ; CPU to 32-bit decode so stub32_back executes
                             ; as 32-bit code. (Selector 0x18 is D=0/16-bit
                             ; and would keep 16-bit decode at the target,
                             ; mis-decoding its 32-bit instructions.)
stub16_end: