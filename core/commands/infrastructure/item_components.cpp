#include "../item_components.h"
#include "../../util/native_json.h"
#include "../../internal.h"
#include <algorithm>
#include <functional>
#include <string_view>

namespace {

struct ItemComponentLists {
    u8 reserved00[0x18];
    NativeVector destroy;
    NativeVector place;
};
static_assert(offsetof(ItemComponentLists, destroy) == 0x18);
static_assert(offsetof(ItemComponentLists, place) == 0x24);

void set_error(NativeGstdString *out, const char *message) {
    NativeOwnedString text(message);
    native_string_assign(out, text.get());
}

void component_error(NativeGstdString *out, const NativeGstdString &name, const char *reason) {
    NativeGstdString prefix;
    reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(&prefix, "Component '",
                                                                                            &name);
    NativeOwnedString suffix(reason);
    NativeGstdString message;
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_gstd_string_operatorPlusString)(
        &message, &prefix, suffix.get());
    native_string_assign(out, &message);
    native_string_release(&message);
    native_string_release(&prefix);
}

bool apply_blocks(NativeVector &list, void *component) {
    list.end = list.begin;
    void *blocks = native_json_member(component, "blocks");
    if (!native_json_is_array(blocks) || !native_json_size(blocks)) {
        return false;
    }
    const unsigned count = native_json_size(blocks);
    for (unsigned index = 0; index < count; index++) {
        NativeGstdString name;
        if (!native_json_value_as_string(&name, native_json_value_at(blocks, index))) {
            list.end = list.begin;
            return false;
        }
        void *block = reinterpret_cast<BlockLookupFn>(SEAM_Block_lookupByName)(&name, 1);
        native_string_release(&name);
        if (!block) {
            list.end = list.begin;
            return false;
        }
        reinterpret_cast<void (*)(void *, void *)>(SEAM_BlockPointerVector_append)(&list, block);
    }
    std::sort(reinterpret_cast<void **>(list.begin), reinterpret_cast<void **>(list.end), std::less<void *>{});
    return true;
}

}  // namespace

int command_item_components_apply(void *item, const NativeJsonValue *components, NativeGstdString *error) {
    set_error(error, "");
    if (!components) {
        return 1;
    }
    auto *value = const_cast<NativeJsonValue *>(components);
    if (!native_json_is_object(value) || !native_json_size(value)) {
        set_error(error, "No data was provided.");
        return 0;
    }
    const NativeJsonMemberNames names(value);
    auto &lists = *static_cast<ItemComponentLists *>(item);
    for (const auto &name : names) {
        void *component = native_json_value_find(value, &name);
        if (!native_json_is_object(component)) {
            component_error(error, name, "' was not an object.");
            return 0;
        }
        const char *bytes;
        u32 length;
        if (!native_string_view(&name, &bytes, &length)) {
            set_error(error, "No data was provided.");
            return 0;
        }
        const std::string_view key(bytes, length);
        const bool destroy = key == "minecraft:can_destroy" || key == "can_destroy";
        const bool place = key == "minecraft:can_place_on" || key == "can_place_on";
        if (!destroy && !place) {
            component_error(error, name, "' is not a supported component.");
            return 0;
        }
        if (!apply_blocks(destroy ? lists.destroy : lists.place, component)) {
            component_error(error, name, "' could not be updated.");
            return 0;
        }
    }
    return 1;
}
