#include "options_audio_ui.h"
#include "ui_layout_math.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"

void options_audio_ui_append_value(void *screen, void *row, u32 *caption) {
    if (!screen || !row || !caption || !*caption || !*reinterpret_cast<const char *>(*caption)) {
        return;
    }

    const UiSharedVector *audio = &(static_cast<const UiOptionsScreenView *>(screen))->audio_rows;
    for (const UiShared *entry = audio->begin; entry && entry < audio->end; entry++) {
        if (entry->object != row) {
            continue;
        }

        const UiSliderView *slider = static_cast<const UiSliderView *>(ui_option_item_first_child(row));
        if (!slider) {
            return;
        }
        float value = slider->position;
        if (!(value >= 0.f && value <= 1.f)) {
            return;
        }

        char label[192];
        unsigned length = ui_copy_utf8(label, sizeof(label), reinterpret_cast<const char *>(*caption));
        append(label, sizeof(label), &length, ": ");
        append_int(label, sizeof(label), &length, static_cast<int>(value * 100.f + 0.5f));
        ui_seam_string_set(caption, label);
        return;
    }
}
