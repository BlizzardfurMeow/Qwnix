; Qwnix process assembly (Qwnix 0.4): int 0x81 syscall stub, IRQ0 timer
; stub, CPU exception stubs, and the scheduler resume path.
;
; When a ring-3 program executes int 0x81, the CPU pushes SS/ESP/EFLAGS/CS/EIP
; (software interrupts push no error code). The stub saves the GPRs, calls
; the C dispatcher - passing it a pointer to the saved GPR block, which
; fork clones into the child and wait parks the caller on - then either
; irets back into the program or, if SYS_EXIT set the exit flag, hands off
; to sched_task_exit, which retires the task and switches to the next one.
;
; The IRQ0 stub (vector 0x20) saves the same six GPRs and calls sched_tick;
; sched_resume restores any saved context - a preempted task, the preempted
; shell, or a first-run task with a synthesized frame - by loading ESP from
; next_esp, popping the GPRs and iret-ing. One shape fits all three: the
; CPU frame above the GPR block is a 5-word ring-3 frame (privilege
; transition), a 3-word ring-0 frame (no transition), or the synthesized
; frame sched.c writes for a task's first run.
;
; NB: the syscall vector is 0x81, not 0x80. Intel reserves 0x80 as the
; double-fault vector; QEMU's TCG decodes int 0x80 as a far CALL, which
; corrupts the stack before the gate is even dispatched.

section .text
extern syscall_dispatch
extern proc_exited
extern sched_tick
extern sched_task_exit
extern next_esp
extern exc_handler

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

    ; cdecl args, right-to-left: gprs, edi, esi, edx, ecx, ebx, eax
    lea eax, [esp]        ; pointer to the saved GPR block above
    push eax              ; arg 7: gprs (fork clones it, wait parks on it)
    push edi
    push esi
    push edx
    push ecx
    push ebx
    ; arg 1: the syscall number. EAX now holds the gprs pointer, so take
    ; the number from its saved slot in the GPR block: after these six
    ; pushes esp is 24 below the block base, and the saved EAX slot sits
    ; at block+20, i.e. [esp + 44].
    push dword [esp + 44]

    call syscall_dispatch
    add esp, 28           ; drop the 7 argument pushes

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
    ; Drop the saved GPRs so esp points at the int frame, then retire
    ; the task and switch to the next context.
    add esp, 24
    jmp sched_task_exit

; ------------------------------------------------------------------
; IRQ0 (PIT timer) stub - vector 0x20, DPL 0
; ------------------------------------------------------------------
global idt_stub_irq0
idt_stub_irq0:
    push eax
    push ebx
    push ecx
    push edx
    push esi
    push edi

    ; The CPU's interrupt frame sits just above the GPR block:
    ;   ring 3: [EIP][CS][EFLAGS][ESP][SS]  (frame pushed SS..EIP)
    ;   ring 0: [EIP][CS][EFLAGS]
    ; In both layouts EIP is at [esp+24] and CS at [esp+28].
    mov ecx, [esp + 28]
    and ecx, 3                 ; 0 = interrupted kernel code, 3 = user code
    lea eax, [esp]             ; pointer to the saved GPR block
    push eax                   ; arg 2: gprs
    push ecx                   ; arg 1: from_user
    call sched_tick
    add esp, 8

    ; Reached only when no context switch happened: restore and iret
    ; back to the interrupted code (ring-0 or ring-3, IF restored
    ; from the frame).
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    pop eax
    iret

; ------------------------------------------------------------------
; sched_resume: switch to the context sched.c prepared.
; Loads ESP from next_esp (the saved GPR block), pops the six GPRs in
; the stub's push order, and irets through the frame above them.
; ------------------------------------------------------------------
global sched_resume
sched_resume:
    mov esp, dword [next_esp]
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    pop eax
    iret

; ------------------------------------------------------------------
; CPU exception stubs, vectors 0..31.
; Each records the interrupted code's privilege (from the CS slot:
; [esp+8] when the vector pushes an error code, [esp+4] otherwise)
; plus the vector number, then calls exc_handler - which kills the
; faulting task and switches, or prints and halts.
; ------------------------------------------------------------------
%macro EXCSTUB 2
    section .text
exc_stub_%1:
    mov eax, [esp + %2]
    and eax, 3
    push eax              ; from_user
    push dword %1         ; vector
    call exc_handler
    add esp, 8
    cli
    hlt
    jmp short $
    section .data
    dd exc_stub_%1
%endmacro

; ------------------------------------------------------------------
; IDT table: 256 entries, patched at runtime by proc_idt_init().
; ------------------------------------------------------------------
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

; Exception stub addresses, one dd per vector 0..31. proc_idt_init()
; copies these into the IDT gates (the stubs live above 64 KiB, where
; nasm cannot emit the gate's split offset directly).
global exc_stub_table
exc_stub_table:
%assign v 0
%rep 32
    %assign ec 4
    ; Vectors 10-14 (#TS #NP #SS #GP #PF) push an error code, so the
    ; interrupted code's CS sits at [esp+8] instead of [esp+4]. Written
    ; as nested %if comparisons: nasm has no `or` operator in %if
    ; expressions - the old `v == 8 or v == 10 or ...` was truncated
    ; after `v == 8` (trailing-garbage warning), silently selecting the
    ; wrong vector: #DF (8) pushes NO error code, and the real
    ; error-code vectors kept reading EIP&3 instead of CS&3.
    %if v >= 10
        %if v <= 14
            %assign ec 8
        %endif
    %endif
    EXCSTUB v, ec
    %assign v v + 1
%endrep