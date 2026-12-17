/* Qwnix linker script.
 *
 * The kernel is linked at 0x10000 (64 KiB). The two-stage boot loader
 * loads it there in real mode (below 1 MiB, so no A20 games needed),
 * then switches to protected mode and jumps to kernel_start.
 * Portable syntax: works with both GNU ld and lld. */

ENTRY(kernel_start)

SECTIONS
{
    . = 0x10000;

    .text ALIGN(4K) : {
        /* .text.entry holds kernel_start and must come first: the
         * stage-2 loader jumps to the base of the image (0x10000). */
        *(.text.entry)
        *(.text)
        *(.text.*)
    }

    .rodata ALIGN(4K) : { *(.rodata*) }

    .data ALIGN(4K) : { *(.data) }

    .bss ALIGN(4K) : {
        /* The boot loader only copies file-backed sections, so the
         * kernel entry point zeroes [__bss_start, __bss_end) itself. */
        __bss_start = .;
        *(COMMON) *(.bss)
        __bss_end = .;
    }
}