/* AT32F415CCT7. 0x08000000 bootloader, 0x0803F000 settings of this firmware, 0x0803F800 factory page:
 * the firmware occupies nothing outside the FLASH region below. */
ENTRY(Reset_Handler)
MEMORY
{
    FLASH (rx) : ORIGIN = 0x08007800, LENGTH = 0x0803F000 - 0x08007800
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 32K
}
_estack = 0x20007FF0;                   /* the bootloader checks (SP & 0x2FFF8000) == 0x20000000 */
_stack_min = 4K;
PROVIDE(_app_end = 0x0803B000);         /* UPDATER_ADDR: above it lies the copy of the updater during an update. 150P: 0x0803E800 from the Makefile; the settings sector of this firmware is there */
SECTIONS
{
    .text : {
        KEEP(*(.vectors))
        *(.text .text.* .rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > FLASH
    .data : ALIGN(4) { _sdata = .; *(.data .data.*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
    _sidata = LOADADDR(.data);
    .bss (NOLOAD) : ALIGN(4) { _sbss = .; *(.bss .bss.* COMMON) . = ALIGN(4); _ebss = .; } > RAM
    ASSERT(_ebss + _stack_min <= _estack, "not enough room for the stack")
    ASSERT(_sidata + SIZEOF(.data) <= _app_end, "the image overlaps the settings sector")
    /DISCARD/ : { *(.init .fini .init_array* .fini_array* .preinit_array* .comment) }
}
