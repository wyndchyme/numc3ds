#ifndef NUMC3DS_SKIN_PICKER_HOOKS_H
#define NUMC3DS_SKIN_PICKER_HOOKS_H

enum { SKIN_REPOSITORY_DLC = 1, SKIN_REPOSITORY_CUSTOM = 2 };

int skin_picker_hooks_install();
void *skin_picker_get_repository();
bool skin_picker_is_custom_pack(const void *pack);
void *skin_picker_first_registered_skin(void *repo);
int skin_picker_resolve_pack_metadata(void *repo, const char *serialized_name, unsigned *pack_index, int *enabled);
int skin_picker_resolve_skin_metadata(void *repo, const char *pack_name, const char *skin_name,
                                      const char *localization_name, unsigned *pack_index, unsigned *skin_index,
                                      int *pack_enabled, int *skin_enabled);
int skin_picker_append_pack(void *repo, void *pack, int repository_type);
int skin_picker_register_custom_pack(void *repo, void *pack);

#endif
