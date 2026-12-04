#ifndef NUMC3DS_ACHIEVEMENT_RESTORE_H
#define NUMC3DS_ACHIEVEMENT_RESTORE_H

using numc3ds_achievement_u32 = unsigned int;

void numc3ds_register_iron_golem_and_leader(void *achievement_vector, numc3ds_achievement_u32 *achievement_id,
                                            const char *localization_key) asm("numc3ds_register_iron_golem_and_leader");
void numc3ds_wolf_on_tame(void *wolf) asm("numc3ds_wolf_on_tame");

#endif
