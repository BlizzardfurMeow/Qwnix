; Qwnix process assembly: int 0x81 syscall stub + ring-3 entry.
;
; When a ring-3 program executes int 0x81, the CPU pushes SS/ESP/EFLAGS/CS/EIP
; (software interrupts push no error code). The stub adds a dummy error code,
; saves the GPRs, calls the C dispatcher, then either irets back into the
; program or - if SYS_EXIT set the exit flag - unwinds to the kernel.
;
; NB: the vector is 0x81, not 0x80. Intel reserves 0x80 as the double-fault
; vector; QEMU's TCG decodes int 0x80 as a far CALL, which corrupts the stack
; before the gate is even dispatched. 0x81 is a normal software interrupt.
;
; proc_enter_ring3(entry, esp) builds the ring-3 iret frame and jumps to the
; program. The saved kernel stack pointer is stashed in proc_return_esp so
; the exit path can return to proc_run.

section .text
extern syscall_dispatch
extern proc_exited

; ------------------------------------------------------------------
; int 0x81 stub
; ------------------------------------------------------------------
global idt_stub_0x80
idt_stub_0x80:
    ; Save ALL registers first (cdecl clobbers EAX/ECX/EDX).
    push eax
    push ebx
    push ecx
    push edx
    push esi
    push edi

    ; cdecl args: edi, esi, edx, ecx, ebx, eax (right-to-left)
    push edi
    push esi
    push edx
    push ecx
    push ebx
    push eax

    call syscall_dispatch
    add esp, 24           ; drop the 6 argument pushes

    ; Store the result into the saved EAX slot.
    ; Stack now: [edi][esi][edx][ecx][ebx][eax] <- esp
    mov [esp + 20], eax

    cmp dword [proc_exited], 0
    jne .exit_path

    ; Restore GPRs
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    pop eax

    iret

.exit_path:
    add esp, 24           ; 6 GPRs
    add esp, 12           ; int frame: EIP/CS/EFLAGS (ring 0) or EIP/CS/EFLAGS/ESP/SS (ring 3)
    jmp proc_exit_path

; ------------------------------------------------------------------
; proc_enter_ring3(entry, esp)
; ------------------------------------------------------------------
global proc_enter_ring3
proc_enter_ring3:
    push ebp
    mov ebp, esp

    mov [proc_return_esp], esp

    ; iret frame: EIP, CS, EFLAGS, ESP, SS (pushed in reverse order).
    ; NB: the order matters - iret pops EIP, CS, EFLAGS, ESP, SS in that
    ; sequence, so the pushes must be SS, ESP, EFLAGS, CS, EIP.
    ; SS and CS must be RPL=3 for the CPU to allow the ring-3 transition.
    ;
    ; cdecl frame: [ebp+4]=return address, [ebp+8]=entry (1st arg),
    ; [ebp+12]=esp (2nd arg).  The EIP slot takes the entry and the ESP
    ; slot takes the user stack pointer.
    push dword 0x2B       ; SS  = user data (0x28 | RPL 3)
    push dword [ebp + 12] ; ESP = user stack (2nd arg)
    push dword 0x202      ; EFLAGS: IF=1, reserved bit 1 set
    push dword 0x23       ; CS  = user code (0x20 | RPL 3)
    push dword [ebp + 8]  ; EIP = entry (1st arg)

    mov ax, 0x28
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    iret

; ------------------------------------------------------------------
; proc_exit_path: unwind to proc_run's caller after SYS_EXIT
; ------------------------------------------------------------------
global proc_exit_path
proc_exit_path:
    mov esp, [proc_return_esp]
    pop ebp
    ret

; Static IDT table: 256 entries. Gate 0x81 -> idt_stub_0x80 (DPL 3) for
; syscalls. All other vectors all-zero.
; Gates are patched at runtime by proc_idt_init() because the stubs are
; above 64 KiB and nasm cannot emit the 16-bit relocation.
section .data
global qwnix_idt
qwnix_idt:
    ; Vectors 0x00 through 0x7F: all-zero (128 * 8 = 1024 bytes)
    times 128 * 8 db 0
    ; Vector 0x80: unused (Intel's reserved double-fault vector)
    times 8 db 0
    ; Vector 0x81: syscall gate placeholder, patched in C
    times 8 db 0
    ; Vectors 0x82 through 0xFF: all-zero (126 * 8 = 1008 bytes)
    times 126 * 8 db 0

section .bss
proc_return_esp: resd 1