/* Qwnix userspace link script.
 *
 * Programs are ET_EXEC linked at the fixed base USER_AREA_BASE
 * (0x100000). The kernel's ELF loader places every PT_LOAD segment at
 * its p_vaddr, so the base here must match USER_AREA_BASE in
 * kernel/proc.c - absolute references baked into the program (the
 * entry point, string and data pointers) are only valid there. */

ENTRY(_start)

SECTIONS
{
    . = 0x00100000;

    .text ALIGN(16) : {
        *(.text)
        *(.text.*)
    }
    .rodata ALIGN(16) : {
        *(.rodata)
        *(.rodata.*)
        *(.data.rel.ro)
        *(.data.rel.ro.*)
        *(.got)
        *(.got.plt)
    }
    .data ALIGN(16) : {
        *(.data)
        *(.data.*)
    }
    .bss ALIGN(16) : {
        *(.bss)
        *(.bss.*)
        *(COMMON)
    }

    /DISCARD/ : {
        *(.comment)
        *(.note.*)
        *(.eh_frame)
    }
}