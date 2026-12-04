ENTRY(numc3ds_bootstrap)

SECTIONS
{
    . = NUMC3DS_BOOTSTRAP_BASE;
    .bootstrap :
    {
        KEEP(*(.entry))
        KEEP(*(.patch_targets))
        *(.text*)
        *(.rodata*)
        *(.data*)
        *(.bss*)
        *(COMMON)
    }

    /DISCARD/ :
    {
        *(.ARM.attributes)
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
