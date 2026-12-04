#include "entity_display_name.h"
#include "../commands/entity_classification.h"

namespace {
constexpr unsigned item_entity_type = 0x40;
constexpr unsigned entity_type_slot = 117;
struct ItemEntityNameView {
    u8 reserved00[0xE74];
    u8 item_instance[1];
};
static_assert(offsetof(ItemEntityNameView, item_instance) == 0xE74);
}  // namespace

void entity_display_name(NativeGstdString *out, void *entity) {
    if (!entity) {
        native_string_construct(out, "");
        return;
    }
    if (command_entity_is_type(entity, item_entity_type)) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_ItemInstance_getDisplayName)(
            out, static_cast<ItemEntityNameView *>(entity)->item_instance);
        return;
    }
    reinterpret_cast<void (*)(void *, void *)>(SEAM_CopyEntityName)(out, entity);
    const char *bytes = nullptr;
    u32 length = 0;
    if (native_string_view(out, &bytes, &length) && length) {
        return;
    }
    native_string_release(out);
    const u32 type = reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(entity))[entity_type_slot])(entity);
    const char *type_name = reinterpret_cast<const char *(*)(u32, bool)>(SEAM_EntityType_toString)(type, true);
    NativeGstdString name{}, prefix{}, suffix{}, key{};
    native_string_construct(&name, type_name ? type_name : "");
    reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(&prefix, "entity.", &name);
    native_string_construct(&suffix, ".name");
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_gstd_string_operatorPlusString)(&key, &prefix,
                                                                                                        &suffix);
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_Localization_get)(out, &key, nullptr);
    native_string_release(&key);
    native_string_release(&suffix);
    native_string_release(&prefix);
    native_string_release(&name);
}
