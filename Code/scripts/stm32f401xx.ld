/* Set the ELF entry point to the startup assembly's reset routine. */
ENTRY(Reset_Handler)

/* The STM32F401CC has 256 KiB of Flash and 64 KiB of SRAM. */
MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}

/* The initial stack pointer is just above SRAM. The stack grows downward. */
_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    /* On a Flash boot the CPU gets its initial stack pointer and reset address
       from the first two vector entries. KEEP protects the startup table from
       linker garbage collection. Executable code and constants follow in Flash. */
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
    .text : { *(.text .text.*) *(.rodata .rodata.*) } > FLASH
    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM.exidx : { *(.ARM.exidx* .gnu.linkonce.armexidx.*) } > FLASH

    /* runtime.cpp walks these Flash arrays before main. KEEP preserves the
       initialization pointers and SORT_BY_INIT_PRIORITY orders priority entries. */
    .preinit_array :
    {
        . = ALIGN(4);
        __preinit_array_start = .;
        KEEP(*(.preinit_array))
        __preinit_array_end = .;
    } > FLASH

    .init_array :
    {
        . = ALIGN(4);
        __init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } > FLASH

    /* Initialized writable variables run in SRAM. Their initial bytes are
       stored in Flash and copied by Reset_Handler from _sidata to _sdata.._edata.
       Align the bounds to four bytes because startup copies one word at a time. */
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT> FLASH
    _sidata = LOADADDR(.data);

    /* Zero-initialized storage, including the sample and row buffers, occupies
       SRAM only. Reset_Handler clears the range from _sbss to _ebss in words. */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /DISCARD/ : { *(.note.GNU-stack) }
}

/* Fail at link time if static allocations leave less than 2 KiB for the stack. */
ASSERT(_ebss <= _estack - 2048, "Less than 2 KiB available for stack")
