#include "game_views.h"

#include "remapping_layout.h"
#include "hook_manager.h"
#include "state.h"

enum {
    PLATFORM_VTBL_CONTROLLER_ID = 102,
};

enum {
    OPTIONS_GAMEPAD_LAYOUT = 0x78,

};

constinit static NuMC3DS_Hook layout_ctor_hook{}, options_ctor_hook{}, options_dtor_hook{};
constinit static void *options_owner{};

static const char *const slot_actions[] = {"key.jump",
                                           "key.drop",
                                           "key.attack",
                                           "key.use",
                                           "container.crafting",
                                           "key.inventory",
                                           "key.cycleItemLeft",
                                           "key.cycleItemRight",
                                           "key.togglePerspective",
                                           "key.sneak",
                                           "key.pause",
                                           "key.flyUpSlow",
                                           "key.flyDownSlow",
                                           "key.mobEffects",
                                           "key.chat",
                                           "key.forward",
                                           "key.back",
                                           "key.left",
                                           "key.right",
                                           "key.toggleLivingroom"};

const char *remapping_slot_action(unsigned slot) {
    return slot < sizeof(slot_actions) / sizeof(slot_actions[0]) ? slot_actions[slot] : nullptr;
}

GamePadRemappingLayout *remapping_layout(void *options) {
    return options ? *reinterpret_cast<GamePadRemappingLayout **>(static_cast<u8 *>(options) + OPTIONS_GAMEPAD_LAYOUT)
                   : nullptr;
}

void *remapping_options() {
    return options_owner;
}

Keymapping *remapping_find(KeymappingVector *vector, const char *action) {
    if (!vector || !action) {
        return nullptr;
    }
    for (Keymapping *entry = vector->begin; entry && entry < vector->end; entry++) {
        if (streq(reinterpret_cast<const char *>(entry->action), action)) {
            return entry;
        }
    }
    return nullptr;
}

void remapping_vector_destroy(KeymappingVector *vector) {
    for (Keymapping *entry = vector->begin; entry && entry < vector->end; entry++) {
        reinterpret_cast<void (*)(RemappingKeys *)>(SEAM_RemappingKeys_dtor)(&entry->keys);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&entry->action);
    }
    if (vector->begin) {
        reinterpret_cast<void (*)(void *, unsigned, int)>(SEAM_gstd_allocator_deallocate)(
            vector->begin, vector->capacity - vector->begin, 0);
    }
    zero(vector, sizeof(*vector));
}

void remapping_vector_copy(KeymappingVector *destination, const KeymappingVector *source) {
    GamePadRemappingLayout view = {};
    view.current = *destination;
    view.defaults = *source;
    reinterpret_cast<void (*)(GamePadRemappingLayout *)>(SEAM_RemappingLayout_resetToDefault)(&view);
    *destination = view.current;
}

static void set_keys(Keymapping *entry, const RemappingKeys *keys) {
    reinterpret_cast<void (*)(RemappingKeys *, const RemappingKeys *)>(SEAM_RemappingKeys_assign)(&entry->keys, keys);
}

/* Bedrock removes every newly assigned key from all other actions, retaining
 * their alternate keys, zero is the persisted unassigned value */
static void unassign_conflicts(GamePadRemappingLayout *layout, Keymapping *assigned) {
    for (Keymapping *entry = layout->current.begin; entry < layout->current.end; entry++) {
        if (entry == assigned) {
            continue;
        }
        for (int *key = entry->keys.begin; key && key < entry->keys.end; key++) {
            int conflict = 0;
            for (int *new_key = assigned->keys.begin; new_key && new_key < assigned->keys.end; new_key++) {
                if (*new_key && *new_key == *key) {
                    conflict = 1;
                }
            }
            /* settings display the primary binding */
            if (conflict) {
                *key = 0;
            }
        }
    }
}

void remapping_assign(void *options, const char *action, int key) {
    GamePadRemappingLayout *layout = remapping_layout(options);
    Keymapping *entry = layout ? remapping_find(&layout->current, action) : nullptr;
    if (!entry) {
        return;
    }
    RemappingKeys keys = {&key, &key + 1, &key + 1};
    set_keys(entry, &keys);
    unassign_conflicts(layout, entry);
    static_cast<OptionsView *>(options)->dirty = 1;
}

void remapping_reset_action(void *options, const char *action) {
    GamePadRemappingLayout *layout = remapping_layout(options);
    Keymapping *entry = layout ? remapping_find(&layout->current, action) : nullptr;
    Keymapping *defaults = layout ? remapping_find(&layout->defaults, action) : nullptr;
    if (!entry || !defaults) {
        return;
    }
    set_keys(entry, &defaults->keys);
    unassign_conflicts(layout, entry);
    static_cast<OptionsView *>(options)->dirty = 1;
}

void remapping_reset_all(void *options) {
    GamePadRemappingLayout *layout = remapping_layout(options);
    if (!layout) {
        return;
    }
    reinterpret_cast<void (*)(GamePadRemappingLayout *)>(SEAM_RemappingLayout_resetToDefault)(layout);
    static_cast<OptionsView *>(options)->dirty = 1;
}

static void initialize_platform_defaults(GamePadRemappingLayout *layout) {
    if (!layout) {
        return;
    }
    /* load the 3DS gameplay defaults, the factory adds D-pad hotbar shortcuts
       when those keys are unassigned */
    struct {
        u32 *begin, *end, *capacity;
    } stock = {};
    void *platform = reinterpret_cast<void *(*)()>(SEAM_AppPlatform_singleton)();
    int controller =
        reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(platform))[PLATFORM_VTBL_CONTROLLER_ID])(platform);
    reinterpret_cast<void (*)(void *, int)>(SEAM_GamePadLayout_resetToDefault)(&stock, controller);
    RemappingKeys empty = {};
    for (Keymapping *entry = layout->defaults.begin; entry < layout->defaults.end; entry++) {
        set_keys(entry, &empty);
    }
    for (unsigned slot = 0; slot < 20 && stock.begin + slot < stock.end; slot++) {
        Keymapping *entry = remapping_find(&layout->defaults, slot_actions[slot]);
        const char *text = reinterpret_cast<const char *>(stock.begin[slot]);
        if (!entry || !text || (text[0] == 'X' && slot != 14)) {
            continue;
        }
        int key = 0;
        int trigger = text[0] == 't';
        if (trigger) {
            text += 2;
        }
        while (*text >= '0' && *text <= '9') {
            key = key * 10 + *text++ - '0';
        }
        int value;
        if (slot == 14) {
            value = 9;
        } else {
            if (trigger) {
                value = key - 100;
            } else {
                value = key + 1;
            }
        }
        RemappingKeys keys = {&value, &value + 1, &value + 1};
        set_keys(entry, &keys);
    }
    for (u32 *entry = stock.begin; entry && entry < stock.end; entry++) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(entry);
    }
    if (stock.begin) {
        reinterpret_cast<void (*)(void *, unsigned, int)>(SEAM_gstd_allocator_deallocate)(
            stock.begin, stock.capacity - stock.begin, 0);
    }
}

static void *on_layout_ctor(void *memory, int type, int immersive, int extra) {
    GamePadRemappingLayout *layout =
        static_cast<GamePadRemappingLayout *>(reinterpret_cast<void *(*)(void *, int, int, int)>(
            layout_ctor_hook.trampoline)(memory, type, immersive, extra));
    if (type != 0) {
        return layout;
    }
    initialize_platform_defaults(layout);
    reinterpret_cast<void (*)(GamePadRemappingLayout *)>(SEAM_RemappingLayout_resetToDefault)(layout);
    return layout;
}

static void *on_options_ctor(void *self, void *file_manager, int local, void *path, void *platform) {
    void *result = reinterpret_cast<void *(*)(void *, void *, int, void *, void *)>(options_ctor_hook.trampoline)(
        self, file_manager, local, path, platform);
    options_owner = self;
    return result;
}

static void *on_options_dtor(void *self) {
    if (options_owner == self) {
        options_owner = nullptr;
    }
    return (reinterpret_cast<void *(*)(void *)>(options_dtor_hook.trampoline))(self);
}

void remapping_layout_append_properties(void *options, void *properties) {
    GamePadRemappingLayout *layout = remapping_layout(options);
    if (layout) {
        for (Keymapping *entry = layout->current.begin; entry < layout->current.end; entry++) {
            char property[96];
            unsigned count = entry->keys.begin ? entry->keys.end - entry->keys.begin : 0;
            unsigned capacity = count ? count * 12 + 1 : 2;
            char *value = static_cast<char *>(reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector)(
                capacity, reinterpret_cast<void *>(SEAM_game_alloc_selector)));
            if (!value) {
                continue;
            }
            unsigned length = 0;
            copy_text(property, "ctrl_type_0_", sizeof(property) - 1);
            copy_text(property + text_len(property), reinterpret_cast<const char *>(entry->action),
                      sizeof(property) - text_len(property) - 1);
            for (int *key = entry->keys.begin; key && key < entry->keys.end; key++) {
                if (length) {
                    append(value, capacity, &length, ",");
                }
                append_int(value, capacity, &length, *key);
            }
            if (!length) {
                value[0] = '0';
                value[1] = 0;
            }
            u32 pair[2];
            u32 scratch = 0;
            reinterpret_cast<StrCtor>(SEAM_StrCtor)(&pair[0], property, &scratch);
            reinterpret_cast<StrCtor>(SEAM_StrCtor)(&pair[1], value, &scratch);
            reinterpret_cast<void (*)(void *, void *)>(SEAM_SaveFileStringPairVector_append)(properties, pair);
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&pair[1]);
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&pair[0]);
            reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(value);
        }
    }
}

int remapping_layout_install() {
    int result = hook_install_pair(&layout_ctor_hook, SEAM_GamePadRemappingLayout_ctor, on_layout_ctor, 0xE92D41F0u,
                                   0xE1A05003u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&options_ctor_hook, SEAM_Options_ctor, on_options_ctor, 0xE92D40F0u, 0xE24DD00Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&options_dtor_hook, SEAM_Options_dtor, on_options_dtor, 0xE92D40F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    /* seed the existing Options object's layout before options_file_install reapplies saved bindings */
    options_owner = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    GamePadRemappingLayout *layout = remapping_layout(options_owner);
    initialize_platform_defaults(layout);
    if (layout) {
        reinterpret_cast<void (*)(GamePadRemappingLayout *)>(SEAM_RemappingLayout_resetToDefault)(layout);
    }
    return 0;
}
