/* Qwnix memory management: static 32-bit paging (Qwnix 0.4).
 *
 * Paging is enabled once at boot. The kernel page directory maps:
 *   - entry 0 -> ident_table: identity 0..4 MB, supervisor-only. Ring-3
 *     code touching any of this faults (#PF), which is what makes user
 *     programs unable to corrupt kernel memory.
 *   - entries 4..7 -> pool_tables: identity 16..20 MB (the physical
 *     task pool), also supervisor-only, so the loader can write program
 *     images and stacks before they belong to a task.
 *
 * Each user task gets its own page directory (a copy of the kernel's,
 * so kernel code keeps working on a task's CR3 after preemption) with:
 *   - entry 0 -> task_table[slot]: identity 0..1 MB (supervisor) plus
 *     virtual 0x00100000..0x00180000 -> the task's 512 KB physical
 *     slot (user-accessible). This is where ELF programs live; the
 *     link base matches user/linker.ld, so programs run unmodified.
 *   - entry 3 -> task_table2[slot]: virtual 0x00C00000..0x00C04000 ->
 *     the task's 16 KB stack (user-accessible).
 *
 * Everything is static: no page faults are ever serviced by the kernel
 * beyond killing the faulting task. Physical memory assumption: the
 * machine has at least ~20 MB of RAM (QEMU's default is 128 MB). */

#include "mm.h"
#include "types.h"
#include "string.h"

#define PTE_PRESENT  0x00000001u
#define PTE_WRITE    0x00000002u
#define PTE_USER     0x00000004u

/* Supervisor page: present + writable, not user. */
#define PTE_SUP      (PTE_PRESENT | PTE_WRITE)
/* User page: present + writable + user. */
#define PTE_USR      (PTE_PRESENT | PTE_WRITE | PTE_USER)

/* Directory entry: present + writable + user bit set (the page-level
 * U/S flag governs actual access for 4 KB pages; setting it here keeps
 * both interpretations consistent). */
#define PDE_ENTRY    (PTE_PRESENT | PTE_WRITE | PTE_USER)

/* Every table/directory must be 4 KB-aligned: the low 12 bits of a PDE
 * or PTE are flags, not address bits. One row per array keeps each
 * element aligned. */
static uint32_t ident_table[1024]    __attribute__((aligned(4096)));
static uint32_t pool_table[1024]     __attribute__((aligned(4096)));
static uint32_t kernel_dir[1024]     __attribute__((aligned(4096)));

static uint32_t task_dir[MAX_TASKS][1024]    __attribute__((aligned(4096)));
static uint32_t task_table[MAX_TASKS][1024]  __attribute__((aligned(4096)));
static uint32_t task_table2[MAX_TASKS][1024] __attribute__((aligned(4096)));

void mm_init(void)
{
    /* Identity map 0..4 MB, supervisor-only. */
    for (int i = 0; i < 1024; i++)
        ident_table[i] = (uint32_t)i * PAGE_SIZE | PTE_SUP;

    /* Identity map of the physical pool (16..20 MB), supervisor-only.
     * Directory entry 4 covers the whole 4 MB range, so one table of
     * 1024 PTEs maps it exactly. */
    for (int i = 0; i < 1024; i++)
        pool_table[i] = POOL_BASE + (uint32_t)i * PAGE_SIZE | PTE_SUP;
    kernel_dir[4] = (uint32_t)pool_table | PDE_ENTRY;

    kernel_dir[0] = (uint32_t)ident_table | PDE_ENTRY;

    /* Load CR3 and enable paging. The short jmp flushes the prefetch
     * queue so execution resumes through the new mapping. */
    uint32_t cr3 = (uint32_t)kernel_dir;
    __asm__ volatile (
        "movl %0, %%cr3\n\t"
        "movl %%cr0, %%eax\n\t"
        "orl  $0x80000000, %%eax\n\t"
        "movl %%eax, %%cr0\n\t"
        "jmp  1f\n"
        "1:\n"
        :: "r"(cr3) : "eax", "memory"
    );
}

uint32_t mm_kernel_cr3(void)
{
    return (uint32_t)kernel_dir;
}

void mm_task_setup(int slot, uint32_t *code_phys, uint32_t *stack_phys,
                  uint32_t *dir_phys)
{
    uint32_t code  = POOL_BASE + (uint32_t)slot * TASK_STRIDE;
    uint32_t stack = code + SLOT_PAGES * PAGE_SIZE;

    /* Start from the kernel directory (identity + pool) ... */
    for (int i = 0; i < 1024; i++)
        task_dir[slot][i] = kernel_dir[i];

    /* ... then give entry 0 its own table: identity 0..1 MB plus the
     * program slot at virtual 0x00100000. */
    uint32_t *t1 = task_table[slot];
    for (int i = 0; i < 256; i++)
        t1[i] = (uint32_t)i * PAGE_SIZE | PTE_SUP;
    for (int i = 0; i < SLOT_PAGES; i++)
        t1[256 + i] = code + (uint32_t)i * PAGE_SIZE | PTE_USR;
    task_dir[slot][0] = (uint32_t)t1 | PDE_ENTRY;

    /* Entry 3: the task's stack at virtual 0x00C00000. */
    uint32_t *t2 = task_table2[slot];
    for (int i = 0; i < STACK_PAGES; i++)
        t2[i] = stack + (uint32_t)i * PAGE_SIZE | PTE_USR;
    task_dir[slot][3] = (uint32_t)t2 | PDE_ENTRY;

    *code_phys  = code;
    *stack_phys = stack;
    *dir_phys   = (uint32_t)task_dir[slot];
}