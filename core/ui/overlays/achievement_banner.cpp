#include "../vanilla/world_settings_ui.h"
#include "achievement_banner.h"
#include "ui_types.h"
#include "ui_localize.h"
#include "ui_text_layout.h"
#include "ui_widgets.h"
#include "ui_runtime.h"
#include "ui_control_metrics.h"
#include "seams.h"
#include "state.h"
#include "internal.h"

enum {
    ACHIEVEMENT_TOAST_SECONDARY_VTABLE_BYTES = 0x88,
};

enum {
    BANNER_VTBL_RENDER = 7,
    BANNER_VTBL_DRAW_OUTLINE = 27,
    BANNER_VTBL_DRAW_SELECTION = 30,
};

constinit static void *s_banner_vtable[48]{};
constinit static int s_banner_vtable_ready{};

constinit static UiCachedText s_eligible_lines[2]{};
constinit static unsigned s_eligible_line_count{};

constinit static UiCachedText s_ineligible_lines[2]{};
constinit static unsigned s_ineligible_line_count{};

static int s_banner_eligible = 1;

static void achievement_banner_render(void *element, void *, int, int) {
    static constexpr Color black = {0.0f, 0.0f, 0.0f, 1.0f};
    static constexpr Color dark_bg = {0.188235f, 0.188235f, 0.188235f, 1.0f};
    static constexpr Color white = {1.0f, 1.0f, 1.0f, 1.0f};
    UiElementView *e = static_cast<UiElementView *>(element);
    void *screen = s ? world_settings_current_screen() : nullptr;
    UiCachedText *lines;
    unsigned line_count;

    if (!e || !e->visible || !screen) {
        return;
    }

    int x;
    x = e->x;
    int y;
    y = e->y;
    int w = e->width;
    int h = e->height;

    ui_fill(screen, x, y, x + w, y + 1, &black);
    ui_fill(screen, x, y + h - 1, x + w, y + h, &black);
    ui_fill(screen, x, y, x + 1, y + h, &black);
    ui_fill(screen, x + w - 1, y, x + w, y + h, &black);
    ui_fill(screen, x + 1, y + 1, x + w - 1, y + h - 1, &dark_bg);

    if (s_banner_eligible) {
        lines = s_eligible_lines;
        line_count = s_eligible_line_count;
    } else {
        lines = s_ineligible_lines;
        line_count = s_ineligible_line_count;
    }

    if (!line_count) {
        return;
    }
    int line_x = x + UI_REFERENCE_TEXT_INSET;
    int start_y = y + (h - (UI_REFERENCE_TEXT_LINE_HEIGHT + (line_count - 1) * UI_REFERENCE_TEXT_LINE_STEP)) / 2;
    for (unsigned i = 0; i < line_count; i++) {
        ui_cached_text_draw(screen, &lines[i], static_cast<float>(line_x),
                            static_cast<float>(start_y + static_cast<int>(i) * UI_REFERENCE_TEXT_LINE_STEP), 1.0f,
                            &white);
    }
}

static void achievement_banner_draw_outline_noop(void *, int) {
}

static void init_banner_vtable() {
    if (s_banner_vtable_ready) {
        return;
    }
    cp(s_banner_vtable, reinterpret_cast<void *>(SEAM_AchievementToast_vtable), 40 * sizeof(void *));
    s_banner_vtable[BANNER_VTBL_RENDER] = reinterpret_cast<void *>(achievement_banner_render);
    s_banner_vtable[BANNER_VTBL_DRAW_OUTLINE] = reinterpret_cast<void *>(achievement_banner_draw_outline_noop);
    s_banner_vtable[BANNER_VTBL_DRAW_SELECTION] = reinterpret_cast<void *>(achievement_banner_draw_outline_noop);
    s_banner_vtable_ready = 1;
}

constinit static void *s_banner_font{};
constinit static int s_banner_cached{};
constinit static char s_banner_messages[2][192]{};

static unsigned cache_banner_message(void *screen, void *font, UiCachedText lines[2], const char *text,
                                     const char *english_text, const char *english_first_line) {
    char line_buf[2][96];
    unsigned line_count = 0;
    unsigned at = 0;
    unsigned next;
    for (unsigned i = 0; i < 2; i++) {
        ui_cached_text_reset(&lines[i]);
    }
    if (streq(text, english_text)) {
        ui_cached_text_set(screen, &lines[0], english_first_line);
        ui_cached_text_set(screen, &lines[1], "in this world.");
        return 2;
    }
    while (at < sizeof(s_banner_messages[0]) && text[at] && line_count < 2) {
        if (!ui_text_wrap_line(font, text, at, 216, line_buf[line_count], sizeof(line_buf[line_count]), &next)) {
            break;
        }
        line_count++;
        if (next <= at) {
            break;
        }
        at = next;
    }
    for (unsigned i = 0; i < line_count; i++) {
        ui_cached_text_set(screen, &lines[i], line_buf[i]);
    }
    return line_count;
}

void achievement_banner_invalidate_cache() {
    s_banner_cached = 0;
    s_banner_font = nullptr;
}

void achievement_banner_setup_cache(void *screen) {
    char ineligible_text[192], eligible_text[192];

    if (!screen || !ui_resources_ready()) {
        return;
    }
    void *font = ui_screen_font(screen);
    if (!font) {
        return;
    }
    ui_localized_label(eligible_text, sizeof(eligible_text), "options.achievementsDisabled.notSignedIn",
                       "Achievements can be earned in this world.");
    ui_localized_label(ineligible_text, sizeof(ineligible_text), "options.achievementsDisabled",
                       "Achievements cannot be earned in this world.");
    if (s_banner_cached && s_banner_font == font && streq(s_banner_messages[0], eligible_text) &&
        streq(s_banner_messages[1], ineligible_text)) {
        return;
    }
    copy_text(s_banner_messages[0], eligible_text, sizeof(s_banner_messages[0]) - 1);
    copy_text(s_banner_messages[1], ineligible_text, sizeof(s_banner_messages[1]) - 1);
    s_eligible_line_count =
        cache_banner_message(screen, font, s_eligible_lines, s_banner_messages[0],
                             "Achievements can be earned in this world.", "Achievements can be earned");
    s_ineligible_line_count =
        cache_banner_message(screen, font, s_ineligible_lines, s_banner_messages[1],
                             "Achievements cannot be earned in this world.", "Achievements cannot be earned");
    s_banner_font = font;
    s_banner_cached = 1;
}

void achievement_banner_set_eligible(int eligible) {
    s_banner_eligible = eligible;
}

int ui_achievement_banner_create_shared(void *, UiShared *out_shared) {
    GameAllocWithSelector alloc = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector);

    if (!out_shared) {
        return 0;
    }
    out_shared->object = out_shared->control = nullptr;

    init_banner_vtable();

    void *memory = alloc(0x40, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!memory) {
        return 0;
    }
    zero(memory, 0x40);

    UiElementView *elem = static_cast<UiElementView *>(memory);
    elem->vtable = s_banner_vtable;
    elem->secondary_vtable =
        reinterpret_cast<void *>((SEAM_AchievementToast_vtable + ACHIEVEMENT_TOAST_SECONDARY_VTABLE_BYTES));
    elem->active = 0;
    elem->visible = 1;
    elem->x = 0;
    elem->y = 0;
    elem->width = 236;
    elem->height = 44;
    elem->screen_mask = 0x80;

    return ui_shared_from_object(memory, out_shared);
}

int achievement_banner_install_hooks() {
    return 0;
}
