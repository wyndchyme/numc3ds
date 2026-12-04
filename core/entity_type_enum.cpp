#include "entity_type_enum.h"
#include "internal.h"
#include "commands/native_types.h"

using VectorAllocateFn = void *(*)(u32, u32);
using EntityTypeFromStringFn = int (*)(NativeGstdString *);

struct EntityIdNamePair {
    int id;
    const char *name;
};

static const EntityIdNamePair entity_types[] = {
    {0x13e, "armor_stand"},
    {0x400050, "arrow"},
    {0x8113, "bat"},
    {0xb2b, "blaze"},
    {0x5a, "boat"},
    {0x40b28, "cave_spider"},
    {0x80062, "chest_minecart"},
    {0x130a, "chicken"},
    {0x80064, "command_block_minecart"},
    {0x130b, "cow"},
    {0xb21, "creeper"},
    {0x205318, "donkey"},
    {0x400067, "dragon_fireball"},
    {0x400052, "egg"},
    {0xb32, "elder_guardian"},
    {0x10b34, "ender_dragon"},
    {0x47, "ender_pearl"},
    {0xb26, "enderman"},
    {0xb36, "endermite"},
    {0xb68, "evoker"},
    {0x46, "eye_of_ender_signal"},
    {0x42, "falling_block"},
    {0x400056, "fireball"},
    {-1, "fishing_hook"},
    {0xb29, "ghast"},
    {0xb31, "guardian"},
    {0x80060, "hopper_minecart"},
    {0x205317, "horse"},
    {0x30b2f, "husk"},
    {0x314, "iron_golem"},
    {0x40, "item"},
    {0x5d, "lightning_bolt"},
    {0x131c, "llama"},
    {0xb2a, "magma_cube"},
    {0x80054, "minecart"},
    {0x1310, "mooshroom"},
    {0x205319, "mule"},
    {0x5316, "ocelot"},
    {0x130c, "pig"},
    {0x131d, "polar_bear"},
    {0x1312, "rabbit"},
    {0x130d, "sheep"},
    {0xb35, "shulker"},
    {0x40b27, "silverfish"},
    {0x110b22, "skeleton"},
    {0x215b1a, "skeleton_horse"},
    {0xb25, "slime"},
    {-1, "small_fireball"},
    {0x315, "snow_golem"},
    {0x400051, "snowball"},
    {0x40b23, "spider"},
    {0x400058, "splash_potion"},
    {0x2311, "squid"},
    {0x110b2e, "stray"},
    {0x41, "tnt"},
    {0x80061, "tnt_minecart"},
    {0xb69, "vex"},
    {0x30f, "villager"},
    {0x40b37, "vindicator"},
    {0xb2d, "witch"},
    {0xb39, "wither"},
    {0x110b30, "wither_skeleton"},
    {-1, "wither_skull"},
    {-1, "wither_skull_dangerous"},
    {0x530e, "wolf"},
    {0x400044, "xp_bottle"},
    {0x45, "xp_orb"},
    {0x30b20, "zombie"},
    {0x215b1b, "zombie_horse"},
    {0x10b24, "zombie_pigman"},
    {0x30b2c, "zombie_villager"},
};

enum { ENTITY_TYPE_COUNT = sizeof(entity_types) / sizeof(entity_types[0]) };

static char entity_name_fold(char value) {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

static int entity_name_equal(const char *left, const char *right) {
    while (*left && *right) {
        if (entity_name_fold(*left++) != entity_name_fold(*right++)) {
            return 0;
        }
    }
    return *left == *right;
}

u32 entity_type_build_enum(void *output) {
    if (!output) {
        return 0;
    }
    zero(output, sizeof(NativeVector));
    unsigned int count = ENTITY_TYPE_COUNT;
    u32 *memory = static_cast<u32 *>(
        (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(count * sizeof(NativeGstdString), 0));
    if (!memory) {
        return 0;
    }
    zero(memory, count * sizeof(NativeGstdString));
    NativeGstdString *values = reinterpret_cast<NativeGstdString *>(memory);
    for (unsigned index = 0; index < count; index++) {
        u32 scratch = 0;
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&values[index], entity_types[index].name, &scratch);
    }
    static_cast<NativeVector *>(output)->begin = reinterpret_cast<u32>(values);
    static_cast<NativeVector *>(output)->end = reinterpret_cast<u32>(values + count);
    static_cast<NativeVector *>(output)->capacity = reinterpret_cast<u32>(values + count);
    return 0;
}

int entity_type_enum_contains(const char *name) {
    if (!name) {
        return 0;
    }
    for (unsigned i = 0; i < ENTITY_TYPE_COUNT; i++) {
        if (entity_name_equal(entity_types[i].name, name)) {
            return 1;
        }
    }
    return 0;
}

int entity_type_resolve_name(const char *name) {
    NativeGstdString value;
    u32 scratch = 0;
    if (!name || !name[0]) {
        return -1;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&value, name, &scratch);
    int result = reinterpret_cast<EntityTypeFromStringFn>(SEAM_EntityTypeFromString)(&value);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&value);
    if (result > 1) {
        return result;
    }

    for (unsigned i = 0; i < ENTITY_TYPE_COUNT; i++) {
        if (entity_types[i].id > 1 && entity_name_equal(entity_types[i].name, name)) {
            return entity_types[i].id;
        }
    }
    if (entity_name_equal(name, "pig_zombie") || entity_name_equal(name, "zombiepigman")) {
        return 0x010b24;
    }
    if (entity_name_equal(name, "magmacube")) {
        return 0x000b2a;
    }
    if (entity_name_equal(name, "irongolem")) {
        return 0x000314;
    }
    if (entity_name_equal(name, "snowgolem")) {
        return 0x000315;
    }
    if (entity_name_equal(name, "cavespider")) {
        return 0x040b28;
    }
    if (entity_name_equal(name, "skeletonhorse")) {
        return 0x215b1a;
    }
    if (entity_name_equal(name, "zombiehorse")) {
        return 0x215b1b;
    }
    if (entity_name_equal(name, "witherskeleton")) {
        return 0x110b30;
    }
    if (entity_name_equal(name, "elderguardian")) {
        return 0x000b32;
    }
    if (entity_name_equal(name, "polarbear")) {
        return 0x00131d;
    }
    return -1;
}

const char *entity_type_name_from_id(int entity_type) {
    for (unsigned i = 0; i < ENTITY_TYPE_COUNT; i++) {
        if (entity_types[i].id > 1 && entity_types[i].id == entity_type) {
            return entity_types[i].name;
        }
    }
    return nullptr;
}

int entity_type_from_legacy_id(int entity_type) {
    for (unsigned index = 0; index < ENTITY_TYPE_COUNT; index++) {
        int actual = entity_types[index].id;
        if (actual > 1 && ((actual ^ entity_type) & 0xff) == 0) {
            return actual;
        }
    }
    return 1;
}

void entity_type_visit_names(EntityTypeNameVisitor visitor, void *context) {
    if (!visitor) {
        return;
    }
    for (unsigned index = 0; index < ENTITY_TYPE_COUNT; index++) {
        visitor(entity_types[index].name, context);
    }
}
