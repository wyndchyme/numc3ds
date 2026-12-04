ENTRY(numc3ds_entry)

SECTIONS
{
    . = 0;
    .native :
    {
        KEEP(*(.entry))
        *(.text*)
        *(.rodata*)
        *(.data*)
        . = ALIGN(4);
        __heliboard_init_array_start = .;
        KEEP(*(.init_array*))
        __heliboard_init_array_end = .;
        *(.got*)
        *(.state*)
        *(.bss*)
        *(COMMON)
    }

    .ARM.extab : { *(.ARM.extab*) }
    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    }

    /DISCARD/ :
    {
        *(.ARM.attributes)
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
