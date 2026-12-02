/* The ROM is seen at 0x00000000; the CPU starts at its P2 alias 0xA0000000.
 * Code is linked at the P1 (cached) alias 0x80000000 and start.S jumps there.
 * Writable data lives in the 16 KiB that the boot ROM owns at the bottom of
 * main RAM, below 0x8C004000; 0x8C004000-0x8C008000 belongs to multi-disc games. */
OUTPUT_ARCH(sh)
ENTRY(_reset)
MEMORY {
    rom (rx)  : ORIGIN = 0x80000000, LENGTH = 2M
    ram (rwx) : ORIGIN = 0x8C000100, LENGTH = 0x3F00
}
SECTIONS {
    .text : {
        KEEP(*(.text.reset))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > rom
    .data : {
        _data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        _data_end = .;
    } > ram AT > rom
    _data_load = LOADADDR(.data);
    .bss (NOLOAD) : {
        _bss_start = .;
        *(.bss .bss.*) *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > ram
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
