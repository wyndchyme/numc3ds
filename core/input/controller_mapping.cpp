#include "controller_mapping.h"

#include "remapping_layout.h"
#include "hook_manager.h"

enum {
    CLIENT_INPUT_VTBL_CONFIGURE = 2,
    CONTROLLER_FACTORY_VTBL_CREATE = 3,
};

enum {
    FACTORY_KEY_MAPPINGS = 0x48,
    CONTROLLER_TRIGGER_MAPPINGS = 0x18,
    CONFIG_OPTIONS = 0x24,
    FACTORY_AXIS_MODE = 0x3C,
    CONTEXT_CONTROLLER_MAPPING = 0x70,
};

constinit static NuMC3DS_Hook bind_hook{}, config_hook{}, dtor_hook{};

/* the factory stores a twelve-byte vector of Options Keymapping entries at +0x48 */
static KeymappingVector *working_layout(void *factory) {
    return reinterpret_cast<KeymappingVector *>(static_cast<u8 *>(factory) + FACTORY_KEY_MAPPINGS);
}

static int key_is_assigned(const KeymappingVector *layout, int key) {
    for (Keymapping *entry = layout->begin; entry && entry < layout->end; entry++) {
        for (int *binding = entry->keys.begin; binding && binding < entry->keys.end; binding++) {
            if (*binding == key) {
                return 1;
            }
        }
    }
    return 0;
}

static void prepare_working_layout(KeymappingVector *working, GamePadRemappingLayout *layout) {
    remapping_vector_copy(working, &layout->current);
    Keymapping *cycling[2];
    for (unsigned i = 0; i < 2; i++) {
        cycling[i] = remapping_find(working, remapping_slot_action(6 + i));
        /* Cycle Item's single binding carries the conditional D-pad shortcut, saved secondary keys remain implicit */
        if (cycling[i] && cycling[i]->keys.begin && cycling[i]->keys.begin < cycling[i]->keys.end) {
            cycling[i]->keys.end = cycling[i]->keys.begin + 1;
        }
    }
    for (unsigned i = 0; i < 2; i++) {
        int key = 7 + i;
        if (cycling[i] && !key_is_assigned(working, key)) {
            reinterpret_cast<void (*)(RemappingKeys *, const int *)>(SEAM_PushRow)(&cycling[i]->keys, &key);
        }
    }
}

static void initialize_working_layout(KeymappingVector *working, int) {
    GamePadRemappingLayout *layout = remapping_layout(remapping_options());
    if (layout) {
        prepare_working_layout(working, layout);
    }
}

static void add_binding(void *factory, void *mapping, const u32 *action, char slot, float threshold) {
    Keymapping *entry =
        remapping_find(working_layout(factory), remapping_slot_action(static_cast<unsigned char>(slot)));
    if (!entry) {
        return;
    }
    for (int *key = entry->keys.begin; key && key < entry->keys.end; key++) {
        if (!*key) {
            continue;
        }
        struct {
            u32 action;
            int code;
            union {
                float threshold;
                u32 flags;
            } data;
        } record;
        reinterpret_cast<void (*)(u32 *, const u32 *)>(SEAM_gstd_string_copyCtor)(&record.action, action);
        if (*key < 0) {
            record.code = *key + 100;
            record.data.threshold = threshold > 0.f ? threshold : 0.5f;
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_ControllerTriggerMapping_append)(
                static_cast<u8 *>(mapping) + CONTROLLER_TRIGGER_MAPPINGS, &record);
        } else {
            record.code = *key - 1;
            record.data.flags = 0;
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_ControllerButtonMapping_append)(mapping, &record);
        }
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&record.action);
    }
}

void controller_mapping_rebind(void *game, void *client_input) {
    if (!game || !client_input) {
        return;
    }
    u32 config[10];
    reinterpret_cast<void (*)(void *, void *)>(SEAM_createConfig)(config, game);
    reinterpret_cast<void (*)(void *, void *)>((*static_cast<void ***>(client_input))[CLIENT_INPUT_VTBL_CONFIGURE])(
        client_input, config);
}

static void configure(void *factory, void *config) {
    void *options = *reinterpret_cast<void **>(static_cast<u8 *>(config) + CONFIG_OPTIONS);
    GamePadRemappingLayout *layout = remapping_layout(options);
    if (layout) {
        prepare_working_layout(working_layout(factory), layout);
    }
    reinterpret_cast<void (*)(void *, void *)>(config_hook.trampoline)(factory, config);
    /* Minecart shares normal controller controls, but the stock refresh only
       rebuilds normal, flying and boating, refresh its existing context too */
    u32 mapping[13] = {};
    u32 name = 0;
    reinterpret_cast<void (*)(void *, void *)>(SEAM_CreateNormalControllerMapping)(mapping, factory);
    for (u8 *axis = reinterpret_cast<u8 *>(mapping[3]); axis && axis < reinterpret_cast<u8 *>(mapping[4]); axis += 12) {
        if (*reinterpret_cast<int *>(axis + 4) == 1) {
            axis[9] = *static_cast<u8 *>(static_cast<u8 *>(factory) + FACTORY_AXIS_MODE);
        }
    }
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&name, "gamePlayMinecart", &scratch);
    void *context = reinterpret_cast<void *(*)(void *, const void *)>(
        (*static_cast<void ***>(factory))[CONTROLLER_FACTORY_VTBL_CREATE])(factory, &name);
    if (context) {
        reinterpret_cast<void (*)(void *, void *)>(SEAM_ControllerMapping_assign)(
            static_cast<u8 *>(context) + CONTEXT_CONTROLLER_MAPPING, mapping);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&name);
    reinterpret_cast<void (*)(void *)>(SEAM_ControllerMapping_dtor)(mapping);
}

static void *destroy_factory(void *factory) {
    remapping_vector_destroy(working_layout(factory));
    return (reinterpret_cast<void *(*)(void *)>(dtor_hook.trampoline))(factory);
}

int controller_mapping_install() {
    int result = hook_manager_patch_call(SEAM_MinecraftInputMappingFactory_initializeLayoutCall, 0xEBF5C5D2u,
                                         reinterpret_cast<u32>(initialize_working_layout));
    if (result) {
        return result;
    }
    result = hook_install_pair(&bind_hook, SEAM_MinecraftInputMappingFactory_addSlotBinding, add_binding, 0xE92D41F0u,
                               0xE1A05001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&config_hook, SEAM_MinecraftInputMappingFactory_configure, configure, 0xE92D4030u,
                               0xE1A05001u);
    if (result) {
        return result;
    }
    return hook_install_pair(&dtor_hook, SEAM_MinecraftInputMappingFactory_dtor, destroy_factory, 0xE59F1158u,
                             0xE92D4070u);
}
