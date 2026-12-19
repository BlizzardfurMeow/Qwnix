#ifndef MM_H
#define MM_H

#include "types.h"

/* Qwnix memory management (Qwnix 0.4): demand-free static paging.
 *
 * Paging is enabled once at boot with two page directories' worth of
 * mappings:
 *
 *  - an identity map of the low 4 MB (kernel code, data, stacks), with
 *    the PTEs marked supervisor-only so ring-3 code cannot touch kernel
 *    memory (any attempt faults with #PF);
 *  - an identity map of the physical task pool at POOL_BASE (16 MB),
 *    also supervisor-only, so the loader can write program images and
 *    stacks before they are mapped into a task's address space.
 *
 * Each user task gets its own page directory: the kernel identity map
 * (so kernel code keeps running on the task's CR3 after a preempt) plus
 * a private table mapping virtual 0x00100000..0x00180000 (where ELF
 * programs are linked) and virtual 0x00C00000..0x00C04000 (the task's
 * 16 KB stack) to that task's physical slot. The virtual layout matches
 * the old flat layout, so programs need no relinking; switching tasks
 * is a CR3 load.
 *
 * Physical memory assumption: QEMU's default 128 MB. The pool occupies
 * 16 MB..~18.1 MB and must not overlap real hardware use above the
 * 1 MB kernel; anything past ~20 MB is untouched. */

#define PAGE_SIZE     4096

#define POOL_BASE     0x01000000u   /* 16 MB: start of the task pool */
#define POOL_LIMIT    0x01400000u   /* 20 MB: pool identity map ends */

#define MAX_TASKS     4             /* user tasks (sched.c owns the rest) */

#define SLOT_PAGES    128           /* code+data per task: 512 KB (cc's
                                     * ~330 KB of .text/.rodata/.bss must
                                     * fit in one slot) */
#define STACK_PAGES   4             /* user stack per task: 16 KB */
#define TASK_STRIDE   ((SLOT_PAGES + STACK_PAGES) * PAGE_SIZE)

#define USER_VBASE    0x00100000u   /* ELF link base (user/linker.ld) */
#define USER_VLIMIT   (USER_VBASE + SLOT_PAGES * PAGE_SIZE)
/* Stack virtual base sits on a 4 MB directory boundary (entry 3,
 * PTEs 0..3) so one small table covers it exactly. */
#define USER_STACK_BASE   0x00C00000u
#define USER_STACK_TOP    (USER_STACK_BASE + STACK_PAGES * PAGE_SIZE)

/* Build the kernel page directory and enable paging (CR3 + CR0.PG).
 * Call once, after the GDT is set up. */
void mm_init(void);

/* Physical address of the kernel page directory (for CR3 loads when
 * switching back to shell context). */
uint32_t mm_kernel_cr3(void);

/* Prepare task slot `slot` (0..MAX_TASKS-1): fill its page directory
 * and return the physical address of the directory plus the physical
 * addresses of the task's code+data slot and stack. */
void mm_task_setup(int slot, uint32_t *code_phys, uint32_t *stack_phys,
                  uint32_t *dir_phys);

#endif /* MM_H */