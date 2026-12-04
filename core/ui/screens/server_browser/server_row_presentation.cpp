#include "ui/framework/ui_types.h"
#include "ui_heap.h"
#include "server_row_presentation.h"
#include "ui_native_vtable.h"
#include "ui_seam_bridge.h"
#include "ui_widgets.h"
#include "ui_text_marquee.h"
#include "ui_native_clip.h"
#include "ui_public_nine_patch.h"
#include "../../../resource_lifecycle.h"
#include "../../../internal.h"
#include "../../../hook_manager.h"
#include "ui/text/ui_text_format.h"
#include "render/map/map_transform.h"

enum { SERVER_ROW_VTABLE_PREFIX_BYTES = 8, SERVER_ROW_VTABLE_SLOTS = 43, SERVER_ROW_DRAW_SLOT = 41 };

enum {
    MESSAGE_LEFT = 4,
    MESSAGE_TOP = 32,
    COUNT_FRAME_TOP = 30,
    COUNT_FRAME_WIDTH_PADDING = 5,
    COUNT_FRAME_BOTTOM_INSET = 32,
    COUNT_FRAME_RIGHT_INSET = 9,
    COUNT_TEXT_RIGHT_INSET = 7,
    COUNT_MESSAGE_GAP = 2,
};

using ServerRowDrawFn = void (*)(void *row);

struct ServerRowVtablePatch {
    ServerRowVtablePatch *next;
    const void *source_entries;
    UiNativeVtable clone;
    ServerRowDrawFn original_draw;
};

struct ServerRowPresentation {
    ServerRowPresentation *next;
    void *row;
    void *screen;
    UiCachedText title;
    UiCachedText message;
    UiCachedText empty;
    UiCachedText player_count;
    void *count_frame;
    unsigned resource_epoch;
    UiTextMarquee marquee;
    ServerRowDrawFn original_draw;
};

constinit static ServerRowPresentation *rows{};
constinit static ServerRowVtablePatch *vtable_patches{};
constinit static u32 animation_start{};

static void draw_row(void *row);

static ServerRowPresentation *find_row(void *row) {
    ServerRowPresentation *entry = rows;
    while (entry && entry->row != row) {
        entry = entry->next;
    }
    return entry;
}

static int message_width(const ServerRowPresentation *entry, const UiElementView &bounds) {
    int width = bounds.width - entry->player_count.width - COUNT_FRAME_RIGHT_INSET - MESSAGE_LEFT - COUNT_MESSAGE_GAP;
    return width > 0 ? width : 0;
}

static void draw_player_count(ServerRowPresentation *entry, const UiElementView &bounds, void *font, const Color *color,
                              int shadow) {
    unsigned epoch = resource_lifecycle_epoch();
    if (entry->resource_epoch != epoch && entry->count_frame) {
        release_obj(entry->count_frame);
        entry->count_frame = nullptr;
    }
    int width = entry->player_count.width + COUNT_FRAME_WIDTH_PADDING;
    int height = bounds.height - COUNT_FRAME_BOTTOM_INSET;
    if (!entry->count_frame) {
        entry->count_frame = ui_public_nine_patch_create(entry->screen, "textures/gui/spritesheet", 0, {64, 176, 4, 4},
                                                         1, 1, width, height);
        entry->resource_epoch = epoch;
    }
    if (entry->count_frame) {
        ui_public_nine_patch_draw(entry->count_frame,
                                  {bounds.x + bounds.width - entry->player_count.width - COUNT_FRAME_RIGHT_INSET,
                                   bounds.y + COUNT_FRAME_TOP, width, height});
    }
    using DrawString = void (*)(void *, void *, const u32 *, int, int, const Color *, int);
    reinterpret_cast<DrawString>(SEAM_GuiComponent_drawString)(
        entry->row, font, &entry->player_count.handle,
        bounds.x + bounds.width - entry->player_count.width - COUNT_TEXT_RIGHT_INSET, bounds.y + MESSAGE_TOP, color,
        shadow);
}

static void draw_native_count(void *row, void *font, const u32 *text, int x, int y, const Color *color, int shadow) {
    if (ServerRowPresentation *entry = find_row(row)) {
        draw_player_count(entry, *static_cast<const UiElementView *>(row), font, color, shadow);
        return;
    }
    using DrawStringFn = void (*)(void *, void *, const u32 *, int, int, const Color *, int);
    reinterpret_cast<DrawStringFn>(SEAM_GuiComponent_drawString)(row, font, text, x, y, color, shadow);
}

int server_row_presentation_install() {
    return hook_manager_patch_call(SEAM_ServerListItem_drawPlayerCountCall, 0xEBF2CD86u,
                                   reinterpret_cast<u32>(draw_native_count));
}

static ServerRowVtablePatch *find_vtable_patch(const void *entries) {
    ServerRowVtablePatch *patch = vtable_patches;

    while (patch) {
        if (patch->source_entries == entries || patch->clone.entries == entries) {
            return patch;
        }
        patch = patch->next;
    }
    return nullptr;
}

static ServerRowVtablePatch *prepare_vtable_patch(void *row) {
    const void *source_entries = *static_cast<void **>(row);
    ServerRowVtablePatch *patch = find_vtable_patch(source_entries);
    if (patch) {
        return patch;
    }

    patch = static_cast<ServerRowVtablePatch *>(ui_heap_alloc(sizeof(*patch)));
    if (!patch) {
        return nullptr;
    }
    zero(patch, sizeof(*patch));
    patch->source_entries = source_entries;

    void *original_draw;
    if (!ui_native_vtable_clone(&patch->clone, source_entries, SERVER_ROW_VTABLE_SLOTS * sizeof(void *),
                                SERVER_ROW_VTABLE_PREFIX_BYTES) ||
        !ui_native_vtable_patch(&patch->clone, SERVER_ROW_DRAW_SLOT, reinterpret_cast<void *>(draw_row),
                                &original_draw)) {
        ui_native_vtable_destroy(&patch->clone);
        ui_heap_free(patch);
        return nullptr;
    }

    patch->original_draw = reinterpret_cast<ServerRowDrawFn>(original_draw);
    patch->next = vtable_patches;
    vtable_patches = patch;
    return patch;
}

static void format_presentation_text(char *output, unsigned capacity, const char *input) {
    ui_text_format_copy(output, capacity, input);
    if (!output || !capacity) {
        return;
    }
    for (unsigned index = 0; output[index]; index++) {
        if (output[index] == '\n' || output[index] == '\r') {
            output[index] = ' ';
        }
    }
}

static void draw_row(void *row) {
    ServerRowPresentation *entry = find_row(row);
    if (!entry) {
        ServerRowVtablePatch *patch = find_vtable_patch(*static_cast<void **>(row));
        if (patch && patch->original_draw) {
            patch->original_draw(row);
        }
        return;
    }
    const auto &bounds = *static_cast<const UiElementView *>(row);
    entry->marquee.available = message_width(entry, bounds);
    ui_text_marquee_update_font(ui_game_small_font(entry->screen), &entry->marquee, &entry->message,
                                (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))());
    u32 title;
    title = (static_cast<UiServerRowView *>(row))->title;
    u32 message;
    message = (static_cast<UiServerRowView *>(row))->message;
    (static_cast<UiServerRowView *>(row))->title = entry->title.handle;
    (static_cast<UiServerRowView *>(row))->message = entry->empty.handle;
    entry->original_draw(row);
    (static_cast<UiServerRowView *>(row))->title = title;
    (static_cast<UiServerRowView *>(row))->message = message;
    const auto *color = reinterpret_cast<const Color *>(SEAM_UiListDetailColor);
    // clip horizontally inside the row, native glyphs include descenders below the text origin
    UiNativeClipScope clip(UiRect{bounds.x + MESSAGE_LEFT, bounds.y, entry->marquee.available, bounds.height});
    MapTransform transform;
    map_transform_push(&transform);
    map_transform_translate(&transform, -entry->marquee.offset, 0.f, 0.f);
    using DrawString = void (*)(void *, void *, const u32 *, int, int, const Color *, int);
    reinterpret_cast<DrawString>(SEAM_GuiComponent_drawString)(row, ui_game_small_font(entry->screen),
                                                               &entry->message.handle, bounds.x + MESSAGE_LEFT,
                                                               bounds.y + MESSAGE_TOP, color, 1);
    map_transform_pop(&transform);
}

void server_row_presentation_reset() {
    while (rows) {
        ServerRowPresentation *next = rows->next;
        ui_cached_text_reset(&rows->title);
        ui_cached_text_reset(&rows->message);
        ui_cached_text_reset(&rows->empty);
        ui_cached_text_reset(&rows->player_count);
        if (rows->count_frame) {
            release_obj(rows->count_frame);
        }
        ui_heap_free(rows);
        rows = next;
    }
}

void server_row_presentation_attach(void *screen, void *row) {
    char text[160], message[160];
    char players[32];
    unsigned length = 0;
    if (!screen || !row) {
        return;
    }
    ServerRowVtablePatch *patch = prepare_vtable_patch(row);
    if (!patch) {
        return;
    }
    ServerRowPresentation *entry;
    entry = static_cast<ServerRowPresentation *>(ui_heap_alloc(sizeof(*entry)));
    if (!entry) {
        return;
    }
    zero(entry, sizeof(*entry));
    entry->row = row;
    entry->screen = screen;
    entry->original_draw = patch->original_draw;
    format_presentation_text(text, sizeof(text),
                             reinterpret_cast<const char *>((static_cast<UiServerRowView *>(row))->title));
    ui_cached_text_set_font(ui_game_small_font(screen), &entry->title, text);
    ui_cached_text_set_font(ui_game_small_font(screen), &entry->empty, "");
    format_presentation_text(message, sizeof(message),
                             reinterpret_cast<const char *>((static_cast<UiServerRowView *>(row))->message));
    append(players, sizeof(players), &length, "\x1Er");
    append_int(players, sizeof(players), &length, (static_cast<UiServerRowView *>(row))->players);
    append(players, sizeof(players), &length, "/");
    append_int(players, sizeof(players), &length, (static_cast<UiServerRowView *>(row))->capacity);
    append(players, sizeof(players), &length, "\x1Er");
    ui_cached_text_set_font(ui_game_small_font(screen), &entry->player_count, players);
    int available = message_width(entry, *static_cast<const UiElementView *>(row));
    if (!animation_start) {
        animation_start = (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
    }
    ui_text_marquee_prepare(screen, &entry->marquee, message, available, animation_start);
    ui_text_marquee_update_font(ui_game_small_font(screen), &entry->marquee, &entry->message,
                                (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))());
    ui_native_vtable_apply(row, 0, &patch->clone);
    entry->next = rows;
    rows = entry;
}
