#include "command_enum_registry.h"
#include "../../entity_type_enum.h"
#include "../../internal.h"

using NativeEnumProvider = void (*)(void *);
using VectorAllocateFn = void *(*)(u32, u32);
using VectorDeallocateFn = void (*)(void *, u32, int);

static const char *const gamerules =
    "commandBlockOutput "
    "doDaylightCycle "
    "doEntityDrops "
    "doFireTick "
    "doMobLoot "
    "doMobSpawning "
    "doTileDrops "
    "doWeatherCycle "
    "drowningDamage "
    "fallDamage "
    "fireDamage "
    "keepInventory "
    "mobGriefing "
    "pvp "
    "sendcommandfeedback sendCommandFeedback "
    "globalmute globalMute "
    "allowdestructiveobjects allowDestructiveObjects "
    "allowmobs allowMobs";

static NativeEnumProvider provider_for(const char *name) {
    if (streq(name, "itemType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getItemTypeNames);
    }
    if (streq(name, "blockType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getBlockTypeNames);
    }
    if (streq(name, "featureType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getFeatureTypes);
    }
    if (streq(name, "blockSlotType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getBlockSlotTypes);
    }
    if (streq(name, "entitySlotType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getEntitySlotTypes);
    }
    if (streq(name, "enchantmentType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getEnchantmentTypes);
    }
    if (streq(name, "effectType")) {
        return reinterpret_cast<NativeEnumProvider>(SEAM_CommandParser_getEffectTypes);
    }
    return nullptr;
}

static unsigned value_count(const char *values) {
    unsigned count = 0;
    const char *at = values ? values : "";
    while (*at) {
        if (*at != ' ' && (at == values || at[-1] == ' ')) {
            count++;
        }
        at++;
    }
    return count;
}

static int vector_has(NativeVector *vector, const char *target) {
    NativeGstdString *at = reinterpret_cast<NativeGstdString *>(vector->begin);
    NativeGstdString *end = reinterpret_cast<NativeGstdString *>(vector->end);
    while (at && at != end) {
        if (at->handle && streq(reinterpret_cast<const char *>(at->handle), target)) {
            return 1;
        }
        at++;
    }
    return 0;
}

static int vector_append(NativeVector *vector, const char *text) {
    unsigned count = (vector->end - vector->begin) / sizeof(NativeGstdString);
    unsigned capacity = count + 1;
    NativeGstdString *values = static_cast<NativeGstdString *>(
        (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(capacity * sizeof(*values), 0));
    u32 scratch = 0;
    if (!values) {
        return 0;
    }
    zero(values, capacity * sizeof(*values));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&values[count], text, &scratch);
    if (!values[count].handle) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(values, capacity, 0);
        return 0;
    }
    if (count && vector->begin) {
        cp(values, reinterpret_cast<void *>(vector->begin), count * sizeof(*values));
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(vector->begin), (vector->capacity - vector->begin) / sizeof(*values), 0);
    }
    vector->begin = reinterpret_cast<u32>(values);
    vector->end = reinterpret_cast<u32>(values + capacity);
    vector->capacity = vector->end;
    return 1;
}

int command_enum_available(const NativeSchemaParameter *schema) {
    if (!schema) {
        return 0;
    }
    if (native_schema_text(schema->enum_values)[0]) {
        return 1;
    }
    const char *name = native_schema_text(schema->enum_name);
    return provider_for(name) != nullptr || streq(name, "entityType") || streq(name, "gameRuleTypes");
}

int command_enum_build_vector(const NativeSchemaParameter *schema, NativeVector *output) {
    unsigned index = 0;
    if (!output) {
        return 0;
    }
    zero(output, sizeof(*output));
    if (!schema) {
        return 0;
    }
    const char *name;
    name = native_schema_text(schema->enum_name);
    NativeEnumProvider provider;
    provider = provider_for(name);
    if (provider) {
        provider(output);
        if (streq(name, "itemType") && !vector_has(output, "empty_map")) {
            return vector_append(output, "empty_map");
        }
        return 1;
    }
    if (streq(name, "entityType")) {
        entity_type_build_enum(output);
        return output->begin != 0;
    }
    const char *at;
    at = native_schema_text(schema->enum_values);
    if (!at[0] && streq(name, "gameRuleTypes")) {
        at = gamerules;
    }
    unsigned int count;
    count = value_count(at);
    if (!count) {
        return 0;
    }
    NativeGstdString *values;
    values = static_cast<NativeGstdString *>(
        (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(count * sizeof(*values), 0));
    if (!values) {
        return 0;
    }
    zero(values, count * sizeof(*values));
    while (*at && index < count) {
        char token[128];
        u32 scratch = 0;
        unsigned int length = 0;
        while (*at == ' ') {
            at++;
        }
        while (*at && *at != ' ') {
            if (length + 1 >= sizeof(token)) {
                goto failed;
            }
            token[length++] = *at++;
        }
        token[length] = 0;
        if (length) {
            reinterpret_cast<StrCtor>(SEAM_StrCtor)(&values[index], token, &scratch);
            if (!values[index].handle) {
                goto failed;
            }
            index++;
        }
    }
    output->begin = reinterpret_cast<u32>(values);
    output->end = reinterpret_cast<u32>(values + index);
    output->capacity = reinterpret_cast<u32>(values + count);
    return 1;
failed:
    while (index) {
        if (values[--index].handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&values[index]);
        }
    }
    reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(values, count, 0);
    return 0;
}

void command_enum_visit(const NativeSchemaParameter *schema, CommandEnumVisitor visitor, void *context) {
    NativeVector vector;
    if (!visitor || !command_enum_build_vector(schema, &vector)) {
        return;
    }
    NativeGstdString *at = reinterpret_cast<NativeGstdString *>(vector.begin);
    NativeGstdString *end;
    end = reinterpret_cast<NativeGstdString *>(vector.end);
    while (at && at != end) {
        if (at->handle) {
            visitor(reinterpret_cast<const char *>(at->handle), context);
        }
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(at++);
    }
    if (vector.begin) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(vector.begin), (vector.capacity - vector.begin) / sizeof(NativeGstdString), 0);
    }
}
