#include "commands/command_origin_vtable.h"
#include "../native_property_bag.h"
#include "../native_registry.h"
#include "../../internal.h"
#include "../../util/native_json.h"
#include "../../entity/entity_display_name.h"

using JsonDoubleFn = double(__attribute__((pcs("aapcs-vfp"))) *)(void *);
using JsonDoubleCtorFn = void *(__attribute__((pcs("aapcs-vfp"))) *)(void *, double);
using OriginPointerFn = void *(*)(void *);
using LevelFetchEntityFn = void *(*)(void *, u32, u32, u32, u32);
using CommandTargetFromPropertyBagFn = void (*)(void *, void *, void *, void *);
using CommandTargetMatchCountFn = int (*)(void *);
using FunctionWrapperManagerFn = void (*)(void *, void *, int);
using AllocatorDeallocateFn = void (*)(void *, unsigned, int);
using EntityUniqueIdFn = const u32 *(*)(void *);
using JsonValueCtorFn = void *(*)(void *, int);
using JsonDtorFn = void (*)(void *);
using GstdSnprintfFn = int (*)(char *, u32, const char *, ...);

static void command_target_destroy(NativeCommandTarget *target) {
    u8 *cursor = reinterpret_cast<u8 *>(target->resolvers.begin);
    u8 *end = reinterpret_cast<u8 *>(target->resolvers.end);
    if (target->matches.begin) {
        reinterpret_cast<AllocatorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(target->matches.begin),
            (target->matches.capacity - target->matches.begin) / sizeof(void *), 0);
    }
    while (cursor != end) {
        FunctionWrapperManagerFn manager = *reinterpret_cast<FunctionWrapperManagerFn *>(cursor + 8);
        if (manager) {
            manager(cursor, cursor, 3);
        }
        cursor += 16;
    }
    if (target->resolvers.begin) {
        reinterpret_cast<AllocatorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(target->resolvers.begin),
            (target->resolvers.capacity - target->resolvers.begin) / 16, 0);
    }
}

static void *bag_member(void *object, const char *name) {
    NativeGstdString key = {};
    u32 scratch = 0;
    if (!object || !name) {
        return nullptr;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&key, name, &scratch);
    void *value = native_json_value_find(object, &key);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&key);
    return value;
}

static void *parameter_value(void *bag, const char *name) {
    if (!bag) {
        return nullptr;
    }
    void *value = bag_member(static_cast<u8 *>(bag) + SEAM_CommandPropertyBag_jsonOffset, name);
    if (!value || native_json_value_is_null(value)) {
        return nullptr;
    }
    return value;
}

static void set_parameter_value(void *bag, const char *name, void *value) {
    NativeGstdString key;
    u32 scratch = 0;
    if (!bag || !name || !value) {
        return;
    }
    zero(&key, sizeof(key));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&key, name, &scratch);
    void *slot = native_json_value_insert(static_cast<u8 *>(bag) + SEAM_CommandPropertyBag_jsonOffset, &key);
    if (slot) {
        native_json_value_assign(slot, value);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&key);
}

static void *origin_executing_entity(void *origin);

int native_bag_has(void *bag, const char *name) {
    return parameter_value(bag, name) != nullptr;
}

static const char *value_string(void *value) {
    const char *text = nullptr;
    if (!value || !native_json_value_is_string(value)) {
        return nullptr;
    }
    cp(&text, value, sizeof(text));
    return text;
}

static void *origin_executing_entity(void *origin) {
    void **vtable = origin ? *static_cast<void ***>(origin) : nullptr;
    void *entity = vtable && vtable[COMMAND_ORIGIN_VTBL_ENTITY]
                       ? reinterpret_cast<OriginPointerFn>(vtable[COMMAND_ORIGIN_VTBL_ENTITY])(origin)
                       : nullptr;
    return entity;
}

static void *origin_level(void *origin) {
    void **vtable = origin ? *static_cast<void ***>(origin) : nullptr;
    return vtable && vtable[COMMAND_ORIGIN_VTBL_LEVEL]
               ? reinterpret_cast<OriginPointerFn>(vtable[COMMAND_ORIGIN_VTBL_LEVEL])(origin)
               : nullptr;
}

static int resolved_target_entity(void *origin, void *value, void **entity) {
    if (entity) {
        *entity = nullptr;
    }
    if (!value || !native_json_value_is_int(value)) {
        return 0;
    }
    const auto unique_id = static_cast<unsigned long long>(native_json_value_as_int64(value));
    if (unique_id == ~0ull) {
        return 1;
    }
    void *executing_entity = origin_executing_entity(origin);
    if (executing_entity) {
        const u32 *origin_words = reinterpret_cast<EntityUniqueIdFn>(SEAM_Entity_getUniqueID)(executing_entity);
        if (origin_words) {
            unsigned long long origin_id = static_cast<unsigned long long>(origin_words[0]) |
                                           (static_cast<unsigned long long>(origin_words[1]) << 32);
            if (origin_id == unique_id) {
                if (entity) {
                    *entity = executing_entity;
                }
                return 1;
            }
        }
    }
    void *level = origin_level(origin);
    if (!level) {
        return 1;
    }
    if (entity) {
        *entity = reinterpret_cast<LevelFetchEntityFn>(SEAM_Level_fetchEntity)(level, 0, static_cast<u32>(unique_id),
                                                                               static_cast<u32>(unique_id >> 32), 0);
    }
    return 1;
}

const char *native_bag_get_string(void *bag, const char *name) {
    if (!bag || !name) {
        return nullptr;
    }
    void *value = parameter_value(bag, name);
    return value_string(value);
}

const NativeJsonValue *native_bag_get_json(void *bag, const char *name) {
    return bag && name ? static_cast<const NativeJsonValue *>(parameter_value(bag, name)) : nullptr;
}

int native_bag_get_int(void *bag, const char *name, int *out) {
    if (!out) {
        return 0;
    }
    void *value = parameter_value(bag, name);
    if (!value || (!native_json_value_is_int(value) && !native_json_value_is_uint(value))) {
        return 0;
    }
    *out = native_json_value_as_int(value, 0);
    return 1;
}

int native_bag_get_float(void *bag, const char *name, float *out) {
    if (!out) {
        return 0;
    }
    void *value = parameter_value(bag, name);
    if (!value ||
        !(native_json_value_is_int(value) || native_json_value_is_uint(value) || native_json_value_is_double(value))) {
        return 0;
    }
    *out = static_cast<float>(native_json_value_as_double(value));
    return 1;
}

int native_bag_get_bool(void *bag, const char *name, int *out) {
    if (!out) {
        return 0;
    }
    void *value = parameter_value(bag, name);
    if (!value || !native_json_value_is_bool(value)) {
        return 0;
    }
    *out = native_json_value_as_bool(value, 0);
    return 1;
}

int native_bag_get_rotation(void *bag, const char *name, float *out, int *relative) {
    if (!out || !relative) {
        return 0;
    }
    void *object = parameter_value(bag, name);
    if (!object) {
        return 0;
    }
    void *value = bag_member(object, "rotation");
    if (!value) {
        return 0;
    }
    double number = native_json_value_as_double(value);
    *out = static_cast<float>(number);
    void *is_relative = bag_member(object, "relative");
    *relative = is_relative ? native_json_value_as_bool(is_relative, 0) : 0;
    return 1;
}

int native_bag_get_blockpos(void *bag, const char *name, int value[3], int relative[3]) {
    static const char *const axes[3] = {"x", "y", "z"};
    static const char *const relative_axes[3] = {"xrelative", "yrelative", "zrelative"};
    if (!value || !relative) {
        return 0;
    }
    void *object = parameter_value(bag, name);
    if (!object) {
        return 0;
    }
    for (unsigned index = 0; index < 3; index++) {
        void *axis = bag_member(object, axes[index]);
        void *is_relative = bag_member(object, relative_axes[index]);
        if (!axis || (!native_json_value_is_int(axis) && !native_json_value_is_uint(axis))) {
            return 0;
        }
        value[index] = native_json_value_as_int(axis, 0);
        relative[index] = is_relative ? native_json_value_as_bool(is_relative, 0) : 0;
    }
    return 1;
}

int native_bag_value_not_empty(void *bag, const char *name, u8) {
    void *value = parameter_value(bag, name);
    if (!value) {
        return 0;
    }
    if (native_json_value_is_array_or_null(value)) {
        return native_json_value_size(value) != 0;
    }
    const char *text = value_string(value);
    if (text) {
        return text[0] != 0;
    }
    if (native_json_value_is_int(value) || native_json_value_is_uint(value)) {
        return 1;
    }
    return native_json_value_as_bool(value, 0) != 0;
}

int native_bag_value_text(void *bag, const char *name, char *out, unsigned capacity) {
    unsigned length = 0;
    if (!out || !capacity) {
        return 0;
    }
    out[0] = 0;
    void *value = parameter_value(bag, name);
    if (!value) {
        return 0;
    }
    const char *text = value_string(value);
    if (text) {
        copy_text(out, text, capacity - 1);
        return 1;
    }
    if (native_json_value_is_int(value) || native_json_value_is_uint(value)) {
        append_int(out, capacity, &length, native_json_value_as_int(value, 0));
        return 1;
    }
    if (native_json_value_is_double(value)) {
        reinterpret_cast<GstdSnprintfFn>(SEAM_gstd_snprintfBuffered)(out, capacity, "%.5f",
                                                                     native_json_value_as_double(value));
        return 1;
    }
    if (native_json_value_is_array_or_null(value)) {
        unsigned int count = native_json_value_size(value);
        for (unsigned index = 0; index < count; index++) {
            void *entry = native_json_value_at(value, index);
            const char *entry_text = value_string(entry);
            if (index) {
                append(out, capacity, &length, ", ");
            }
            if (entry_text) {
                append(out, capacity, &length, entry_text);
            } else if (entry && (native_json_value_is_int(entry) || native_json_value_is_uint(entry))) {
                append_int(out, capacity, &length, native_json_value_as_int(entry, 0));
            }
        }
        return 1;
    }
    copy_text(out, native_json_value_as_bool(value, 0) ? "true" : "false", capacity - 1);
    return 1;
}

void native_bag_set_string(void *bag, const char *name, const char *text) {
    NativeJsonValue value;
    NativeGstdString string;
    u32 scratch = 0;
    zero(&value, sizeof(value));
    zero(&string, sizeof(string));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&string, text ? text : "", &scratch);
    native_json_value_construct_string(&value, &string);
    set_parameter_value(bag, name, &value);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&string);
}
void native_bag_set_int(void *bag, const char *name, int number) {
    NativeJsonValue value;
    zero(&value, sizeof(value));
    native_json_value_construct_int(&value, number);
    set_parameter_value(bag, name, &value);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
}
void native_bag_set_float(void *bag, const char *name, float number) {
    NativeJsonValue value;
    double converted = static_cast<double>(number);
    zero(&value, sizeof(value));
    native_json_value_construct_double(&value, converted);
    set_parameter_value(bag, name, &value);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
}
void native_bag_set_bool(void *bag, const char *name, int boolean) {
    NativeJsonValue value;
    zero(&value, sizeof(value));
    native_json_value_construct_bool(&value, boolean != 0);
    set_parameter_value(bag, name, &value);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
}
void native_bag_set_blockpos(void *bag, const char *name, const int position[3]) {
    NativeJsonValue object, value;
    static const char *const axes[3] = {"x", "y", "z"};
    zero(&object, sizeof(object));
    reinterpret_cast<JsonValueCtorFn>(SEAM_Tag_constructByType)(&object, 7);
    for (unsigned index = 0; index < 3; index++) {
        NativeGstdString key;
        u32 scratch = 0;
        zero(&key, sizeof(key));
        zero(&value, sizeof(value));
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&key, axes[index], &scratch);
        void *slot = native_json_value_insert(&object, &key);
        native_json_value_construct_int(&value, position[index]);
        if (slot) {
            native_json_value_assign(slot, &value);
        }
        reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&key);
    }
    set_parameter_value(bag, name, &object);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&object);
}
void native_bag_set_result_list(void *bag, const char *name, const char *const *values, unsigned count) {
    NativeJsonValue array, value;
    zero(&array, sizeof(array));
    reinterpret_cast<JsonValueCtorFn>(SEAM_Tag_constructByType)(&array, 6);
    for (unsigned index = 0; index < count; index++) {
        NativeGstdString string;
        u32 scratch = 0;
        zero(&string, sizeof(string));
        zero(&value, sizeof(value));
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&string, values[index] ? values[index] : "", &scratch);
        native_json_value_construct_string(&value, &string);
        native_json_value_append(&array, &value);
        reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&value);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&string);
    }
    set_parameter_value(bag, name, &array);
    reinterpret_cast<JsonDtorFn>(SEAM_Tag_destructByType)(&array);
}

void native_bag_init_result_list(void *bag, const char *name) {
    if (bag && !native_bag_has(bag, name)) {
        native_bag_set_result_list(bag, name, nullptr, 0);
    }
}

void native_bag_append_result_list(void *bag, const char *name, const char *const *values, unsigned count) {
    void *array =
        bag ? native_json_value_insert_cstring(static_cast<u8 *>(bag) + SEAM_CommandPropertyBag_jsonOffset, name)
            : nullptr;
    if (!native_json_is_array(array)) {
        return;
    }
    for (unsigned index = 0; index < count; index++) {
        NativeOwnedString text(values[index]);
        NativeJsonValue value;
        native_json_value_construct_string(&value, text.get());
        native_json_value_append(array, &value);
        native_json_release(&value);
    }
}

void native_bag_append_entities(void *bag, const char *name, void *const *entities, unsigned count) {
    void *array =
        bag ? native_json_value_insert_cstring(static_cast<u8 *>(bag) + SEAM_CommandPropertyBag_jsonOffset, name)
            : nullptr;
    if (!native_json_is_array(array)) {
        return;
    }
    for (unsigned index = 0; index < count; index++) {
        NativeGstdString display_name;
        entity_display_name(&display_name, entities[index]);
        NativeJsonValue value;
        native_json_value_construct_string(&value, &display_name);
        native_json_value_append(array, &value);
        native_json_release(&value);
        native_string_release(&display_name);
    }
}

void *native_bag_get_target_entity(void *origin, void *bag, const char *name) {
    void *entity = nullptr;
    if (origin && bag && name) {
        resolved_target_entity(origin, parameter_value(bag, name), &entity);
    }
    return entity;
}

NativeCommandTargetSelection::NativeCommandTargetSelection(void *origin, void *bag, const char *name) {
    if (!origin || !bag || !name) {
        return;
    }
    NativeOwnedString key(name);
    reinterpret_cast<CommandTargetFromPropertyBagFn>(SEAM_CommandTarget_fromPropertyBag)(&target_, origin, bag,
                                                                                         key.get());
    reinterpret_cast<CommandTargetMatchCountFn>(SEAM_CommandTarget_getMatchCount)(&target_);
}

NativeCommandTargetSelection::~NativeCommandTargetSelection() {
    command_target_destroy(&target_);
}

std::span<void *const> NativeCommandTargetSelection::matches() const {
    const auto &matches = target_.matches;
    return {reinterpret_cast<void *const *>(matches.begin), (matches.end - matches.begin) / sizeof(void *)};
}

unsigned native_bag_visit_targets(void *origin, void *bag, const char *name, NativeCommandTargetVisitor visitor,
                                  void *user) {
    NativeCommandTargetSelection selection(origin, bag, name);
    unsigned count = 0;
    for (void *entity : selection.matches()) {
        if (entity) {
            count++;
            if (!visitor(user, entity)) {
                break;
            }
        }
    }
    return count;
}
