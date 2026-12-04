#include "ui_text_marquee.h"
#include "ui_layout_math.h"

void ui_text_marquee_prepare(void *, UiTextMarquee *marquee, const char *source, int width, u32 started) {
    zero(marquee, sizeof(*marquee));
    marquee->text[0] = 0x1E;
    marquee->text[1] = 'r';
    unsigned length = ui_copy_utf8(marquee->text + 2, sizeof(marquee->text) - 4, source);
    marquee->text[length + 2] = 0x1E;
    marquee->text[length + 3] = 'r';
    marquee->text[length + 4] = 0;
    marquee->available = width > 0 ? width : 0;
    marquee->started = started;
}

void ui_text_marquee_update(void *screen, UiTextMarquee *marquee, UiCachedText *cache, u32 now) {
    ui_text_marquee_update_font(ui_screen_font(screen), marquee, cache, now);
}

void ui_text_marquee_update_font(void *font, UiTextMarquee *marquee, UiCachedText *cache, u32 now) {
    constexpr u32 pause_ms = 1200;
    constexpr u32 pixels_per_second = 32;
    if (!marquee->cached || !cache->ready || cache->font != font) {
        ui_cached_text_set_font(font, cache, marquee->text);
        marquee->cached = true;
    }
    int distance = cache->width - marquee->available;
    marquee->offset = 0.f;
    if (distance <= 0 || !marquee->available) {
        return;
    }
    u32 travel_ms = (static_cast<u32>(distance) * 1000 + pixels_per_second - 1) / pixels_per_second;
    u32 phase = (now - marquee->started) % (2 * (pause_ms + travel_ms));
    if (phase < pause_ms) {
        return;
    }
    if (phase < pause_ms + travel_ms) {
        marquee->offset = distance * (static_cast<float>(phase - pause_ms) / travel_ms);
    } else if (phase < 2 * pause_ms + travel_ms) {
        marquee->offset = static_cast<float>(distance);
    } else {
        marquee->offset = distance * (1.f - static_cast<float>(phase - 2 * pause_ms - travel_ms) / travel_ms);
    }
}
