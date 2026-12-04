#include "ui/framework/ui_types.h"
#include "skin/skin_native_views.h"
#include "skin_picker_hooks.h"
#include "skin_service.h"
#include "skin_selection_persistence.h"
#include "../util/string_util.h"
#include "../../state.h"
#include "../../seams.h"
#include "../ui/framework/ui_runtime.h"

enum {
    SKIN_LOCALIZATION_NAME = 0x10,
    SKIN_ENABLED = 0x30,
    PICKER_SELECTION_CACHE = 0xAC,
    PICKER_SELECTED_ROW = 0xB8,
    PICKER_SELECTED_COLUMN = 0xBC,
};

enum {
    SKIN_PICKER_VTBL_SELECT_ROW = 113,
    SKIN_PICKER_VTBL_UPDATE_SELECTION = 7,
};

using SkinPickerRenderTipsFn = void (*)(void *screen);
using SkinPickerRestoreSelectionFn = void (*)(void *screen);
using RenderButtonTipFn = void (*)(void *render_ctx, int x, int y, int glyph_id, void *str_obj);
using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);
using GetSkinPacksByTypeFn = void *(*)(void *repo, int type);
using PackVectorPushFn = void (*)(void *vector, void *pack_slot);
using VectorAllocateFn = void *(*)(u32 bytes, void *unused);
using VectorDeallocateFn = void (*)(void *memory, u32 count, void *unused);

constinit static NuMC3DS_Hook skin_picker_render_tips_hook{};
constinit static NuMC3DS_Hook s_skin_picker_restore_selection_hook{};
constinit static NuMC3DS_Hook s_skin_repo_ready_hook{};
constinit static NuMC3DS_Hook s_legacy_skin_lookup_hook{};
constinit static u32 s_last_pad_buttons{};
constinit static void *s_registered_repo{};

static int text_equal(const char *left, const char *right) {
    if (!left || !right) {
        return 0;
    }
    while (*left && *right && *left == *right) {
        left++;
        right++;
    }
    return *left == *right;
}

static int skin_name_matches(void *skin, const void *name) {
    if (!skin || !name) {
        return 0;
    }
    const char *skin_name = static_cast<SkinNativeView *>(skin)->name;
    const char *wanted = *static_cast<const char *const *>(name);
    return text_equal(skin_name, wanted);
}

[[gnu::noinline, gnu::used]] void *ensure_dynamic_packs(void *repo) asm("ensure_dynamic_packs");
[[gnu::noinline, gnu::used]] void *ensure_dynamic_packs(void *repo) {
    if (!repo || repo == s_registered_repo) {
        return repo;
    }

    void *current_skin;
    current_skin = static_cast<SkinRepositoryView *>(repo)->current_skin;
    void *default_skin;
    default_skin = static_cast<SkinRepositoryView *>(repo)->default_skin;
    skin_service_load_all_dynamic_packs(repo);

    s_registered_repo = repo;
    if (!current_skin) {
        current_skin = skin_picker_first_registered_skin(repo);
    }
    if (!default_skin) {
        default_skin = current_skin;
    }
    static_cast<SkinRepositoryView *>(repo)->current_skin = current_skin;
    static_cast<SkinRepositoryView *>(repo)->default_skin = default_skin;

    /* resolve the original saved name against dynamic packs before committing the startup selection */
    {
        u32 name = 0;
        void *selected = nullptr;
        reinterpret_cast<void (*)(void *, void *)>(SEAM_SkinRepository_getName)(
            &name, static_cast<SkinRepositoryView *>(repo)->saved_name_source);
        if (!skin_name_matches(current_skin, &name)) {
            selected = skin_service_find_dynamic_skin(&name);
        }
        if (selected) {
            static_cast<SkinRepositoryView *>(repo)->current_skin = selected;
        }
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&name);
    }
    skin_selection_persistence_finish(static_cast<SkinRepositoryView *>(repo));
    return repo;
}

/* Parse dynamic packs after native repositories and picker indexes are ready
   Unwind the constructor's 34 KiB frame before entering C to leave stack space
   for pack parsing, the tail branch preserves LR and returns the repository in r0 */
[[gnu::naked]] static void on_skin_repo_ready() {
    __asm__ volatile(
        "add sp, sp, #34560\n"
        "mov r0, r6\n"
        "vpop {d8}\n"
        "add sp, sp, #16\n"
        "pop {r4-r11, r12, lr}\n"
        "b ensure_dynamic_packs\n");
}

void *skin_picker_first_registered_skin(void *repo) {
    if (!repo) {
        return nullptr;
    }

    void **pack = static_cast<SkinRepositoryView *>(repo)->packs_begin;
    void **pack_end = static_cast<SkinRepositoryView *>(repo)->packs_end;
    while (pack && pack_end && pack < pack_end) {
        void *entry = *pack++;
        if (!entry) {
            continue;
        }
        u8 *skin = static_cast<SkinPackNativeView *>(entry)->skins_begin;
        u8 *skin_end = static_cast<SkinPackNativeView *>(entry)->skins_end;
        if (skin && skin_end && skin < skin_end) {
            return skin;
        }
    }
    return nullptr;
}

static void *on_legacy_skin_lookup(void *repo, int) {
    if (!repo) {
        return nullptr;
    }

    void *skin = static_cast<SkinRepositoryView *>(repo)->current_skin;
    if (skin) {
        return skin;
    }
    skin = skin_service_get_first_dynamic_skin();
    if (skin) {
        return skin;
    }

    /* the retail constructor calls this before dynamic packs load, so use its
       registered pack index for the initial selection */
    return skin_picker_first_registered_skin(repo);
}

static void inspect_pack_index(void *pack, const char *serialized_name, u32 *resolved_index, int *resolved_enabled,
                               int *resolved, u32 *next_index) {
    if (!pack) {
        return;
    }

    u32 index;
    index = static_cast<const SkinPackNativeView *>(pack)->index;
    const char *existing_name = static_cast<const SkinPackNativeView *>(pack)->name;
    if (!*resolved && text_equal(existing_name, serialized_name)) {
        *resolved_index = index;
        *resolved_enabled = *static_cast<const u8 *>(pack) != 0;
        *resolved = 1;
    }
    if (index != 0xffffffffu && index >= *next_index) {
        *next_index = index + 1;
    }
}

static void inspect_pack_vector(void *pack_vector, const char *serialized_name, u32 *resolved_index,
                                int *resolved_enabled, int *resolved, u32 *next_index) {
    if (!pack_vector) {
        return;
    }
    void **cursor = *static_cast<void ***>(pack_vector);
    void **end = *reinterpret_cast<void ***>(static_cast<u8 *>(pack_vector) + 4);
    if (!cursor || !end || end < cursor) {
        return;
    }
    while (cursor < end) {
        inspect_pack_index(*cursor++, serialized_name, resolved_index, resolved_enabled, resolved, next_index);
    }
}

int skin_picker_resolve_pack_metadata(void *repo, const char *serialized_name, unsigned *pack_index, int *enabled) {
    u32 resolved_index = 0;
    u32 next_index = 0;
    int resolved_enabled = 0;
    int resolved = 0;
    if (!pack_index || !enabled) {
        return 0;
    }
    *pack_index = 0;
    *enabled = 0;
    if (!repo || !serialized_name) {
        return 0;
    }

    /* match serialized names to repository metadata so picker IDs remain stable
       when the screen reopens */
    void **lookup_cursor = static_cast<SkinRepositoryView *>(repo)->packs_begin;
    void **lookup_end = static_cast<SkinRepositoryView *>(repo)->packs_end;
    if (lookup_cursor && lookup_end && lookup_end >= lookup_cursor) {
        while (lookup_cursor < lookup_end) {
            inspect_pack_index(*lookup_cursor++, serialized_name, &resolved_index, &resolved_enabled, &resolved,
                               &next_index);
        }
    }

    for (int repository_type = 0; repository_type <= SKIN_REPOSITORY_CUSTOM; repository_type++) {
        void *pack_vector =
            reinterpret_cast<GetSkinPacksByTypeFn>(SEAM_SkinRepository_getSkinPacksByType)(repo, repository_type);
        inspect_pack_vector(pack_vector, serialized_name, &resolved_index, &resolved_enabled, &resolved, &next_index);
    }

    *pack_index = resolved ? resolved_index : next_index;
    *enabled = resolved ? resolved_enabled : 0;
    return resolved;
}

static int skin_name_matches_pack(const char *serialized_name, const char *pack_name, const char *skin_name) {
    if (!serialized_name || !pack_name || !skin_name) {
        return 0;
    }
    while (*pack_name && *serialized_name == *pack_name) {
        serialized_name++;
        pack_name++;
    }
    if (*pack_name || *serialized_name++ != '_') {
        return 0;
    }
    return text_equal(serialized_name, skin_name);
}

static int inspect_pack_for_skin(void *pack, const char *pack_name, const char *skin_name,
                                 const char *localization_name, unsigned *pack_index, unsigned *skin_index,
                                 int *pack_enabled, int *skin_enabled) {
    if (!pack) {
        return 0;
    }

    u8 *skin = static_cast<SkinPackNativeView *>(pack)->skins_begin;
    u8 *skin_end = static_cast<SkinPackNativeView *>(pack)->skins_end;
    while (skin && skin_end && skin < skin_end) {
        const char *serialized_name = reinterpret_cast<SkinNativeView *>(skin)->name;
        const char *existing_localization_name = *reinterpret_cast<const char **>(skin + SKIN_LOCALIZATION_NAME);
        if (text_equal(existing_localization_name, localization_name) ||
            skin_name_matches_pack(serialized_name, pack_name, skin_name)) {
            *pack_index = *reinterpret_cast<const u32 *>(skin + 4);
            *skin_index = *reinterpret_cast<const u32 *>(skin + 8);
            *pack_enabled = *static_cast<const u8 *>(pack) != 0;
            *skin_enabled = *const_cast<const u8 *>(skin + SKIN_ENABLED) != 0;
            return 1;
        }
        skin += 0x38;
    }
    return 0;
}

static int inspect_vector_for_skin(void *pack_vector, const char *pack_name, const char *skin_name,
                                   const char *localization_name, unsigned *pack_index, unsigned *skin_index,
                                   int *pack_enabled, int *skin_enabled) {
    if (!pack_vector) {
        return 0;
    }
    void **cursor = *static_cast<void ***>(pack_vector);
    void **end = *reinterpret_cast<void ***>(static_cast<u8 *>(pack_vector) + 4);
    if (!cursor || !end || end < cursor) {
        return 0;
    }
    while (cursor < end) {
        if (inspect_pack_for_skin(*cursor++, pack_name, skin_name, localization_name, pack_index, skin_index,
                                  pack_enabled, skin_enabled)) {
            return 1;
        }
    }
    return 0;
}

int skin_picker_resolve_skin_metadata(void *repo, const char *pack_name, const char *skin_name,
                                      const char *localization_name, unsigned *pack_index, unsigned *skin_index,
                                      int *pack_enabled, int *skin_enabled) {
    if (!repo || !pack_name || !skin_name || !localization_name || !pack_index || !skin_index || !pack_enabled ||
        !skin_enabled) {
        return 0;
    }

    void **lookup_cursor = static_cast<SkinRepositoryView *>(repo)->packs_begin;
    void **lookup_end = static_cast<SkinRepositoryView *>(repo)->packs_end;
    if (lookup_cursor && lookup_end && lookup_end >= lookup_cursor) {
        while (lookup_cursor < lookup_end) {
            if (inspect_pack_for_skin(*lookup_cursor++, pack_name, skin_name, localization_name, pack_index, skin_index,
                                      pack_enabled, skin_enabled)) {
                return 1;
            }
        }
    }

    for (int repository_type = 0; repository_type <= SKIN_REPOSITORY_CUSTOM; repository_type++) {
        void *pack_vector =
            reinterpret_cast<GetSkinPacksByTypeFn>(SEAM_SkinRepository_getSkinPacksByType)(repo, repository_type);
        if (inspect_vector_for_skin(pack_vector, pack_name, skin_name, localization_name, pack_index, skin_index,
                                    pack_enabled, skin_enabled)) {
            return 1;
        }
    }
    return 0;
}

static int pack_identity_equal(void *left, void *right) {
    if (left == right) {
        return left != nullptr;
    }
    if (!left || !right) {
        return 0;
    }
    const char *left_name = static_cast<const SkinPackNativeView *>(left)->name;
    const char *right_name = static_cast<const SkinPackNativeView *>(right)->name;
    return text_equal(left_name, right_name);
}

static int resolve_screen_row_for_skin(void *screen, void *skin, u32 *row_index, u32 *child_index) {
    u32 index = 0;
    if (!screen || !skin || !row_index) {
        return 0;
    }

    void *skin_pack = *static_cast<void **>(skin);
    u8 *row = static_cast<u8 *>(static_cast<SkinPickerScreenView *>(screen)->rows_begin);
    u8 *row_end = static_cast<u8 *>(static_cast<SkinPickerScreenView *>(screen)->rows_end);
    while (row && row_end && row < row_end) {
        void *row_object = *reinterpret_cast<void **>(row);
        void *row_pack = row_object ? static_cast<SkinPickerRowView *>(row_object)->pack : nullptr;
        if (pack_identity_equal(skin_pack, row_pack)) {
            u8 *entry = static_cast<SkinPackNativeView *>(row_pack)->skins_begin;
            u8 *end = static_cast<SkinPackNativeView *>(row_pack)->skins_end;
            u32 child = 0;
            while (entry && end && entry < end) {
                if (entry == skin ||
                    skin_name_matches(entry, reinterpret_cast<u8 *>(&static_cast<SkinNativeView *>(skin)->name))) {
                    *row_index = index;
                    *child_index = child;
                    return 1;
                }
                entry += 0x38;
                child++;
            }
        }
        row += 8;
        index++;
    }
    return 0;
}

static void on_skin_picker_restore_selection(void *screen) {
    /* resolve identity after stock restore finishes constructing the rows */
    reinterpret_cast<SkinPickerRestoreSelectionFn>(s_skin_picker_restore_selection_hook.trampoline)(screen);

    void *game = ui_screen_game(screen);
    void *repo = game ? reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getSkinRepository)(game) : nullptr;
    void *skin = repo ? reinterpret_cast<void *(*)(void *, int)>(SEAM_SkinRepository_getCurrentSkin)(repo, 0) : nullptr;

    u32 row_index;
    u32 child_index;
    if (!skin || !resolve_screen_row_for_skin(screen, skin, &row_index, &child_index)) {
        return;
    }

    /* use the completed view's row and column coordinates, preserve repository skin metadata and entitlement
       flags */
    *reinterpret_cast<u32 *>(static_cast<u8 *>(screen) + PICKER_SELECTION_CACHE) = row_index;
    *reinterpret_cast<u32 *>(static_cast<u8 *>(screen) + PICKER_SELECTED_ROW) = row_index;
    *reinterpret_cast<u32 *>(static_cast<u8 *>(screen) + PICKER_SELECTED_COLUMN) = 0;
    void **vtable = *static_cast<void ***>(screen);
    reinterpret_cast<void (*)(void *, u32)>(vtable[SKIN_PICKER_VTBL_SELECT_ROW])(screen, row_index);
    reinterpret_cast<void (*)(void *)>(vtable[SKIN_PICKER_VTBL_UPDATE_SELECTION])(screen);
    void *row_object = *reinterpret_cast<void **>(
        static_cast<u8 *>(static_cast<SkinPickerScreenView *>(screen)->rows_begin) + row_index * 8);
    reinterpret_cast<void (*)(void *, u32)>(SEAM_SkinPickerRow_selectChild)(row_object, child_index);
}

int skin_picker_append_pack(void *repo, void *pack, int repository_type) {
    if (!repo || !pack) {
        return 0;
    }
    void *pack_vector =
        reinterpret_cast<GetSkinPacksByTypeFn>(SEAM_SkinRepository_getSkinPacksByType)(repo, repository_type);
    if (!pack_vector) {
        return 0;
    }
    void *pack_slot = pack;
    reinterpret_cast<PackVectorPushFn>(SEAM_SkinRepositoryEntryVector_pushBackMove)(pack_vector, &pack_slot);

    return 1;
}

static int append_pack_lookup(void *repo, void *pack) {
    if (!repo || !pack) {
        return 0;
    }

    void ***vector = &static_cast<SkinRepositoryView *>(repo)->packs_begin;
    void **begin = vector[0];
    void **end = vector[1];
    void **capacity = vector[2];
    if (end != capacity) {
        *end = pack;
        vector[1] = end + 1;
        return 1;
    }

    u32 count = begin ? static_cast<u32>(end - begin) : 0;
    u32 old_capacity = begin ? static_cast<u32>(capacity - begin) : 0;
    u32 new_capacity = old_capacity + (old_capacity >> 1) + (old_capacity >> 3);
    if (new_capacity < count + 1) {
        new_capacity = count + 1;
    }
    void **replacement = static_cast<void **>(
        (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(new_capacity * sizeof(void *), nullptr));
    if (!replacement) {
        return 0;
    }
    if (count) {
        cp(replacement, begin, count * sizeof(void *));
    }
    replacement[count] = pack;
    if (begin) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(begin, old_capacity, nullptr);
    }
    vector[0] = replacement;
    vector[1] = replacement + count + 1;
    vector[2] = replacement + new_capacity;
    return 1;
}

static void reindex_pack_vector(void *pack_vector) {
    u32 pack_index = 0;
    if (!pack_vector) {
        return;
    }
    void **pack_cursor = *static_cast<void ***>(pack_vector);
    void **pack_end = *reinterpret_cast<void ***>(static_cast<u8 *>(pack_vector) + 4);
    while (pack_cursor && pack_end && pack_cursor < pack_end) {
        u8 *pack = static_cast<u8 *>(*pack_cursor++);
        u32 skin_index = 0;
        if (!pack) {
            pack_index++;
            continue;
        }
        *reinterpret_cast<u32 *>(pack + 4) = pack_index;
        u8 *skin = reinterpret_cast<SkinPackNativeView *>(pack)->skins_begin;
        u8 *skin_end = reinterpret_cast<SkinPackNativeView *>(pack)->skins_end;
        while (skin && skin_end && skin < skin_end) {
            *reinterpret_cast<u32 *>(skin + 4) = pack_index;
            *reinterpret_cast<u32 *>(skin + 8) = skin_index++;
            skin += 0x38;
        }
        pack_index++;
    }
}

int skin_picker_register_custom_pack(void *repo, void *pack) {
    if (!repo || !pack) {
        return 0;
    }

    void *pack_vector =
        reinterpret_cast<GetSkinPacksByTypeFn>(SEAM_SkinRepository_getSkinPacksByType)(repo, SKIN_REPOSITORY_CUSTOM);
    if (!pack_vector) {
        return 0;
    }
    void *pack_slot = pack;
    reinterpret_cast<PackVectorPushFn>(SEAM_SkinRepositoryEntryVector_pushBackMove)(pack_vector, &pack_slot);

    void **begin = *static_cast<void ***>(pack_vector);
    void **end = *reinterpret_cast<void ***>(static_cast<u8 *>(pack_vector) + 4);
    if (!begin || end <= begin) {
        return 0;
    }
    void *registered_pack = end[-1];
    void **cursor = end - 1;
    while (cursor != begin) {
        *cursor = cursor[-1];
        cursor--;
    }
    *begin = registered_pack;
    reindex_pack_vector(pack_vector);

    return append_pack_lookup(repo, registered_pack);
}

static void on_skin_picker_render_button_tips(void *screen) {
    reinterpret_cast<SkinPickerRenderTipsFn>(skin_picker_render_tips_hook.trampoline)(screen);
    if (!screen) {
        return;
    }

    u32 cur_pad = *reinterpret_cast<volatile u32 *>(0x1FF8101C);
    u32 pressed = cur_pad & ~s_last_pad_buttons;
    s_last_pad_buttons = cur_pad;

    int hovered_idx = skin_service_get_hovered_index();
    CustomSkinEntry *hovered = (hovered_idx >= 0) ? skin_service_get_entry(hovered_idx) : nullptr;
    if (!hovered) {
        return;
    }

    if (hovered->model_type == SKIN_MODEL_CUSTOM_3D) {
        return;
    }

    if (pressed & 0x00000400u) {
        skin_service_toggle_model(hovered_idx >= 0 ? hovered_idx : 0);
    }

    {
        void *render_ctx = static_cast<UiScreenView *>(screen)->render_context;
        if (render_ctx) {
            u32 str_obj = 0;
            u32 scratch = 0;
            const char *label = (hovered->model_type == SKIN_MODEL_SLIM) ? "Model: Slim" : "Model: Normal";
            reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&str_obj, label, &scratch);
            reinterpret_cast<RenderButtonTipFn>(SEAM_Screen_renderButtonTip)(render_ctx, 180, 220, 2, &str_obj);
            reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&str_obj);
        }
    }
}

int skin_picker_hooks_install() {
    s_skin_repo_ready_hook.target = SEAM_SkinRepository_readyHook;
    s_skin_repo_ready_hook.replacement = reinterpret_cast<u32>(on_skin_repo_ready);
    s_skin_repo_ready_hook.expected[0] = 0xE28DDC87u;
    s_skin_repo_ready_hook.expected[1] = 0xE1A00006u;
    int result = s->host.install_hook(&s_skin_repo_ready_hook);
    if (result) {
        return result;
    }

    s_legacy_skin_lookup_hook.target = SEAM_SkinRepository_getSkinId;
    s_legacy_skin_lookup_hook.replacement = reinterpret_cast<u32>(on_legacy_skin_lookup);
    s_legacy_skin_lookup_hook.expected[0] = 0xE92D4010u;
    s_legacy_skin_lookup_hook.expected[1] = 0xE3510005u;
    result = s->host.install_hook(&s_legacy_skin_lookup_hook);
    if (result) {
        return result;
    }

    s_skin_picker_restore_selection_hook.target = SEAM_SelectSkinScreen_restoreSelection;
    s_skin_picker_restore_selection_hook.replacement = reinterpret_cast<u32>(on_skin_picker_restore_selection);
    s_skin_picker_restore_selection_hook.expected[0] = 0xE92D40F0u;
    s_skin_picker_restore_selection_hook.expected[1] = 0xE1A04000u;
    result = s->host.install_hook(&s_skin_picker_restore_selection_hook);
    if (result) {
        return result;
    }

    skin_picker_render_tips_hook.target = SEAM_SkinPickerScreen_renderButtonTips;
    skin_picker_render_tips_hook.replacement = reinterpret_cast<u32>(on_skin_picker_render_button_tips);
    skin_picker_render_tips_hook.expected[0] = 0xE92D4FF0u;
    skin_picker_render_tips_hook.expected[1] = 0xE1A04000u;
    result = s->host.install_hook(&skin_picker_render_tips_hook);
    if (result) {
        return result;
    }

    return 0;
}

bool skin_picker_is_custom_pack(const void *pack) {
    void *repo = skin_picker_get_repository();
    if (!pack || !repo) {
        return false;
    }
    auto **packs = static_cast<void **>(
        reinterpret_cast<GetSkinPacksByTypeFn>(SEAM_SkinRepository_getSkinPacksByType)(repo, SKIN_REPOSITORY_CUSTOM));
    if (!packs) {
        return false;
    }
    auto **end = static_cast<void **>(packs[1]);
    for (auto **entry = static_cast<void **>(packs[0]); entry && entry < end; ++entry) {
        if (*entry == pack) {
            return true;
        }
    }
    return false;
}

void *skin_picker_get_repository() {
    if (s_registered_repo) {
        return s_registered_repo;
    }
    if (!s || !s->host.minecraft_game) {
        return nullptr;
    }
    return (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getSkinRepository))(s->host.minecraft_game);
}
