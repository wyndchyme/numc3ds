ENTRY(numc3ds_startup_before_heaps)
SECTIONS
{
    . = NUMC3DS_STARTUP_BASE;
    .startup :
    {
        KEEP(*(.entry))
        *(.text*)
        *(.rodata*)
    }
    /* rodata padding, made RWX by the startup routine on Old 3DS */
    . = NUMC3DS_CAVE_BASE;
    .old3ds_cave :
    {
        KEEP(*(.old3ds_cave.text))
    }
    .old3ds_cave_bss (NOLOAD) :
    {
        *(.old3ds_cave.bss)
    }
    /DISCARD/ : { *(.ARM.attributes) *(.comment) *(.note*) *(.eh_frame*) }
}
