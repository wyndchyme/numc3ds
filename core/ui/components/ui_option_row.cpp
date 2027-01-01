#include "ui_option_row.h"
#include "ui_localize.h"
#include "ui_native_vtable.h"
#include "ui_seam_bridge.h"
#include "ui_runtime.h"
#include "ui_control_metrics.h"

enum {
    OPTION_ROW_BYTES = 0x70,
    OPTION_ROW_VTABLE_BYTES = 0xA0,
    OPTION_ROW_LAYOUT_SLOT = 9,
    OPTION_ROW_CAPTION_SLOT = 0x94 / 4,
    OPTION_ROW_CAPTION_HEIGHT_SLOT = 0x98 / 4
};
struct AlignedOptionRow {
    u8 native[OPTION_ROW_BYTES];
    const UiElementView *horizontal_reference;
    const char *label_key;
    const char *section_key, *section_text;
    UiOptionRowFormat format;
    void *format_context;
    int indent;
    int indented_x;
};

constinit static UiNativeVtable aligned_vtable{};
static void (*native_layout)(void *);
static void (*native_caption)(u32 *, void *, void *);
static int (*native_caption_height)(void *);

static int caption_height(void *object) {
    int height = native_caption_height(object);
    return (static_cast<AlignedOptionRow *>(object))->section_key ? height + 2 * UI_REFERENCE_TEXT_LINE_STEP : height;
}

int ui_option_row_create_bound_shared(const UiShared *child, const void *option, UiShared *row) {
    if (!child || !child->object || !child->control || !option || !row) {
        return 0;
    }
    zero(row, sizeof(*row));
    void *memory = ui_seam_heap_alloc(0x6C);
    void *object =
        memory ? (reinterpret_cast<void *(*)(void *, const void *, const UiShared *, int, int)>(SEAM_OptionItem_ctor))(
                     memory, option, child, 0, 0)
               : nullptr;
    if (!object) {
        return 0;
    }
    (reinterpret_cast<ThisFn>(SEAM_OptionItem_layoutChildren))(object);
    return ui_shared_from_object(object, row);
}

static void layout_aligned_row(void *object) {
    const UiElementView *reference = (static_cast<AlignedOptionRow *>(object))->horizontal_reference;
    AlignedOptionRow *row = static_cast<AlignedOptionRow *>(object);
    UiElementView *bounds = static_cast<UiElementView *>(object);
    /* the list sets x again before most layouts, but not before all of them */
    if (row->indent && bounds->x != row->indented_x) {
        bounds->x += row->indent;
        row->indented_x = bounds->x;
    }
    native_layout(object);
    if (!reference) {
        return;
    }
    UiElementView *child = static_cast<UiElementView *>(ui_option_item_first_child(object));
    if (reference != child) {
        (static_cast<UiElementView *>(object))->width = reference->width + UI_OPTION_CHILD_INSET * 2;
        ui_element_copy_horizontal_bounds(child, reference);
    }
}

static void localized_caption(u32 *out, void *object, void *game) {
    AlignedOptionRow *row = static_cast<AlignedOptionRow *>(object);
    const char *key = row->label_key;
    if (row->format) {
        char text[192];
        row->format(row->format_context, text, sizeof(text));
        ui_seam_string_init(out, text);
        return;
    }
    if (row->section_key) {
        char title[128], caption[128], text[260];
        ui_localized_label(title, sizeof(title), row->section_key, row->section_text);
        ui_localized_label(caption, sizeof(caption), key, ui_option_item_label(object));
        unsigned length = 0;
        append(text, sizeof(text), &length, title);
        append(text, sizeof(text), &length, "\n\n");
        append(text, sizeof(text), &length, caption);
        ui_seam_string_init(out, text);
    } else if (key) {
        ui_localized_string(key, ui_option_item_label(object), out);
    } else {
        native_caption(out, object, game);
    }
}

int ui_option_row_set_formatter(void *object, UiOptionRowFormat format, void *context) {
    if (!object || *static_cast<void **>(object) != aligned_vtable.entries) {
        return 0;
    }
    AlignedOptionRow *row = static_cast<AlignedOptionRow *>(object);
    row->format = format;
    row->format_context = context;
    return 1;
}

void ui_option_row_set_indent(void *object, int indent) {
    AlignedOptionRow *row = static_cast<AlignedOptionRow *>(object);
    if (row && *reinterpret_cast<void **>(row) == aligned_vtable.entries && !row->indent) {
        row->indent = indent;
        /* no layout yet, the list has not given the row its place */
        row->indented_x = -1;
    }
}

void ui_option_row_set_section(void *object, const char *key, const char *text) {
    AlignedOptionRow *row = static_cast<AlignedOptionRow *>(object);
    if (!row || *reinterpret_cast<void **>(row) != aligned_vtable.entries) {
        return;
    }
    row->section_key = key;
    row->section_text = text;
    layout_aligned_row(row);
}

int ui_option_row_create_shared(const UiShared *child, const char *label_key, const char *label_text,
                                const UiElementView *horizontal_reference, UiShared *row) {
    u32 label = 0;
    if (!child || !child->object || !child->control || !row) {
        return 0;
    }
    zero(row, sizeof(*row));
    if (!ui_localized_string(label_key, label_text, &label)) {
        return 0;
    }
    int extended = horizontal_reference || (label_key && label_key[0]);
    void *memory = ui_seam_heap_alloc(extended ? sizeof(AlignedOptionRow) : static_cast<int>(OPTION_ROW_BYTES));
    void *object = memory ? (reinterpret_cast<void *(*)(void *, const void *, const UiShared *)>(SEAM_OptionsRow_ctor))(
                                memory, &label, child)
                          : nullptr;
    ui_seam_string_destroy(&label);
    if (!object) {
        return 0;
    }
    if (extended) {
        if (!aligned_vtable.entries &&
            (!ui_native_vtable_clone(&aligned_vtable, *static_cast<void **>(object), OPTION_ROW_VTABLE_BYTES, 8) ||
             !ui_native_vtable_patch(&aligned_vtable, OPTION_ROW_LAYOUT_SLOT,
                                     reinterpret_cast<void *>(layout_aligned_row),
                                     reinterpret_cast<void **>(&native_layout)) ||
             !ui_native_vtable_patch(&aligned_vtable, OPTION_ROW_CAPTION_SLOT,
                                     reinterpret_cast<void *>(localized_caption),
                                     reinterpret_cast<void **>(&native_caption)) ||
             !ui_native_vtable_patch(&aligned_vtable, OPTION_ROW_CAPTION_HEIGHT_SLOT,
                                     reinterpret_cast<void *>(caption_height),
                                     reinterpret_cast<void **>(&native_caption_height)))) {
            ui_native_vtable_destroy(&aligned_vtable);
            release_obj(object);
            return 0;
        }
        (static_cast<AlignedOptionRow *>(object))->horizontal_reference = horizontal_reference;
        (static_cast<AlignedOptionRow *>(object))->label_key = label_key;
        (static_cast<AlignedOptionRow *>(object))->section_key = nullptr;
        (static_cast<AlignedOptionRow *>(object))->section_text = nullptr;
        (static_cast<AlignedOptionRow *>(object))->format = nullptr;
        (static_cast<AlignedOptionRow *>(object))->format_context = nullptr;
        (static_cast<AlignedOptionRow *>(object))->indent = 0;
        (static_cast<AlignedOptionRow *>(object))->indented_x = 0;
        ui_native_vtable_apply(object, 0, &aligned_vtable);
        layout_aligned_row(object);
    } else {
        (reinterpret_cast<void (*)(void *)>(SEAM_OptionItem_layoutChildren))(object);
    }
    return ui_shared_from_object(object, row);
}
