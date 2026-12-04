/* old 3DS perf stubs
 * 
 * live in the rodata padding (SEAM_Old3DS_caveBase), only reached on old 3DS: old3ds_startup.cpp points calls + vtable
 * slots here once it knows the console. all keep the game's register conventions, each notes what it replaces/clobbers */
#include "../../core/seams.h"

    .syntax unified
    .arch armv6k
    .fpu vfpv2
    .arm
    .section .old3ds_cave.text, "awx", %progbits
    .align 2

/* ---------------------------------------------------------------- mob tick throttle (servers only)
 * replaces 'blx r2' at SEAM_Level_tickEntity_call (r0 = entity, r2 = its tick)
 * on client levels non-player entities tick every other frame, server still sims them
 * toggle slots are owner tagged so two entities hashing to one slot both tick full rate
 * also notes if the local level is a client level, for the cpu time switch below */
    .global old3ds_mob_tick
old3ds_mob_tick:
    ldr     r12, [r0, #416]             @ entity level
    cmp     r12, #0
    bxeq    r2
    add     r12, r12, #0x1600
    ldrsb   r12, [r12, #0x74]           @ Level::isClientSide
    adr     r3, on_server
    str     r12, [r3]
    cmp     r12, #0
    bxeq    r2
    ldr     r12, [r0]
    ldr     r12, [r12, #4]
    ldr     r3, =SEAM_Player_familyVfunc
    cmp     r12, r3                     @ players (local and remote) are never skipped here
    bxeq    r2
    push    {r4}
    ldr     r12, =mob_toggle
    eor     r3, r0, r0, lsr #7
    lsr     r3, r3, #4
    and     r3, r3, #127
    add     r12, r12, r3, lsl #2
    ldr     r4, [r12]
    bic     r3, r4, #1
    cmp     r3, r0
    orrne   r4, r0, #1                  @ new owner: tick now
    eoreq   r4, r4, #1
    str     r4, [r12]
    tst     r4, #1
    pop     {r4}
    bxne    r2
    bx      lr
    .ltorg

/* ---------------------------------------------------------------- CPU time (singleplayer 80%, servers 30%)
 * Luma3DS-MC-CPU80 raises the core 1 limit, stock Luma stays at 30% so asking is harmless
 * net services share core 1 so servers stay at 30 */
cpu_set:                                @ r0 = percent
    push    {r0-r3, r12, lr}
    ldr     r1, cpu_current
    cmp     r1, r0
    beq     1f
    str     r0, cpu_current
    bl      SEAM_Sdk_setAppCpuTimeLimit
1:  pop     {r0-r3, r12, lr}
    bx      lr

/* replaces the HUD tick's 'bl SEAM_InGamePlayScreen_updateMapData', in a world: pick the limit, then run the
 * minimap throttle */
    .global old3ds_hud_tick
old3ds_hud_tick:
    push    {r0-r3, lr}
    ldr     r1, frame_count
    str     r1, last_hud_frame
    ldr     r1, on_server
    cmp     r1, #0
    movne   r0, #30
    ldreq   r0, cpu_percent
    bl      cpu_set
    pop     {r0-r3, lr}
    b       old3ds_minimap

/* bottom render pass prepare slot, counts frames; 60 frames without a HUD tick means menus or loading, where the
 * game is back at 30%, Continues into the bottom-screen throttle */
    .global old3ds_frame
old3ds_frame:
    push    {r0-r3, lr}
    ldr     r1, frame_count
    add     r1, r1, #1
    str     r1, frame_count
    ldr     r2, last_hud_frame
    sub     r1, r1, r2
    cmp     r1, #60
    movhi   r0, #30
    movhi   r1, #1
    strhi   r1, on_server
    blhi    cpu_set
    pop     {r0-r3, lr}
    b       old3ds_bottom_prepare

cpu_percent:    .word 80
cpu_current:    .word 30
on_server:      .word 0
frame_count:    .word 0
last_hud_frame: .word 0

/* ---------------------------------------------------------------- world-gen animals
 * replaces 'bl SEAM_Spawner_populateMobs' in chunk post-processing: no new animals once the 5 category counts
 * (r0 + 8, ten words) hit 40, same cap as the tick spawner below */
    .global old3ds_populate
old3ds_populate:
    push    {r4, r5, r6}
    add     r4, r0, #8
    mov     r5, #0
    mov     r6, #10
1:  ldr     r12, [r4], #4
    add     r5, r5, r12
    subs    r6, r6, #1
    bne     1b
    cmp     r5, #40
    pop     {r4, r5, r6}
    bxge    lr
    b       SEAM_Spawner_populateMobs

/* ---------------------------------------------------------------- mob cap
 * NuMC3DS lifts the per-category cap but on old 3DS each mob eats ~30 KB of main heap, so stop at 40 total
 * (category counts at fp + 8 .. fp + 24). replaces 'cmp r0, #0' / 'cmp r9, #0' after the cap query,
 * full world reads as "category full" */
    .global old3ds_cap_r0
old3ds_cap_r0:
    push    {r1, r2, lr}
    bl      mob_total
    cmp     r1, #40
    movge   r0, #0
    pop     {r1, r2, lr}
    cmp     r0, #0
    bx      lr

    .global old3ds_cap_r9
old3ds_cap_r9:
    push    {r1, r2, lr}
    bl      mob_total
    cmp     r1, #40
    movge   r9, #0
    pop     {r1, r2, lr}
    cmp     r9, #0
    bx      lr

mob_total:
    ldr     r1, [fp, #8]
    ldr     r2, [fp, #12]
    add     r1, r1, r2
    ldr     r2, [fp, #16]
    add     r1, r1, r2
    ldr     r2, [fp, #20]
    add     r1, r1, r2
    ldr     r2, [fp, #24]
    add     r1, r1, r2
    bx      lr

/* ---------------------------------------------------------------- remote players
 * RemotePlayer tick slot: other players tick at half rate (their position still comes from the server) */
    .global old3ds_remote_player_tick
old3ds_remote_player_tick:
    push    {r4}
    ldr     r12, =remote_toggle
    eor     r3, r0, r0, lsr #7
    lsr     r3, r3, #4
    and     r3, r3, #63
    add     r12, r12, r3, lsl #2
    ldr     r4, [r12]
    bic     r3, r4, #1
    cmp     r3, r0
    orrne   r4, r0, #1
    eoreq   r4, r4, #1
    str     r4, [r12]
    tst     r4, #1
    pop     {r4}
    bne     SEAM_RemotePlayer_tick
    mov     r0, #0
    bx      lr
    .ltorg

/* ---------------------------------------------------------------- bottom screen 1 frame in 3
 * bottom pass still selects its target every frame (or its draws leak to the top screen), only the clear + UI draw
 * get skipped on 2 of 3 */
old3ds_bottom_prepare:
    ldr     r12, bottom_frame
    add     r12, r12, #1
    cmp     r12, #3
    movhs   r12, #0
    str     r12, bottom_frame
    b       SEAM_BottomScreenPass_prepare

    .global old3ds_bottom_clear
old3ds_bottom_clear:
    ldr     r12, bottom_frame
    cmp     r12, #0
    beq     SEAM_RenderTarget_clear
    bx      lr

    .global old3ds_bottom_render
old3ds_bottom_render:
    ldr     r12, bottom_frame
    cmp     r12, #0
    beq     SEAM_BottomScreenPass_render
    bx      lr

bottom_frame:   .word 0

/* ---------------------------------------------------------------- far away entities
 * called from the entity dispatcher: r7 -> camera relative pos, r5 = dispatcher, r6 = entity
 * past 8 blocks no armor. skin overlays (jacket, sleeves, pants, hat) only for the 2 tracked entities
 * ([r5 + 36], [r5 + 40]: local player and camera entity) */
    .global old3ds_entity_distance
old3ds_entity_distance:
    vldmia  r7, {s2-s4}
    vmul.f32 s5, s2, s2
    vmla.f32 s5, s3, s3
    vmla.f32 s5, s4, s4
    vldr    s6, far_squared
    mov     r0, #0
    vcmp.f32 s5, s6
    vmrs    APSR_nzcv, fpscr
    movgt   r0, #1
    str     r0, entity_far
    mov     r0, #1
    ldr     r12, [r5, #36]
    cmp     r12, r6
    ldrne   r12, [r5, #40]
    cmpne   r12, r6
    moveq   r0, #0
    str     r0, entity_overlays_off
    ldr     r0, [r4]                    @ replaced instruction
    bx      lr

    .global old3ds_entity_clear
old3ds_entity_clear:
    mov     r0, #0
    str     r0, entity_far
    str     r0, entity_overlays_off
    ldr     r0, [r4]                    @ replaced instruction
    bx      lr

    .global old3ds_armor
old3ds_armor:
    ldr     r12, entity_far
    cmp     r12, #0
    mvnne   r0, #0
    bxne    lr
    b       SEAM_MobRenderer_renderArmor

    .global old3ds_player_overlays
old3ds_player_overlays:
    ldr     r12, entity_overlays_off
    cmp     r12, #0
    bne     SEAM_PlayerModel_render_overlaysEnd
    vmov.f32 s0, s16                    @ replaced instruction
    b       SEAM_PlayerModel_render_overlaysResume

far_squared:            .float 64.0
entity_far:             .word 0
entity_overlays_off:    .word 0

/* ---------------------------------------------------------------- block entities and sign text
 * The block-entity range drops from 32 to 24 blocks (rangeSquared literal); sign text only renders within
 * 8 blocks */
    .global old3ds_block_entity_distance
old3ds_block_entity_distance:
    vmov    r0, s0                      @ squared distance, replaced instruction
    ldr     r12, sign_text_squared
    cmp     r0, r12
    movgt   r12, #1
    movle   r12, #0
    str     r12, block_entity_far
    bx      lr

    .global old3ds_block_entity_render
old3ds_block_entity_render:
    str     lr, saved_lr
    bl      SEAM_BlockEntityRenderDispatcher_render
    mov     r12, #0
    str     r12, block_entity_far
    ldr     pc, saved_lr

    .global old3ds_sign_text
old3ds_sign_text:
    ldr     r12, block_entity_far
    cmp     r12, #0
    bxne    lr
    b       SEAM_SignRenderer_renderText

sign_text_squared:      .word 0x42800000      @ 64.0f
block_entity_far:       .word 0
saved_lr:               .word 0

/* ---------------------------------------------------------------- minimap at one update in three */
old3ds_minimap:
    ldr     r12, minimap_count
    add     r12, r12, #1
    cmp     r12, #3
    movhs   r12, #0
    str     r12, minimap_count
    bxne    lr
    b       SEAM_InGamePlayScreen_updateMapData

minimap_count:  .word 0

/* ---------------------------------------------------------------- old 3DS sound bank (romfs/sounds) */
    .global old3ds_sound_bank_name
old3ds_sound_bank_name: .asciz "CombinedAudioOld3DS.bin"
    .align 2

    .section .old3ds_cave.bss, "aw", %nobits
    .align 4
mob_toggle:     .space 128 * 4
remote_toggle:  .space 64 * 4
