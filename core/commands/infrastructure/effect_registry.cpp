#include "util/native_tree.h"
#include "../effect_registry.h"
#include "../native_types.h"
#include "../../internal.h"

enum {
    EFFECT_NODE_NAME = 0x10,
    EFFECT_NODE_VALUE = 0x14,
};

/* MobEffect */
struct MobEffectView {
    u8 reserved00[0x4];
    int id;
};

static_assert(offsetof(MobEffectView, id) == 0x4, "MobEffectView.id");

using MobEffectNameMapLowerBoundFn = void (*)(void *, void *, void *);
using StringCompareFn = int (*)(const NativeGstdString *, const NativeGstdString *);

int native_effect_id_from_name(const char *name) {
    NativeGstdString value;
    u32 scratch = 0;
    u32 node = 0;
    int id = -1;
    if (!name || !name[0]) {
        return -1;
    }
    zero(&value, sizeof(value));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&value, name, &scratch);
    reinterpret_cast<MobEffectNameMapLowerBoundFn>(SEAM_MobEffectNameMap_lowerBound)(
        &node, reinterpret_cast<void *>(SEAM_MobEffect_nameMap), &value);
    void *header = reinterpret_cast<NativeTreeView *>(SEAM_MobEffect_nameMap)->sentinel;
    if (node && reinterpret_cast<void *>(node) != header &&
        reinterpret_cast<StringCompareFn>(SEAM_gstd_string_compare)(
            &value, reinterpret_cast<NativeGstdString *>(node + EFFECT_NODE_NAME)) == 0) {
        void *effect = *reinterpret_cast<void **>(node + EFFECT_NODE_VALUE);
        if (effect) {
            id = static_cast<const MobEffectView *>(effect)->id;
        }
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&value);
    return id;
}
