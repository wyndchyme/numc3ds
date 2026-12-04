#ifndef NUMC3DS_KEYBOARD_SCENE_H
#define NUMC3DS_KEYBOARD_SCENE_H

#include "keyboard_japanese_layout.h"
#include "keyboard_layout_flags.h"
#include "keyboard_textbox.h"

enum { KEYBOARD_BACKGROUND_CHANNEL = 139 };
/* TextArea_01 P_textArea: center (0,90), size (320,60), on the 320x240 screen */
enum {
    KEYBOARD_STOCK_TEXTBOX_X = KEYBOARD_TEXTBOX_X,
    KEYBOARD_STOCK_TEXTBOX_Y = KEYBOARD_TEXTBOX_Y,
    KEYBOARD_STOCK_TEXTBOX_WIDTH = KEYBOARD_TEXTBOX_WIDTH,
    KEYBOARD_STOCK_TEXTBOX_HEIGHT = KEYBOARD_TEXTBOX_HEIGHT
};
static const char keyboard_scene_symbols_resource[] = "textures/gui/spritesheet";

using UiKeyboardKeyVisitor = void (*)(void *, unsigned, const UiKeyboardKeyLayout *, const char *);
using UiKeyboardSpriteVisitor = void (*)(void *, unsigned, const UiKeyboardSpriteLayout *);

static inline int keyboard_scene_key_visible(unsigned index, unsigned page, unsigned caps, unsigned flags,
                                             unsigned language) {
    UiKeyboardKeyLayout key = keyboard_layout_key(index, page, caps, language, flags);
    if ((flags & KEYBOARD_LAYOUT_TEXTBOX_BLOCKOUT) && key.y < KEYBOARD_STOCK_TEXTBOX_HEIGHT &&
        key.y + key.height > KEYBOARD_STOCK_TEXTBOX_Y) {
        return 0;
    }
    if (index == UI_KEYBOARD_COMMAND_INDEX && !(flags & KEYBOARD_LAYOUT_ALLOW_COMMAND)) {
        return 0;
    }
    if (index == UI_KEYBOARD_TAB_INDEX && !(flags & KEYBOARD_LAYOUT_ALLOW_TAB)) {
        return 0;
    }
    return key.id >= 0;
}

/* Adjacent native button borders share their final two texture pixels */
static inline UiKeyboardKeyLayout keyboard_scene_button_bounds(const UiKeyboardKeyLayout *key, unsigned page,
                                                               unsigned caps, unsigned flags, unsigned language) {
    UiKeyboardKeyLayout bounds = *key;
    for (unsigned int index = 0; index < UI_KEYBOARD_MAIN_KEY_COUNT + UI_KEYBOARD_CONTROL_COUNT; index++) {
        UiKeyboardKeyLayout neighbor = keyboard_layout_key(index, page, caps, language, flags);
        int horizontal_gap = neighbor.x - (key->x + key->width);
        int vertical_gap = neighbor.y - (key->y + key->height);
        if (neighbor.id == key->id || !keyboard_scene_key_visible(index, page, caps, flags, language)) {
            continue;
        }
        if (horizontal_gap >= -1 && horizontal_gap <= 1 && neighbor.y < key->y + key->height &&
            neighbor.y + neighbor.height > key->y) {
            bounds.width = neighbor.x - key->x + 2;
        }
        if (vertical_gap >= -1 && vertical_gap <= 1 && neighbor.x < key->x + key->width &&
            neighbor.x + neighbor.width > key->x) {
            bounds.height = neighbor.y - key->y + 2;
        }
    }
    return bounds;
}

static inline UiKeyboardKeyLayout keyboard_scene_suggestion_bounds(unsigned page, unsigned caps, unsigned flags,
                                                                   unsigned language) {
    UiKeyboardKeyLayout bounds = {-1, 320, 192, 0, KEYBOARD_SUGGESTION_HEIGHT, ""};
    int right = 0;
    for (unsigned int index = 0; index < UI_KEYBOARD_MAIN_KEY_COUNT + UI_KEYBOARD_CONTROL_COUNT; index++) {
        UiKeyboardKeyLayout key = keyboard_layout_key(index, page, caps, language, flags);
        if (!keyboard_scene_key_visible(index, page, caps, flags, language) || key.y < 60 || key.y >= 192) {
            continue;
        }
        if (key.y < bounds.y) {
            bounds.y = key.y;
            bounds.x = key.x;
            right = key.x + key.width;
        } else if (key.y == bounds.y) {
            if (key.x < bounds.x) {
                bounds.x = key.x;
            }
            if (key.x + key.width > right) {
                right = key.x + key.width;
            }
        }
    }
    bounds.y -= bounds.height;
    bounds.width = right - bounds.x;
    return bounds;
}

/* shared borders belong to the right or bottom neighbor, even across a tall key's rows */
static inline int keyboard_scene_before(const UiKeyboardKeyLayout *key, const UiKeyboardKeyLayout *neighbor) {
    int horizontal_gap = neighbor->x - (key->x + key->width);
    int vertical_gap = neighbor->y - (key->y + key->height);
    return (horizontal_gap >= -2 && horizontal_gap <= 1 && neighbor->y < key->y + key->height &&
            neighbor->y + neighbor->height > key->y) ||
           (vertical_gap >= -2 && vertical_gap <= 1 && neighbor->x < key->x + key->width &&
            neighbor->x + neighbor->width > key->x);
}

static inline void keyboard_scene_each_key(unsigned page, unsigned caps, unsigned flags, unsigned language,
                                           UiKeyboardKeyVisitor visit, void *context) {
    enum { key_count = UI_KEYBOARD_MAIN_KEY_COUNT + UI_KEYBOARD_CONTROL_COUNT };
    UiKeyboardKeyLayout keys[key_count];
    unsigned pending[key_count] = {};
    unsigned char remaining[key_count];
    unsigned i;
    for (i = 0; i < key_count; i++) {
        keys[i] = keyboard_layout_key(i, page, caps, language, flags);
        remaining[i] = static_cast<unsigned char>(keyboard_scene_key_visible(i, page, caps, flags, language));
    }
    for (i = 0; i < key_count; i++) {
        if (!remaining[i]) {
            continue;
        }
        for (unsigned int j = 0; j < key_count; j++) {
            if (j != i && remaining[j] && keyboard_scene_before(&keys[j], &keys[i])) {
                pending[i]++;
            }
        }
    }
    for (unsigned int emitted = 0; emitted < key_count; emitted++) {
        unsigned next = key_count;
        for (i = 0; i < key_count; i++) {
            if (!remaining[i] || pending[i]) {
                continue;
            }
            if (next == key_count || keys[i].y < keys[next].y ||
                (keys[i].y == keys[next].y && keys[i].x < keys[next].x)) {
                next = i;
            }
        }
        if (next == key_count) {
            break;
        }
        visit(context, next, &keys[next], keys[next].label);
        remaining[next] = 0;
        for (i = 0; i < key_count; i++) {
            if (remaining[i] && keyboard_scene_before(&keys[next], &keys[i])) {
                pending[i]--;
            }
        }
    }
}

static inline UiKeyboardKeyLayout keyboard_scene_language_menu(unsigned page, unsigned caps, unsigned flags,
                                                               unsigned language, unsigned count) {
    unsigned roman = !page || page == 18 || page == 19;
    unsigned index = UI_KEYBOARD_LANGUAGE_INDEX;
    if ((keyboard_language_is_japanese(language) && !roman) || (page > 0 && page < 10)) {
        index = 80;
    }
    UiKeyboardKeyLayout anchor = keyboard_layout_key(index, page, caps, language, flags);
    int height = static_cast<int>(count) * KEYBOARD_LANGUAGE_MENU_ITEM_HEIGHT + 2;
    int y = anchor.y < 71 ? anchor.y + anchor.height : anchor.y - height;
    if (y < 0) {
        y = 0;
    }
    if (y + height > 240) {
        y = 240 - height;
    }
    int width = KEYBOARD_LANGUAGE_MENU_ITEM_WIDTH + 2;
    int x = anchor.x > 320 - width ? 320 - width : anchor.x;
    return (UiKeyboardKeyLayout){-1, x, y, width, height, ""};
}

static inline void keyboard_scene_icon(unsigned index, const UiKeyboardKeyLayout *key, int source,
                                       UiKeyboardSpriteVisitor visit, void *context) {
    UiKeyboardSpriteLayout sprite = {
        key->x + (key->width - 16) / 2, key->y + (key->height - 16) / 2, 16, 16, source, 224, 16, 16};
    if (index == 4 || index == 5) {
        /* all three case glyphs have ink bounds (4,2)..(11,13) in their cells */
        sprite.x = key->x + (key->width - 7) / 2;
        sprite.y = key->y + (key->height - 11) / 2;
        sprite.width = sprite.source_width = 7;
        sprite.height = sprite.source_height = 11;
        sprite.source_x += 4;
        sprite.source_y += 2;
    }
    if (index < 4 || index >= 7) {
        int vertical = source == 128 || source == 144;
        int width = vertical ? 5 : 7;
        int height = vertical ? 7 : 5;
        sprite.x = key->x + (key->width - width) / 2;
        sprite.y = key->y + (key->height - height) / 2;
        sprite.width = sprite.source_width = width;
        sprite.height = sprite.source_height = height;
        sprite.source_x += vertical ? 5 : 4;
        sprite.source_y += vertical ? 4 : 5;
    }
    visit(context, index, &sprite);
}

static inline void keyboard_scene_each_visible_sprite(unsigned page, unsigned caps, unsigned flags, unsigned language,
                                                      UiKeyboardSpriteVisitor visit, void *context) {
    UiKeyboardKeyLayout key;
    for (unsigned int i = 0; i < 4; i++) {
        key = keyboard_layout_key(UI_KEYBOARD_ARROW_BEGIN + i, page, caps, language, flags);
        key = keyboard_scene_button_bounds(&key, page, caps, flags, language);
        keyboard_scene_icon(i, &key, 112 + static_cast<int>(i) * 16, visit, context);
    }
    key = keyboard_layout_key(UI_KEYBOARD_DELETE_INDEX, page, caps, language, flags);
    if (!keyboard_language_is_japanese(language) || (page != 12 && page != 13)) {
        keyboard_scene_icon(6, &key, 224, visit, context);
    }
    if (page > 0 && page < UI_KEYBOARD_SYMBOL_BEGIN) {
        key = keyboard_layout_key(UI_KEYBOARD_CAPS_INDEX, page, caps, language, flags);
        keyboard_scene_icon(4, &key, 208, visit, context);
    }
    if (page && page < UI_KEYBOARD_SYMBOL_BEGIN + 3) {
        key = keyboard_layout_key(UI_KEYBOARD_PAGE_LEFT_INDEX, page, caps, language, flags);
        key = keyboard_scene_button_bounds(&key, page, caps, flags, language);
        if (key.id >= 0) {
            keyboard_scene_icon(8, &key, 112, visit, context);
        }
        key = keyboard_layout_key(UI_KEYBOARD_PAGE_RIGHT_INDEX, page, caps, language, flags);
        key = keyboard_scene_button_bounds(&key, page, caps, flags, language);
        if (key.id >= 0) {
            keyboard_scene_icon(9, &key, 160, visit, context);
        }
    }
}

#endif
