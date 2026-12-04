#ifndef NUMC3DS_REMAPPING_LAYOUT_H
#define NUMC3DS_REMAPPING_LAYOUT_H

#include "rt.h"

struct RemappingKeys {
    int *begin, *end, *capacity;
};
struct Keymapping {
    u32 action;
    RemappingKeys keys;
};
struct KeymappingVector {
    Keymapping *begin, *end, *capacity;
};
struct GamePadRemappingLayout {
    void *vtable;
    KeymappingVector current;
    KeymappingVector defaults;
    int controller_type;
};

GamePadRemappingLayout *remapping_layout(void *options);
void *remapping_options();
Keymapping *remapping_find(KeymappingVector *vector, const char *action);
void remapping_vector_copy(KeymappingVector *destination, const KeymappingVector *source);
void remapping_vector_destroy(KeymappingVector *vector);
void remapping_assign(void *options, const char *action, int key);
void remapping_reset_action(void *options, const char *action);
void remapping_reset_all(void *options);
const char *remapping_slot_action(unsigned slot);
void remapping_layout_append_properties(void *options, void *properties);
int remapping_layout_install();

#endif
