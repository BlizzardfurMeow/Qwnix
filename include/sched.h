#ifndef SCHED_H
#define SCHED_H

#include "types.h"
#include "mm.h"

/* Qwnix scheduler (Qwnix 0.4): preemptive multitasking on a 100 Hz PIT.
 *
 * Every runnable context - user tasks and the shell itself - is saved
 * and restored through one mechanism: the six GPRs the interrupt stub
 * pushes, with the CPU's interrupt frame (or a synthesized one for a
 * first run) sitting above them. Switching is a CR3 load plus an esp
 * load plus iret. */

#define TS_FREE      0   /* slot available */
#define TS_READY     1   /* loaded, never ran yet */
#define TS_RUNNING   2   /* on the CPU right now */
#define TS_PREEMPTED 3   /* saved, runnable again */
#define TS_ZOMBIE    4   /* exited or faulted; awaiting reap */
#define TS_WAITING   5   /* blocked in wait(pid); not runnable until woken */

#define TASK_USER    0
#define TASK_KERNEL  1

/* Index in the task table of the shell's own context. */
#define SHELL_TASK   MAX_TASKS

typedef struct {
    int      state;
    int      type;        /* TASK_USER / TASK_KERNEL */
    int      pid;
    int      exit_code;
    uint32_t cr3;         /* page directory physical address */
    uint32_t kstack_top;  /* top of the kernel stack for this context */
    uint32_t usp;         /* user stack pointer (user tasks only) */
    uint32_t uesp;        /* saved context: GPR block pointer */
    uint32_t entry;       /* ELF entry point (user tasks only) */
    int      slot;        /* memory slot index (user tasks only) */
    int      wait_pid;    /* TS_WAITING: pid this task is blocked on */
    uint32_t wait_ticks;  /* TS_WAITING: ticks blocked (timeout guard) */
    uint32_t preset_uesp; /* fork: prebuilt first-run frame; 0 = synthesize */
    char     name[16];
} task_t;

/* --- startup (called from kmain after mm_init and proc_idt_init) --- */
void sched_init(void);           /* PIT + PIC + global sti */
uint32_t sched_ticks(void);      /* timer ticks seen so far */

/* --- task lifecycle --- */
int  task_spawn(const char *name, int node, int argc, char **argv);
int  sched_fork(uint32_t *gprs);           /* fork the calling task (SYS_FORK) */
int  sched_wait_user(int pid, uint32_t *gprs); /* wait(pid) (SYS_WAIT) */
int  sched_exec_user(const char *path, char **argv); /* exec(path, argv) */
int  sched_wait(int pid);        /* block until pid exits; returns status */
void sched_wait_all(void);       /* block until all tasks finish (for `wait`) */
int  sched_any_active(void);     /* any user task not finished? */
void sched_reap(void);           /* ZOMBIE slots -> FREE */
task_t *sched_task_at(int i);    /* task table entry i (0..SHELL_TASK) */
int      sched_last_exit(void);  /* exit status of the task that exited most recently */

/* --- exception handling (called from the IDT stubs in proc_asm.asm) --- */
void exc_handler(int vec, int from_user);

/* --- asm handoff (proc_asm.asm) --- */
void sched_resume(void);         /* load next_esp, pop 6 GPRs, iret */
void sched_task_exit(void);      /* ring-3 SYS_EXIT: reap + switch, never returns */
void sched_tick(int from_user, uint32_t *gprs);  /* called from the IRQ0 stub */

extern uint32_t next_esp;        /* context sched_resume will load */
extern int      in_syscall;      /* proc.c: >0 while a syscall is dispatching */

#endif /* SCHED_H */