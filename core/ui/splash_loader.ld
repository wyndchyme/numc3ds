ENTRY(numc3ds_build_splashes)

SECTIONS
{
    . = NUMC3DS_SPLASH_BASE;
    .splash_loader :
    {
        KEEP(*(.entry))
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
