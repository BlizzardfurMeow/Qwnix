/* Qwnix scheduler: preemptive multitasking on a 100 Hz timer (Qwnix 0.4).
 *
 * One save/restore mechanism covers every context - user tasks and the
 * shell itself. When the timer fires, the IRQ0 stub (proc_asm.asm) has
 * already pushed the six GPRs; the CPU's interrupt frame sits just above
 * them. The saved context is just a pointer to that GPR block (uesp),
 * and resuming is: load ESP from it, pop the GPRs, iret. The same shape
 * works for a ring-3 frame (privilege transition), a ring-0 frame (the
 * shell, no transition) and a first run (sched_start synthesizes the
 * frame at the top of the task's kernel stack).
 *
 * Each user task owns an 8 KiB kernel stack (kstacks[]) and a physical
 * memory slot with its own page directory (mm.c). Switching to a task
 * loads its CR3 and points the TSS's esp0 at its kernel stack, so ring-3
 * -> ring-0 transitions (syscalls, interrupts) land on memory the task
 * owns. The shell keeps running on the main kernel stack; its saved
 * context lives there and persists until it is resumed.
 *
 * Syscalls are atomic with respect to preemption (in_syscall in proc.c):
 * the fd table and filesystem state are shared, so the tick never
 * switches context mid-dispatch.
 *
 * fork (sched_fork) clones the calling task's slot and stack into a free
 * slot and builds the child's first-run frame from the caller's saved
 * user state (EAX zeroed, so the child's fork() returns 0). wait
 * (sched_wait_user) parks the caller in TS_WAITING; when the child exits
 * (task_retire) or the wait times out (the tick), the parked task is
 * resumed straight into user mode with the exit status in its saved EAX
 * slot - its wait() syscall "returns" the status.
 *
 * Known limitations: a task blocked reading stdin (console_getchar_raw
 * polls with interrupts off inside a syscall) stalls every context until
 * input arrives; console output from two tasks can interleave mid-write.
 */

#include "sched.h"
#include "mm.h"
#include "proc.h"
#include "console.h"
#include "fs.h"
#include "io.h"
#include "string.h"
#include "types.h"

extern int proc_exited;
extern int proc_exit_code;

#define WAIT_TICK_LIMIT 500   /* wait() timeout: ~8 s at the 60 Hz PIT */

static task_t tasks[MAX_TASKS + 1];
/* 16 KiB per task: the exec path runs fs_resolve + proc_load_elf +
 * build_user_stack on the task's kernel stack mid-syscall, and the old
 * 8 KiB rows are adjacent in .bss - an overflow spills into the NEXT
 * row, which belongs to another task (and the rows sit right above the
 * page tables and block buffers). 16 KiB keeps every path comfortable. */
static uint8_t kstacks[MAX_TASKS][16384] __attribute__((aligned(16)));

uint32_t next_esp;              /* read by sched_resume (proc_asm.asm) */

static int current = SHELL_TASK;
static uint32_t sched_rr = 0;   /* round-robin cursor */
static uint32_t tick_count = 0;
static int next_pid = 1;
static int last_exit_code = 0;  /* status of the most recently exited task */

uint32_t sched_ticks(void)
{
    return tick_count;
}

task_t *sched_task_at(int i)
{
    if (i < 0 || i > SHELL_TASK)
        return 0;
    return &tasks[i];
}

/* ------------------------------------------------------------------ */
/* picking                                                              */
/* ------------------------------------------------------------------ */

/* Round-robin over runnable contexts: user tasks in READY/PREEMPTED
 * state plus the shell when it is PREEMPTED (so an interactive shell
 * sharing the CPU with background jobs stays responsive). The current
 * context is never a candidate. Returns -1 when nowhere to go. */
static int sched_pick_next(void)
{
    int count = 0;
    for (int i = 0; i <= SHELL_TASK; i++) {
        if (i == current)
            continue;
        if (tasks[i].state == TS_READY || tasks[i].state == TS_PREEMPTED)
            count++;
    }
    if (count == 0)
        return -1;

    for (int k = 1; k <= SHELL_TASK + 1; k++) {
        int i = (int)((sched_rr + k) % (SHELL_TASK + 1));
        if (i == current)
            continue;
        if (tasks[i].state == TS_READY || tasks[i].state == TS_PREEMPTED) {
            sched_rr = (uint32_t)i;
            return i;
        }
    }
    return -1;   /* unreachable: count > 0 implies a candidate exists */
}

/* Prepare `idx` to run and arm sched_resume: synthesize the first-run
 * frame, point the TSS at the task's kernel stack, load its CR3. */
static void sched_start(int idx)
{
    task_t *t = &tasks[idx];

    if (t->type == TASK_USER) {
        if (t->state == TS_READY) {
            if (t->preset_uesp) {
                /* fork: sched_fork already built the child's frame from
                 * the parent's saved user state - run it as-is. */
                t->uesp = t->preset_uesp;
                t->preset_uesp = 0;
            } else {
                /* First run: build the frame a preempted task would have.
                 * iret pops EIP, CS, EFLAGS, ESP, SS from [esp] upward, so
                 * the frame at increasing addresses is EIP..SS; the six GPR
                 * slots sched_resume pops sit below it. */
                uint32_t top = t->kstack_top;
                uint32_t *f = (uint32_t *)(top - 20);
                f[0] = t->entry;      /* EIP = ELF entry */
                f[1] = 0x23;          /* CS  = user code (0x20 | RPL 3) */
                f[2] = 0x202;         /* EFLAGS: IF=1, reserved bit 1 */
                f[3] = t->usp;        /* ESP = user stack */
                f[4] = 0x2B;          /* SS  = user data (0x28 | RPL 3) */
                uint32_t *g = (uint32_t *)(top - 44);
                for (int j = 0; j < 6; j++)
                    g[j] = 0;
                t->uesp = top - 44;
            }
        }
        proc_set_kernel_stack(t->kstack_top);
    } else {
        proc_set_kernel_stack(kernel_stack_top);
    }

    next_esp = t->uesp;
    __asm__ volatile ("movl %0, %%cr3" :: "r"(t->cr3) : "memory");
    t->state = TS_RUNNING;
    current = idx;
}

/* ------------------------------------------------------------------ */
/* the tick                                                             */
/* ------------------------------------------------------------------ */

void sched_tick(int from_user, uint32_t *gprs)
{
    outb(0x20, 0x20);             /* PIC EOI */
    __asm__ volatile ("cli");     /* scheduler code runs atomically;
                                   * every iret back restores IF=1 */
    tick_count++;

    /* wait() timeout guard: count ticks for parked tasks. A waiter whose
     * child never finishes wakes with status 124 - or the child's real
     * status if it exited in the meantime. Runs before the in_syscall
     * check so timeouts advance even while another task is dispatching. */
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state != TS_WAITING)
            continue;
        if (++tasks[i].wait_ticks < WAIT_TICK_LIMIT)
            continue;
        int st = 124;
        for (int j = 0; j < MAX_TASKS; j++)
            if (tasks[j].pid == tasks[i].wait_pid &&
                tasks[j].state == TS_ZOMBIE) {
                st = tasks[j].exit_code;
                break;
            }
        ((uint32_t *)tasks[i].uesp)[5] = (uint32_t)st;  /* EAX slot */
        tasks[i].state = TS_PREEMPTED;
        tasks[i].wait_pid = 0;
    }

    if (in_syscall)
        return;                   /* mid-syscall: shared state, stay put */

    int next = sched_pick_next();
    if (next < 0)
        return;                   /* nothing else runnable: stay put */

    tasks[current].uesp = (uint32_t)gprs;
    tasks[current].state = TS_PREEMPTED;
    sched_start(next);
    sched_resume();               /* does not return here */
}

/* ------------------------------------------------------------------ */
/* task lifecycle                                                       */
/* ------------------------------------------------------------------ */

/* Build the user stack in the task's physical stack pages and return
 * the virtual stack pointer (argc at the bottom, then argv pointers,
 * then the argument strings - the layout user/start.asm expects). */
static uint32_t build_user_stack(uint32_t stack_phys, int argc, char **argv)
{
    /* total = argc slot + argv pointer slots + argv[argc] terminator
     * slot + argument strings (each + NUL). The +1 terminator slot is
     * required: argv_area[argc] = 0 is written after the strings are
     * copied, and without the slot it would clobber argv[0]'s first
     * bytes. */
    int total = 4;
    for (int i = 0; i < argc; i++)
        total += 4 + strlen(argv[i]) + 1;
    total += 4;

    uint32_t vsp  = (USER_STACK_TOP - total) & ~3u;       /* virtual usp */
    uint32_t psp  = stack_phys + (vsp - USER_STACK_BASE); /* physical */

    memset((void *)psp, 0, (uint32_t)total);

    uint32_t *argv_area = (uint32_t *)(psp + 4);
    uint32_t vstr = vsp + 4 + (argc + 1) * 4;
    uint32_t pstr = psp + 4 + (argc + 1) * 4;

    for (int i = 0; i < argc; i++) {
        argv_area[i] = vstr;          /* pointers the user sees are virtual */
        int nlen = strlen(argv[i]);
        memcpy((void *)pstr, argv[i], (uint32_t)nlen);
        vstr += (uint32_t)nlen + 1;
        pstr += (uint32_t)nlen + 1;
    }
    argv_area[argc] = 0;

    *(uint32_t *)psp = (uint32_t)argc;
    return vsp;
}

/* Load ELF program `node` into a free task slot and queue it. Returns
 * the new pid, or -1 when no slot is free or the program won't load. */
int task_spawn(const char *name, int node, int argc, char **argv)
{
    int slot = -1;
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state == TS_FREE || tasks[i].state == TS_ZOMBIE) {
            slot = i;
            break;
        }
    if (slot < 0)
        return -1;

    uint32_t code_phys, stack_phys, cr3;
    mm_task_setup(slot, &code_phys, &stack_phys, &cr3);

    uint32_t entry = proc_load_elf(node, code_phys);
    if (entry == 0)
        return -1;

    uint32_t usp = build_user_stack(stack_phys, argc, argv);

    task_t *t = &tasks[slot];
    t->state = TS_READY;
    t->type = TASK_USER;
    t->pid = next_pid++;
    t->exit_code = 0;
    t->cr3 = cr3;
    t->kstack_top = (uint32_t)(kstacks[slot] + sizeof(kstacks[slot]));
    t->usp = usp;
    t->uesp = 0;
    t->wait_pid = 0;
    t->wait_ticks = 0;
    t->preset_uesp = 0;
    t->entry = entry;
    t->slot = slot;
    strncpy(t->name, name, sizeof(t->name) - 1);
    t->name[sizeof(t->name) - 1] = 0;

    proc_exited = 0;
    proc_exit_code = 0;
    return t->pid;
}

/* ------------------------------------------------------------------ */
/* fork and wait (syscalls 20/21, dispatched from proc.c)               */
/* ------------------------------------------------------------------ */

/* fork(): clone the calling task into a free slot. `gprs` points at the
 * caller's saved GPR block on its kernel stack (pushed by the int 0x81
 * stub); the CPU's interrupt frame sits directly above it:
 * gprs[0..5] = edi,esi,edx,ecx,ebx,eax, gprs[6..10] = EIP,CS,EFLAGS,ESP,SS.
 * The child gets a full copy of the caller's slot and stack (no COW at
 * this scale - 528 KB per fork), a first-run frame that resumes the
 * caller's user code just past its int 0x81 with EAX = 0, and inherits
 * the shared fd table and cwd (both kernel-global). Runs mid-syscall, so
 * the tick cannot preempt it: the clone is atomic. Returns the child's
 * pid, or -EAGAIN (no free slot) / -EINVAL (not a user task). */
int sched_fork(uint32_t *gprs)
{
    if (!gprs || tasks[current].slot < 0)
        return -EINVAL;

    int slot = -1;
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state == TS_FREE || tasks[i].state == TS_ZOMBIE) {
            slot = i;
            break;
        }
    if (slot < 0)
        return -EAGAIN;

    uint32_t code_phys, stack_phys, cr3;
    mm_task_setup(slot, &code_phys, &stack_phys, &cr3);

    /* Slot and stack are contiguous (mm.c: stack = code + slot pages),
     * and the pool is supervisor identity-mapped, so one copy clones
     * both - on the parent's CR3, mid-syscall. */
    uint32_t *src = (uint32_t *)(POOL_BASE +
                                 (uint32_t)tasks[current].slot * TASK_STRIDE);
    uint32_t *dst = (uint32_t *)(POOL_BASE + (uint32_t)slot * TASK_STRIDE);
    memcpy(dst, src, (SLOT_PAGES + STACK_PAGES) * PAGE_SIZE);

    /* Child first-run frame on the child's kernel stack, mirroring
     * sched_start's layout: iret words at top-20, GPR slots at top-44.
     * EIP/EFLAGS/ESP come from the parent's interrupt frame; the GPRs
     * are the parent's saved registers with EAX zeroed (fork == 0). */
    uint32_t top = (uint32_t)(kstacks[slot] + sizeof(kstacks[slot]));
    uint32_t *f = (uint32_t *)(top - 20);
    f[0] = gprs[6];          /* EIP: instruction after the parent's int */
    f[1] = 0x23;             /* CS  = user code */
    f[2] = gprs[8];          /* EFLAGS (IF set) */
    f[3] = gprs[9];          /* ESP = user stack (contents copied) */
    f[4] = 0x2B;             /* SS  = user data */
    uint32_t *g = (uint32_t *)(top - 44);
    g[0] = gprs[0]; g[1] = gprs[1]; g[2] = gprs[2];
    g[3] = gprs[3]; g[4] = gprs[4];
    g[5] = 0;                /* EAX: the child's fork() returns 0 */

    task_t *t = &tasks[slot];
    t->state = TS_READY;
    t->type = TASK_USER;
    t->pid = next_pid++;
    t->exit_code = 0;
    t->cr3 = cr3;
    t->kstack_top = top;
    t->usp = gprs[9];
    t->uesp = 0;
    t->entry = tasks[current].entry;
    t->slot = slot;
    strncpy(t->name, tasks[current].name, sizeof(t->name) - 1);
    t->name[sizeof(t->name) - 1] = 0;
    t->wait_pid = 0;
    t->wait_ticks = 0;
    t->preset_uesp = top - 44;   /* sched_start runs this frame as-is */
    return t->pid;
}

/* wait(pid): exit status of task `pid`. Already a zombie -> reap and
 * return. Never existed, is the caller, or is <= 0 -> -ECHILD. Still
 * running -> park the caller: TS_WAITING with its saved context (the
 * stub's GPR block) as uesp, so task_retire (child exit or fault) or
 * the tick's timeout can resume it straight into user mode with the
 * status in its EAX slot - the wait() syscall "returns" when the child
 * finishes. in_syscall is cleared before switching: the dispatcher never
 * returns on this path, same as task_retire. */
int sched_wait_user(int pid, uint32_t *gprs)
{
    if (!gprs || pid <= 0 || pid == tasks[current].pid)
        return -ECHILD;

    int idx = -1;
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].pid == pid && tasks[i].state != TS_FREE) {
            idx = i;
            break;
        }
    if (idx < 0)
        return -ECHILD;
    if (tasks[idx].state == TS_ZOMBIE) {
        int rc = tasks[idx].exit_code;
        tasks[idx].state = TS_FREE;
        tasks[idx].pid = 0;
        return rc;
    }

    task_t *w = &tasks[current];
    w->state = TS_WAITING;
    w->wait_pid = pid;
    w->wait_ticks = 0;
    w->uesp = (uint32_t)gprs;
    in_syscall = 0;

    int next = sched_pick_next();
    if (next < 0) {
        /* Same reasoning as task_retire: the shell is always PREEMPTED
         * here; anything else means no context exists. */
        if (tasks[SHELL_TASK].state != TS_PREEMPTED) {
            kprintf("sched: wait with no runnable context\n");
            for (;;)
                __asm__ volatile ("hlt");
        }
        next = SHELL_TASK;
    }
    sched_start(next);
    sched_resume();           /* does not return */
    return 0;                 /* unreachable */
}

/* exec(path, argv): replace the calling task's program with the ELF file
 * at `path`. The pid, kernel stack, slot and fd table survive; the code,
 * the user stack and the registers are rebuilt: the program is loaded
 * into the same slot (overwriting the old image), argc/argv are laid out
 * on the task's stack pages, and a fresh first-run frame resumes at the
 * ELF entry. `argv` is a NULL-terminated user pointer array; the strings
 * are copied into a kernel buffer FIRST, because the load and the stack
 * build overwrite the memory they live on. Runs mid-syscall (atomic vs
 * the tick) and never returns on success. Returns -ENOENT (no such
 * file) / -EINVAL (not a user task, or more than EXEC_MAX_ARGC args) /
 * -EIO (not a loadable ELF). */
#define EXEC_MAX_ARGC 8

int sched_exec_user(const char *path, char **argv)
{
    task_t *t = &tasks[current];
    if (!path || t->slot < 0 || t->type != TASK_USER)
        return -EINVAL;

    /* Copy argv from the user's stack before anything is overwritten.
     * The task's CR3 is still loaded mid-syscall (the dispatcher runs on
     * the kernel identity map plus this task's mappings), so the user
     * argv array and strings are directly dereferenceable here. */
    char *argv_copy[EXEC_MAX_ARGC];
    int argc = 0;
    char pool[512];
    int used = 0;
    if (argv) {
        for (; argc < EXEC_MAX_ARGC; argc++) {
            char *s = argv[argc];
            if (!s)
                break;
            int len = 0;
            while (s[len])
                len++;
            if (len > 127 || used + len + 1 > (int)sizeof(pool))
                return -EINVAL;   /* argument too long or too many */
            argv_copy[argc] = pool + used;
            memcpy(pool + used, s, (uint32_t)len + 1);
            used += len + 1;
        }
    }
    if (argv && argv[argc])
        return -EINVAL;           /* more than EXEC_MAX_ARGC arguments */
    if (argc == 0) {
        argv_copy[0] = (char *)path;
        argc = 1;
    }

    int node = fs_resolve(path, proc_get_cwd());
    if (node < 0)
        return -ENOENT;
    if (fs_type(node) != FS_TYPE_FILE)
        return -EIO;

    /* Load the new image into the same slot. Writing goes through the
     * kernel identity map of the pool; the old image is overwritten. */
    uint32_t code_phys = POOL_BASE + (uint32_t)t->slot * TASK_STRIDE;
    uint32_t entry = proc_load_elf(node, code_phys);
    if (entry == 0)
        return -EIO;

    uint32_t stack_phys = code_phys + SLOT_PAGES * PAGE_SIZE;
    uint32_t usp = build_user_stack(stack_phys, argc, argv_copy);

    /* Open fds survive exec (real unix semantics), so fds 3+ stay as
     * they are - the child's pre-exec open must still work. */

    /* Fresh first-run frame: same layout sched_start synthesizes for a
     * first run - iret words at the kernel-stack top, GPR slots below,
     * EAX..EDI zeroed, EIP = the new entry, ESP = the new stack. */
    uint32_t top = t->kstack_top;
    uint32_t *f = (uint32_t *)(top - 20);
    f[0] = entry;         /* EIP = ELF entry */
    f[1] = 0x23;          /* CS  = user code */
    f[2] = 0x202;         /* EFLAGS: IF=1, reserved bit 1 */
    f[3] = usp;           /* ESP = user stack */
    f[4] = 0x2B;          /* SS  = user data */
    uint32_t *g = (uint32_t *)(top - 44);
    for (int j = 0; j < 6; j++)
        g[j] = 0;

    t->entry = entry;
    t->usp = usp;
    t->exit_code = 0;
    t->wait_pid = 0;
    t->wait_ticks = 0;
    strncpy(t->name, strrchr(path, '/') ? strrchr(path, '/') + 1 : path,
            sizeof(t->name) - 1);
    t->name[sizeof(t->name) - 1] = 0;
    t->preset_uesp = top - 44;
    t->state = TS_READY;   /* sched_start runs the preset frame */

    in_syscall = 0;        /* the dispatcher never returns on this path */

    /* Hand off exactly like task_retire and sched_wait_user: prepare the
     * context (sched_start loads the preset first-run frame, points the
     * TSS at this task's kernel stack and loads its CR3), then switch.
     * Never returns. */
    sched_start(current);  /* switch to the reloaded task itself */
    sched_resume();        /* does not return */
    return 0;              /* unreachable */
}

/* Block until task `pid` exits (foreground run). The timer drives
 * everything: hlt wakes on the tick, which preempts the shell and lets
 * the task run; when the task exits or faults it becomes ZOMBIE and the
 * tick switches back here. Returns the exit status.
 * Timeout after ~8 seconds (500 ticks at 60 Hz) to avoid hanging. */
int sched_wait(int pid)
{
    int idx = -1;
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].pid == pid && tasks[i].state != TS_FREE) {
            idx = i;
            break;
        }
    if (idx < 0)
        return -1;

    uint32_t start_ticks = tick_count;
    while (tasks[idx].state != TS_ZOMBIE) {
        __asm__ volatile ("hlt");
        if (tick_count - start_ticks > 500) {
            kprintf("sched: task %d timed out\n", pid);
            tasks[idx].state = TS_FREE;
            tasks[idx].pid = 0;
            return -1;
        }
    }

    int rc = tasks[idx].exit_code;
    tasks[idx].state = TS_FREE;
    tasks[idx].pid = 0;
    return rc;
}

/* Wait for all tasks to finish (used by the `wait` builtin).
 * Returns when no user tasks are active. */
void sched_wait_all(void)
{
    while (sched_any_active()) {
        __asm__ volatile ("hlt");
    }
    sched_reap();
}

/* Exit status of the task that exited most recently (clean SYS_EXIT or a
 * fault). sched_wait reaps the slot and loses it, so the shell records this
 * after a foreground run to expose `$?`. */
int sched_last_exit(void)
{
    return last_exit_code;
}

int sched_any_active(void)
{
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state == TS_READY || tasks[i].state == TS_RUNNING ||
            tasks[i].state == TS_PREEMPTED || tasks[i].state == TS_WAITING)
            return 1;
    return 0;
}

void sched_reap(void)
{
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].state == TS_ZOMBIE) {
            tasks[i].state = TS_FREE;
            tasks[i].pid = 0;
        }
}

/* ------------------------------------------------------------------ */
/* exit and fault paths                                                 */
/* ------------------------------------------------------------------ */

/* Kill the current task and switch away. Never returns. Reached from
 * the syscall stub's exit path (clean SYS_EXIT) and from exc_handler
 * (faults); both funnel through here via the same retire-and-switch. */
static void task_retire(int exit_code)
{
    task_t *t = &tasks[current];
    t->state = TS_ZOMBIE;
    t->exit_code = exit_code;
    last_exit_code = exit_code;
    proc_exited = 0;          /* the stub checks this after dispatch */
    proc_exit_code = 0;
    in_syscall = 0;           /* a fault may have killed us mid-dispatch */

    /* Wake tasks parked in wait(pid == this task): the exit status goes
     * into the waiter's saved EAX slot and it becomes runnable. The tick
     * resumes it via its saved context - straight back into user mode at
     * the instruction after its int 0x81 - so its wait() "returns". */
    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state == TS_WAITING && tasks[i].wait_pid == t->pid) {
            ((uint32_t *)tasks[i].uesp)[5] = (uint32_t)exit_code;
            tasks[i].state = TS_PREEMPTED;
            tasks[i].wait_pid = 0;
        }
    }

    int next = sched_pick_next();
    if (next < 0) {
        /* The shell was preempted before this task first ran, so it is
         * always PREEMPTED here; anything else means no context exists. */
        if (tasks[SHELL_TASK].state != TS_PREEMPTED) {
            kprintf("sched: no runnable context\n");
            for (;;)
                __asm__ volatile ("hlt");
        }
        next = SHELL_TASK;
    }
    sched_start(next);
    sched_resume();           /* does not return */
}

void sched_task_exit(void)
{
    __asm__ volatile ("cli");
    task_retire(proc_exit_code);
}

void exc_handler(int vec, int from_user)
{
    __asm__ volatile ("cli");

    uint32_t cr2 = 0;
    if (vec == 14)
        __asm__ volatile ("movl %%cr2, %0" : "=r"(cr2));

    /* A fault from ring 3, or from ring 0 while a task's syscall is in
     * flight (bad user pointer dereferenced by kernel code): the task
     * dies, the shell survives. */
    task_t *t = &tasks[current];
    int task_fault = (t->type == TASK_USER) &&
                     (from_user || in_syscall > 0);
    if (task_fault &&
        (t->state == TS_RUNNING || t->state == TS_PREEMPTED)) {
        kprintf("\nsegfault: '%s' (pid %d) took exception %d",
                t->name, t->pid, vec);
        if (vec == 14)
            kprintf(" at 0x%08x", cr2);
        kprintf(" - task killed\n");
        task_retire(139);      /* does not return */
    }

    /* Kernel-side fault: nothing sane to recover. */
    kprintf("\nkernel fault: exception %d", vec);
    if (vec == 14)
        kprintf(" at 0x%08x", cr2);
    kprintf(" - halting\n");
    for (;;)
        __asm__ volatile ("hlt");
}

/* ------------------------------------------------------------------ */
/* startup                                                              */
/* ------------------------------------------------------------------ */

void sched_init(void)
{
    for (int i = 0; i <= SHELL_TASK; i++) {
        tasks[i].state = TS_FREE;
        tasks[i].type = (i == SHELL_TASK) ? TASK_KERNEL : TASK_USER;
        tasks[i].pid = 0;
        tasks[i].exit_code = 0;
        tasks[i].cr3 = 0;
        tasks[i].kstack_top = 0;
        tasks[i].usp = 0;
        tasks[i].uesp = 0;
        tasks[i].wait_pid = 0;
        tasks[i].wait_ticks = 0;
        tasks[i].preset_uesp = 0;
        tasks[i].entry = 0;
        tasks[i].slot = -1;
        tasks[i].name[0] = 0;
    }
    /* The shell is the running context from the start; its saved
     * context will live on the main kernel stack. */
    tasks[SHELL_TASK].state = TS_RUNNING;
    tasks[SHELL_TASK].kstack_top = kernel_stack_top;
    tasks[SHELL_TASK].cr3 = mm_kernel_cr3();
    current = SHELL_TASK;

    /* PIT channel 0, mode 3 (rate generator), divisor 20000:
     * 1193182 / 20000 ~ 60 Hz */
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(20000 & 0xFF));
    outb(0x40, (uint8_t)((20000 >> 8) & 0xFF));

    /* PIC: full re-initialization (ICW1..ICW4). The bootloader only
     * masks the interrupts; the vector base stays at its reset default
     * (0x08), which maps IRQ0 onto vector 8 - the double-fault exception
     * (this is what made an unmasked tick deliver #DF instead of the
     * timer stub). Program the conventional bases so IRQ0..7 ->
     * 0x20..0x27, matching the IDT (the tick gate lives at 0x20). */
    outb(0x21, 0xFF); io_pause();   /* mask master while initializing */
    outb(0xA1, 0xFF); io_pause();   /* mask slave */
    outb(0x20, 0x11); io_pause();   /* ICW1: edge, cascade, ICW4 needed */
    outb(0x21, 0x20); io_pause();   /* ICW2: master vector base 0x20 */
    outb(0xA1, 0x28); io_pause();   /* ICW2: slave vector base 0x28 */
    outb(0x21, 0x04); io_pause();   /* ICW3: slave hangs off IRQ2 */
    outb(0xA1, 0x02); io_pause();   /* ICW3: slave cascade identity 2 */
    outb(0x21, 0x01); io_pause();   /* ICW4: 8086 mode, normal EOI */
    outb(0xA1, 0x01); io_pause();
    outb(0x21, 0xFE); io_pause();   /* unmask IRQ0 (the timer) only */
    outb(0xA1, 0xFF);               /* slave: nothing used, keep masked */

    __asm__ volatile ("sti");
}