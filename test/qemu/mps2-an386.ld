/* Memory layout of QEMU's mps2-an386 (Cortex-M4) machine for the QEMU tests.
 * QEMU loads the ELF segments directly into RAM, at their load addresses (equal to the run-time
 * addresses here), so .data doesn't need to be copied at startup. */
MEMORY
{
    SSRAM1 (rwx) : ORIGIN = 0x00000000, LENGTH = 4M /* code, starts with the vector table */
    SSRAM23 (rwx) : ORIGIN = 0x20000000, LENGTH = 4M /* data and stack, in the bit-band region */
}

ENTRY(reset_handler)

__stack_top = ORIGIN(SSRAM23) + LENGTH(SSRAM23);

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } > SSRAM1

    .ARM.exidx :
    {
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    } > SSRAM1

    /* the bit-band test objects, at the start of the SRAM bit-band region (0x2000'0000),
     * so that the expected alias addresses are known (see check_trace.py) */
    .bitband (NOLOAD) :
    {
        KEEP(*(.bitband))
        /* the register array test object, right after the register (at 0x2000'0004) */
        KEEP(*(.bitband.array))
    } > SSRAM23

    .data :
    {
        *(.data .data.*)
    } > SSRAM23

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        __bss_start__ = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end__ = .;
    } > SSRAM23

    /* the expected alias addresses (check_trace.py) need the bit-band test objects at the start;
     * .bitband isn't zeroed at startup, QEMU's RAM is, and the tests assign it before use */
    ASSERT(ADDR(.bitband) == ORIGIN(SSRAM23), ".bitband must start the SRAM bit-band region")

    /* the heap (newlib's _sbrk) grows from the end of .bss towards the stack */
    . = ALIGN(8);
    PROVIDE(end = .);
    PROVIDE(__end__ = .);
}
