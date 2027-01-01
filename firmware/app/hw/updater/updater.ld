/* The updater runs from RAM, from the first byte: updater_start() copies it there and jumps to its vector table. */
ENTRY(Reset_Handler)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 32K }
_estack = 0x20007FF0;
SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text .text.* .rodata .rodata.*) . = ALIGN(4); } > RAM
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > RAM
    .data : ALIGN(4) { _sdata = .; *(.data .data.*) . = ALIGN(4); _edata = .; } > RAM
    _sidata = _sdata;                       /* already in its place */
    .bss (NOLOAD) : ALIGN(4) { _sbss = .; *(.bss .bss.* COMMON) . = ALIGN(4); _ebss = .; } > RAM
    ASSERT(_edata - 0x20000000 <= 0x4000, "the updater does not fit into UPDATER_LEN")
    ASSERT(_ebss + 4K <= _estack, "not enough room for the stack")
    /DISCARD/ : { *(.init .fini .init_array* .fini_array* .preinit_array* .comment) }
}
