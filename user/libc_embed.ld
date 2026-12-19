/* Link script for the libc blob that cc embeds into every program it
 * compiles (Qwnix milestone A).
 *
 * The blob is linked at a FIXED base (LIBC_BASE = 0x160000) inside the
 * 512 KiB task slot (0x100000..0x180000), above the region user code
 * occupies. Because the base is fixed, libc's internal absolute
 * references - the .bss heap, the "(null)" literal, inter-function calls
 * resolved at link time - are all baked in correctly, and cc can emit
 * calls to libc functions at their known absolute addresses without any
 * relocations.
 *
 * .text/.rodata/.data are placed contiguously so the file-backed image
 * is one block; .bss (the 64 KiB heap) follows as the zero-filled tail.
 * cc emits this as a single PT_LOAD: p_vaddr = 0x160000, p_filesz = the
 * embedded bytes, p_memsz = filesz + bss (the loader zeroes the tail). */

SECTIONS
{
    . = 0x00160000;

    .text ALIGN(16) : { *(.text*) }
    .rodata ALIGN(16) : {
        *(.rodata*)
        *(.data.rel.ro*)
        *(.got*)
    }
    .data ALIGN(16) : { *(.data*) }
    .bss ALIGN(16) : { *(.bss*) *(COMMON) }

    /DISCARD/ : {
        *(.comment)
        *(.note.*)
        *(.eh_frame)
    }
}