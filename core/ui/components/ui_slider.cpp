#include "ui_heap.h"

#include "ui_slider.h"

#include "internal.h"
#include "seams.h"
#include "state.h"
#include "ui_layout_math.h"
#include "ui_localize.h"
#include "ui_widgets.h"
#include "ui_control_metrics.h"
#include "ui_seam_bridge.h"
#include "ui_native_vtable.h"
#include "hook_manager.h"

enum { SLIDER_VTBL_LAYOUT = 0x74 / 4, SLIDER_VTBL_SET_SIZE = 2 };

[[gnu::pcs("aapcs-vfp")]] static void direction_sound(void *game, u32 sound, void *control, unsigned direction,
                                                              float volume, float pitch) {
    const UiSliderView *slider = static_cast<const UiSliderView *>(control);
    if (slider->last_direction == direction) {
        return;
    }
    if (slider->stepped == 1) {
        int index = slider->value_index;
        int count = static_cast<int>(slider->step_count);
        if ((direction == 3 && index <= 0) || (direction == 4 && index >= count - 1)) {
            return;
        }
    } else {
        float position = (static_cast<const UiSliderView *>(control))->position;
        if ((direction == 3 && position <= 0.f) || (direction == 4 && position >= 1.f)) {
            return;
        }
    }
    (reinterpret_cast<GamePlaySoundFn2>(SEAM_MinecraftGame_playSound))(game, sound, volume, pitch);
}

/* call entry r0/r1 are the native sound arguments. r4/r5 hold slider/direction, tail-call with that context in r2/r3
   and the native lr/SP intact */
[[gnu::naked]] static void direction_sound_context() {
    __asm__ volatile("mov r2, r4\nmov r3, r5\nldr pc, =%c0\n" : : "i"(direction_sound));
}

int ui_slider_install_hooks() {
    return hook_manager_patch_call(SEAM_Slider_directionSoundCall, 0xEBF03CC6u,
                                   reinterpret_cast<u32>(direction_sound_context));
}

using NativeSliderCtorFn = void *(*)(void *, void *, const void *, float, float);

static void paint_stepped_slider(void *control, unsigned stops);

static constexpr Color text_color = {1.0f, 1.0f, 1.0f, 1.0f};

static void update_display(UiSlider *slider) {
    unsigned len = 0;
    if (!slider) {
        return;
    }
    char number[32];
    number[0] = 0;
    if (slider->decimals > 0) {
        int decimals = slider->decimals > 4 ? 4 : slider->decimals;
        int scale = 1;
        float val = slider->value;
        if (val < 0.0f) {
            append(number, sizeof(number), &len, "-");
            val = -val;
        }
        for (int i = 0; i < decimals; i++) {
            scale *= 10;
        }
        int whole = static_cast<int>(val);
        int frac = static_cast<int>((val - static_cast<float>(whole)) * static_cast<float>(scale) + 0.5f);
        if (frac >= scale) {
            whole++;
            frac = 0;
        }
        append_int(number, sizeof(number), &len, whole);
        append(number, sizeof(number), &len, ".");
        for (int div = scale / 10; div > 1 && frac < div; div /= 10) {
            append(number, sizeof(number), &len, "0");
        }
        append_int(number, sizeof(number), &len, frac);
    } else {
        float magnitude = slider->value;
        if (magnitude < 0.f) {
            append(number, sizeof(number), &len, "-");
            magnitude = -magnitude;
        }
        append_int(number, sizeof(number), &len, static_cast<u32>(magnitude + 0.5f));
    }
    unsigned used = ui_copy_utf8(slider->display_text, sizeof(slider->display_text), slider->label_base);
    used += ui_copy_utf8(slider->display_text + used, sizeof(slider->display_text) - used, ": ");
    used += ui_copy_utf8(slider->display_text + used, sizeof(slider->display_text) - used, number);
    ui_copy_utf8(slider->display_text + used, sizeof(slider->display_text) - used, slider->suffix);
    if (slider->screen) {
        ui_cached_text_set(slider->screen, &slider->text_cache, slider->display_text);
    }
}

UiSlider *ui_slider_create(void *screen, const UiSliderSpec *spec) {
    if (!spec || !s || !s->host.heap_alloc || !(spec->min_value <= spec->max_value) ||
        spec->min_value < -2147483000.f || spec->max_value > 2147483000.f || !(spec->step > 0.f) ||
        !(spec->initial_value == spec->initial_value)) {
        return nullptr;
    }
    UiSlider *slider = static_cast<UiSlider *>(ui_heap_alloc(sizeof(UiSlider)));
    if (!slider) {
        return nullptr;
    }
    zero(slider, sizeof(UiSlider));
    slider->screen = screen;
    slider->id = spec->id;
    slider->element.x = spec->x;
    slider->element.y = spec->y;
    slider->element.width = spec->width > 0 ? spec->width : 200;
    slider->element.height = spec->height > UI_LABELED_SLIDER_HEIGHT ? spec->height : UI_LABELED_SLIDER_HEIGHT;
    slider->element.visible = 1;
    slider->element.active = 1;
    slider->element.screen_mask = spec->screen_mask ? spec->screen_mask : 0x80;
    slider->min_val = spec->min_value;
    slider->max_val = spec->max_value;
    slider->step = spec->step;
    slider->decimals = spec->decimals;
    slider->value = spec->initial_value;
    if (slider->value < slider->min_val) {
        slider->value = slider->min_val;
    }
    if (slider->value > slider->max_val) {
        slider->value = slider->max_val;
    }
    slider->on_change = spec->on_change;
    slider->user_data = spec->user_data;
    void *native_memory = ui_seam_heap_alloc(sizeof(UiSliderView));
    if (!native_memory) {
        ui_heap_free(slider);
        return nullptr;
    }
    /* the native slider paints the spritesheet nine-patch, the label and value bindings live in this component */
    slider->native_control = (reinterpret_cast<NativeSliderCtorFn>(SEAM_Slider_ctor))(
        native_memory, ui_screen_game(screen), nullptr, 0.f, 1.f);
    ui_localized_label(slider->label_base, sizeof(slider->label_base), spec->label_key, spec->label_text);
    if (spec->suffix) {
        copy_text(slider->suffix, spec->suffix, sizeof(slider->suffix) - 1);
    }
    update_display(slider);
    return slider;
}

void ui_slider_destroy(UiSlider *slider) {
    if (!slider || !s || !s->host.heap_free) {
        return;
    }
    ui_cached_text_reset(&slider->text_cache);
    (reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(slider->native_control))[NATIVE_VTBL_DELETE]))(
        slider->native_control);
    ui_heap_free(slider);
}

void ui_slider_sync_value(UiSlider *slider, float value) {
    if (!slider || !(value == value)) {
        return;
    }
    if (value < slider->min_val) {
        value = slider->min_val;
    }
    if (value > slider->max_val) {
        value = slider->max_val;
    }
    if (slider->step > 0.0f) {
        float steps = (value - slider->min_val) / slider->step;
        if (steps <= 2147483000.f) {
            steps = static_cast<float>(static_cast<int>(steps + 0.5f));
        }
        value = slider->min_val + steps * slider->step;
        if (value > slider->max_val) {
            value = slider->max_val;
        }
    }
    if (slider->value != value) {
        slider->value = value;
        update_display(slider);
    }
}

void ui_slider_set_value(UiSlider *slider, float value) {
    if (!slider) {
        return;
    }
    float previous = slider->value;
    ui_slider_sync_value(slider, value);
    if (previous != slider->value && slider->on_change) {
        slider->on_change(slider->screen, slider->value, slider->user_data);
    }
}

void ui_slider_set_label(UiSlider *slider, const char *label) {
    char bounded[48];
    ui_copy_utf8(bounded, sizeof(bounded), label);
    if (slider && !streq(slider->label_base, bounded)) {
        ui_copy_utf8(slider->label_base, sizeof(slider->label_base), bounded);
        update_display(slider);
    }
}

float ui_slider_get_value(const UiSlider *slider) {
    return slider ? slider->value : 0.0f;
}

int ui_slider_handle_touch(UiSlider *slider, int touch_x, int touch_y, int touch_down) {
    if (!slider || !slider->element.visible || !slider->element.active) {
        return 0;
    }
    if (touch_down) {
        if (touch_x >= slider->element.x && touch_x <= slider->element.x + slider->element.width &&
            touch_y >= slider->element.y && touch_y <= slider->element.y + slider->element.height) {
            slider->dragging = 1;
        }
    } else {
        slider->dragging = 0;
        return 0;
    }
    if (!slider->dragging) {
        return 0;
    }
    if (slider->element.width <= 0) {
        return 0;
    }
    float pos = static_cast<float>(touch_x - slider->element.x) / static_cast<float>(slider->element.width);
    if (pos < 0.0f) {
        pos = 0.0f;
    }
    if (pos > 1.0f) {
        pos = 1.0f;
    }
    float range = slider->max_val - slider->min_val;
    ui_slider_set_value(slider, slider->min_val + pos * range);
    return 1;
}

int ui_slider_handle_nav(UiSlider *slider, int direction) {
    if (!slider || !slider->element.visible || !slider->element.active) {
        return 0;
    }
    float step;
    step = slider->step > 0.0f ? slider->step : (slider->max_val - slider->min_val) * 0.05f;
    if (direction == 3) {
        ui_slider_set_value(slider, slider->value - step);
        return 1;
    } else if (direction == 4) {
        ui_slider_set_value(slider, slider->value + step);
        return 1;
    }
    return 0;
}

void ui_slider_draw(void *screen, UiSlider *slider) {
    if (!screen || !slider || !slider->element.visible) {
        return;
    }
    float range = slider->max_val - slider->min_val;
    float pos = range > 0.0f ? (slider->value - slider->min_val) / range : 0.0f;
    if (pos < 0.0f) {
        pos = 0.0f;
    }
    if (pos > 1.0f) {
        pos = 1.0f;
    }
    UiElementView *native = static_cast<UiElementView *>(slider->native_control);
    native->x = slider->element.x;
    native->y = slider->element.y + slider->element.height - UI_SLIDER_HEIGHT;
    native->width = slider->element.width;
    native->height = UI_SLIDER_HEIGHT;
    native->visible = slider->element.visible;
    native->active = slider->element.active;
    (reinterpret_cast<UiSliderView *>(native))->position = pos;
    float intervals = range / slider->step;
    unsigned stops = intervals > 0 && intervals < 2147483000.f ? static_cast<unsigned>(intervals + .5f) + 1 : 1;
    /* draw native step markers at thumb positions when they remain visually distinct, Dense ranges use
       continuous rendering with stepped input */
    int stepped = stops > 1 && native->width > UI_SLIDER_THUMB_WIDTH &&
                  (native->width - UI_SLIDER_THUMB_WIDTH) / (stops - 1) >= 4;
    (reinterpret_cast<UiSliderView *>(native))->stepped = static_cast<u8>(stepped);
    (reinterpret_cast<UiSliderView *>(native))->step_count = stepped ? static_cast<int>(stops) : 0;
    if (stepped) {
        paint_stepped_slider(native, stops);
    } else {
        (reinterpret_cast<void (*)(void *)>(SEAM_Slider_render))(native);
    }
    int text_w = slider->text_cache.width;
    int text_x = slider->element.x + ((slider->element.width - text_w) >> 1);
    int text_y = slider->element.y;
    ui_cached_text_draw(screen, &slider->text_cache, static_cast<float>(text_x), static_cast<float>(text_y), 1.0f,
                        &text_color);
}

struct NativeSteppedSlider {
    UiSliderView native;
    void *screen;
    UiSliderCallback on_change;
    void *user_data;
};

constinit static UiNativeVtable stepped_vtable{};

static void paint_stepped_slider(void *control, unsigned stops) {
    UiElementView *element = static_cast<UiElementView *>(control);
    const Color background = {.25f, .25f, .25f, 1.f};
    const Color progress = {.5f, .5f, .5f, 1.f};
    const Color outline = {0.f, 0.f, 0.f, 1.f};
    float position = (static_cast<UiSliderView *>(control))->position;
    int track_top = element->y + (element->height - UI_SLIDER_TRACK_HEIGHT) / 2;
    int left = element->x + 1;
    int top = track_top + 1;
    int right = element->x + element->width - 1;
    int bottom = track_top + UI_SLIDER_TRACK_HEIGHT - 1;
    int thumb_travel = element->width - UI_SLIDER_THUMB_WIDTH;
    if (right <= left || stops < 2) {
        return;
    }
    if (position < 0.f) {
        position = 0.f;
    }
    if (position > 1.f) {
        position = 1.f;
    }
    ui_seam_fill_rect(control, left - 1, top - 1, right + 1, bottom + 1, &outline);
    ui_seam_fill_rect(control, left, top, right, bottom, &background);
    ui_seam_fill_rect(control, left, top, left + static_cast<int>((right - left) * position), bottom, &progress);
    /* Bedrock SliderRenderer draws only interior stops, their colors invert
       against the progress/background, and their height leaves a two-pixel inset */
    for (unsigned index = 1; index + 1 < stops; index++) {
        int x = element->x + UI_SLIDER_THUMB_WIDTH / 2 +
                static_cast<int>(static_cast<float>(thumb_travel) * index / static_cast<float>(stops - 1));
        const Color *color = position * stops > index ? &background : &progress;
        ui_seam_fill_rect(control, x - 1, top + 2, x + 1, bottom - 2, color);
    }
    void *thumb = (static_cast<UiSliderView *>(control))->thumb;
    if (thumb) {
        using DrawFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, float, float);
        ui_seam_nine_patch_set_size(thumb, static_cast<float>(UI_SLIDER_THUMB_WIDTH),
                                    static_cast<float>(UI_SLIDER_HEIGHT));
        (reinterpret_cast<DrawFn>(SEAM_NinePatchLayer_draw))(
            thumb, reinterpret_cast<void *>(SEAM_UiTessellator),
            static_cast<float>(element->x + static_cast<int>(position * thumb_travel)), static_cast<float>(element->y));
    }
    if ((static_cast<UiSliderView *>(control))->element.selected) {
        (reinterpret_cast<ThisFn>((*static_cast<void ***>(control))[SLIDER_VTBL_LAYOUT]))(control);
    }
}

static void stepped_render(void *control) {
    paint_stepped_slider(control, (static_cast<UiSliderView *>(control))->step_count);
}

int ui_stepped_slider_update_from_position(void *control, float position) {
    if (!control || *static_cast<void **>(control) != stepped_vtable.entries) {
        return 0;
    }
    int *values = (static_cast<UiSliderView *>(control))->values.begin;
    unsigned count = (static_cast<UiSliderView *>(control))->step_count;
    if (position < 0.f) {
        position = 0.f;
    }
    if (position > 1.f) {
        position = 1.f;
    }
    unsigned index = static_cast<unsigned>(position * static_cast<float>(count - 1) + .5f);
    ui_stepped_slider_set_value(control, values[index]);
    return 1;
}

int ui_stepped_slider_get_value(const void *control) {
    return control ? (static_cast<const UiSliderView *>(control))->value : 0;
}

void ui_stepped_slider_set_value(void *control, int value) {
    if (!control) {
        return;
    }
    int *values = (static_cast<UiSliderView *>(control))->values.begin;
    unsigned count = (static_cast<UiSliderView *>(control))->step_count;
    unsigned index = 0;
    if (!values || count < 2) {
        return;
    }
    while (index + 1 < count && value > values[index]) {
        index++;
    }
    (static_cast<UiSliderView *>(control))->value = values[index];
    (static_cast<UiSliderView *>(control))->value_index = static_cast<int>(index);
    (static_cast<UiSliderView *>(control))->position = static_cast<float>(index) / static_cast<float>(count - 1);
}

static void stepped_value_changed(void *object, void *) {
    NativeSteppedSlider *slider = static_cast<NativeSteppedSlider *>(object);
    if (!slider->native.dragging && slider->on_change) {
        slider->on_change(slider->screen, static_cast<float>(ui_stepped_slider_get_value(object)), slider->user_data);
    }
}

int ui_stepped_slider_create_shared(void *screen, const int *values, unsigned count, int initial_value,
                                    UiSliderCallback on_change, void *user_data, UiShared *out) {
    if (!screen || !values || count < 2 || count > 256 || !out) {
        return 0;
    }
    zero(out, sizeof(*out));
    for (unsigned i = 1; i < count; i++) {
        if (values[i] <= values[i - 1]) {
            return 0;
        }
    }
    NativeSteppedSlider *memory = static_cast<NativeSteppedSlider *>(ui_seam_heap_alloc(sizeof(*memory)));
    NativeSteppedSlider *slider =
        static_cast<NativeSteppedSlider *>(memory ? (reinterpret_cast<NativeSliderCtorFn>(SEAM_Slider_ctor))(
                                                        memory, ui_screen_game(screen), nullptr, 0.f, 1.f)
                                                  : nullptr);
    if (!slider) {
        return 0;
    }
    if (!stepped_vtable.entries &&
        (!ui_native_vtable_clone(&stepped_vtable, *reinterpret_cast<void **>(slider), 0x84, 16) ||
         !ui_native_vtable_patch(&stepped_vtable, 0x80 / 4, reinterpret_cast<void *>(stepped_value_changed), nullptr) ||
         !ui_native_vtable_patch(&stepped_vtable, 0x1C / 4, reinterpret_cast<void *>(stepped_render), nullptr))) {
        ui_native_vtable_destroy(&stepped_vtable);
        release_obj(slider);
        return 0;
    }
    int *owned = static_cast<int *>(
        (reinterpret_cast<void *(*)(unsigned, int)>(SEAM_gstd_allocator_allocate))(count * sizeof(int), 0));
    if (!owned) {
        release_obj(slider);
        return 0;
    }
    cp(owned, values, count * sizeof(int));
    slider->native.stepped = 1;
    slider->native.values.begin = owned;
    slider->native.values.end = owned + count;
    slider->native.values.capacity = owned + count;
    slider->native.step_count = count;
    slider->screen = screen;
    slider->on_change = on_change;
    slider->user_data = user_data;
    (reinterpret_cast<void (*)(void *, int, int)>((*reinterpret_cast<void ***>(slider))[SLIDER_VTBL_SET_SIZE]))(
        slider, 140, UI_SLIDER_HEIGHT);
    ui_stepped_slider_set_value(slider, initial_value);
    ui_native_vtable_apply(slider, 0, &stepped_vtable);
    return ui_shared_from_object(slider, out);
}

constinit static UiNativeVtable continuous_vtable{};

/* the native slider calls this on every drag move and directional step, so
   the position applies immediately and on release without a separate commit */
static void continuous_value_changed(void *object, void *) {
    NativeSteppedSlider *slider = static_cast<NativeSteppedSlider *>(object);
    if (slider->on_change) {
        slider->on_change(slider->screen, ui_continuous_slider_get_position(object), slider->user_data);
    }
}

float ui_continuous_slider_get_position(const void *control) {
    return control ? (static_cast<const UiSliderView *>(control))->position : 0.f;
}

int ui_continuous_slider_create_shared(void *screen, float initial_position, UiSliderCallback on_change,
                                       void *user_data, UiShared *out) {
    if (!screen || !out) {
        return 0;
    }
    zero(out, sizeof(*out));
    NativeSteppedSlider *memory = static_cast<NativeSteppedSlider *>(ui_seam_heap_alloc(sizeof(*memory)));
    NativeSteppedSlider *slider =
        static_cast<NativeSteppedSlider *>(memory ? (reinterpret_cast<NativeSliderCtorFn>(SEAM_Slider_ctor))(
                                                        memory, ui_screen_game(screen), nullptr, 0.f, 1.f)
                                                  : nullptr);
    if (!slider) {
        return 0;
    }
    if (!continuous_vtable.entries &&
        (!ui_native_vtable_clone(&continuous_vtable, *reinterpret_cast<void **>(slider), 0x84, 16) ||
         !ui_native_vtable_patch(&continuous_vtable, 0x80 / 4, reinterpret_cast<void *>(continuous_value_changed),
                                 nullptr))) {
        ui_native_vtable_destroy(&continuous_vtable);
        release_obj(slider);
        return 0;
    }
    if (initial_position < 0.f) {
        initial_position = 0.f;
    }
    if (initial_position > 1.f) {
        initial_position = 1.f;
    }
    slider->screen = screen;
    slider->on_change = on_change;
    slider->user_data = user_data;
    (reinterpret_cast<void (*)(void *, int, int)>((*reinterpret_cast<void ***>(slider))[SLIDER_VTBL_SET_SIZE]))(
        slider, 140, UI_SLIDER_HEIGHT);
    (reinterpret_cast<UiSliderView *>(slider))->position = initial_position;
    ui_native_vtable_apply(slider, 0, &continuous_vtable);
    return ui_shared_from_object(slider, out);
}
