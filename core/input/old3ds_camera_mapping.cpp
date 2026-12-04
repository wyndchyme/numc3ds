#include <array>
#include "old3ds_camera_mapping.h"

enum {
    BUTTON_A = 0x1,
    BUTTON_B = 0x2,
    BUTTON_SELECT = 0x4,
    BUTTON_START = 0x8,
    BUTTON_RIGHT = 0x10,
    BUTTON_LEFT = 0x20,
    BUTTON_UP = 0x40,
    BUTTON_DOWN = 0x80,
    BUTTON_R = 0x100,
    BUTTON_L = 0x200,
    BUTTON_X = 0x400,
    BUTTON_Y = 0x800,
    BUTTON_ZL = 0x4000,
    BUTTON_ZR = 0x8000,
    /* everything above is remapped, the circle-pad direction flags in the top nibble and the home bits are not */
    BINDABLE_BUTTONS = 0xCFFF,
    CIRCLE_PAD_DIRECTION_FLAGS = 0xF0000000,
};

enum {
    ACTION_JUMP,
    ACTION_USE,
    ACTION_ATTACK,
    ACTION_DROP,
    ACTION_INVENTORY,
    ACTION_CRAFTING,
    ACTION_PREVIOUS_ITEM,
    ACTION_NEXT_ITEM,
    ACTION_CAMERA_VIEW,
    ACTION_SNEAK,
    ACTION_PAUSE,
    ACTION_PAUSE_ALTERNATE,
    ACTION_PREVIOUS_ITEM_ALTERNATE,
    ACTION_NEXT_ITEM_ALTERNATE,
    ACTION_CAMERA_MODIFIER,
    GAMEPLAY_ACTION_COUNT,
    ACTION_LOOK_UP = GAMEPLAY_ACTION_COUNT,
    ACTION_LOOK_DOWN,
    ACTION_LOOK_LEFT,
    ACTION_LOOK_RIGHT,
    BINDING_COUNT,
};

enum {
    LOOK_DIRECTION_UP = 1 << 0,
    LOOK_DIRECTION_DOWN = 1 << 1,
    LOOK_DIRECTION_LEFT = 1 << 2,
    LOOK_DIRECTION_RIGHT = 1 << 3,
    FULL_LOOK_SPEED = 100,
    /* 100 / sqrt(2), so diagonal looks are not faster */
    DIAGONAL_LOOK_SPEED = 70,
    /* the stock circle-pad range scaled to the look range: 166 / 256 */
    CIRCLE_PAD_LOOK_NUMERATOR = 166,
    CIRCLE_PAD_LOOK_DENOMINATOR = 256,
    OUTER_STICK_THRESHOLD = 50,
    OUTER_STICK_SCALE = 5000,
};

/* stock button that each action drives, in action order */
static const u16 stock_buttons[GAMEPLAY_ACTION_COUNT] = {
    BUTTON_A,  BUTTON_L,    BUTTON_R,     BUTTON_B,      BUTTON_X,  BUTTON_Y,  BUTTON_LEFT, BUTTON_RIGHT,
    BUTTON_UP, BUTTON_DOWN, BUTTON_START, BUTTON_SELECT, BUTTON_ZL, BUTTON_ZR, 0,
};

/* physical buttons or chords that trigger each action, zero is unbound */
static const u16 profile_stock[BINDING_COUNT] = {
    BUTTON_A,
    BUTTON_L,
    BUTTON_R,
    BUTTON_B,
    BUTTON_X,
    BUTTON_Y,
    BUTTON_LEFT,
    BUTTON_RIGHT,
    BUTTON_UP,
    BUTTON_DOWN,
    BUTTON_START,
    BUTTON_SELECT,
    BUTTON_ZL,
    BUTTON_ZR,
    0,
    0,
    0,
    0,
    0,
};

static constexpr auto profile_l_circle_pad = [] {
    std::array<u16, BINDING_COUNT> values{};
    values[ACTION_JUMP] = BUTTON_A;
    values[ACTION_USE] = BUTTON_B;
    values[ACTION_ATTACK] = BUTTON_R;
    values[ACTION_DROP] = BUTTON_L | BUTTON_Y;
    values[ACTION_INVENTORY] = BUTTON_X;
    values[ACTION_CRAFTING] = BUTTON_Y;
    values[ACTION_PREVIOUS_ITEM] = BUTTON_LEFT;
    values[ACTION_NEXT_ITEM] = BUTTON_RIGHT;
    values[ACTION_CAMERA_VIEW] = BUTTON_UP;
    values[ACTION_SNEAK] = BUTTON_DOWN;
    values[ACTION_PAUSE] = BUTTON_START;
    values[ACTION_PAUSE_ALTERNATE] = BUTTON_SELECT;
    values[ACTION_PREVIOUS_ITEM_ALTERNATE] = BUTTON_ZL;
    values[ACTION_NEXT_ITEM_ALTERNATE] = BUTTON_ZR;
    values[ACTION_CAMERA_MODIFIER] = BUTTON_L;
    return values;
}();

static constexpr auto profile_abxy = [] {
    std::array<u16, BINDING_COUNT> values{};
    values[ACTION_JUMP] = BUTTON_UP;
    values[ACTION_USE] = BUTTON_L;
    values[ACTION_ATTACK] = BUTTON_R;
    values[ACTION_DROP] = BUTTON_L | BUTTON_DOWN;
    values[ACTION_INVENTORY] = BUTTON_SELECT;
    values[ACTION_CRAFTING] = BUTTON_L | BUTTON_R;
    values[ACTION_PREVIOUS_ITEM] = BUTTON_LEFT;
    values[ACTION_NEXT_ITEM] = BUTTON_RIGHT;
    values[ACTION_SNEAK] = BUTTON_DOWN;
    values[ACTION_PAUSE] = BUTTON_START;
    values[ACTION_PREVIOUS_ITEM_ALTERNATE] = BUTTON_ZL;
    values[ACTION_NEXT_ITEM_ALTERNATE] = BUTTON_ZR;
    values[ACTION_LOOK_UP] = BUTTON_X;
    values[ACTION_LOOK_DOWN] = BUTTON_B;
    values[ACTION_LOOK_LEFT] = BUTTON_Y;
    values[ACTION_LOOK_RIGHT] = BUTTON_A;
    return values;
}();

static const u16 *mode_profile(CameraMode mode) {
    switch (mode) {
        case CAMERA_MODE_L_CIRCLE_PAD:
            return profile_l_circle_pad.data();
        case CAMERA_MODE_ABXY:
            return profile_abxy.data();
        default:
            return profile_stock;
    }
}

static int is_chord(u32 binding) {
    return (binding & (binding - 1)) != 0;
}

static int look_axis(u32 directions, u32 positive, u32 negative) {
    return static_cast<int>((directions & positive) != 0) - static_cast<int>((directions & negative) != 0);
}

static int scale_axis(int value, int gain, int curve, int acceleration) {
    int result = value * gain / 100;
    if (curve != CAMERA_CURVE_LINEAR || acceleration != 0) {
        int magnitude = value < 0 ? -value : value;
        int strength = magnitude > FULL_LOOK_SPEED ? FULL_LOOK_SPEED : magnitude;
        if (curve == CAMERA_CURVE_PRECISION) {
            result = result * strength / 100;
        } else if (curve == CAMERA_CURVE_QUICK) {
            result = result * (200 - strength) / 100;
        }
        if (strength > OUTER_STICK_THRESHOLD) {
            result =
                result * (OUTER_STICK_SCALE + acceleration * (strength - OUTER_STICK_THRESHOLD)) / OUTER_STICK_SCALE;
        }
    }
    return result < -32768 ? -32768 : (result > 32767 ? 32767 : result);
}

void camera_mapping_scale_look(CameraSample *sample) {
    int curve = old3ds_camera_setting(CAMERA_SETTING_CURVE);
    int acceleration = old3ds_camera_setting(CAMERA_SETTING_ACCELERATION);
    sample->look_x =
        static_cast<s16>(scale_axis(sample->look_x, old3ds_camera_setting(CAMERA_SETTING_LOOK_X), curve, acceleration));
    sample->look_y =
        static_cast<s16>(scale_axis(sample->look_y, old3ds_camera_setting(CAMERA_SETTING_LOOK_Y), curve, acceleration));
}

void camera_mapping_apply(CameraInputState *state, CameraSample *sample, CameraMode mode, int gameplay) {
    u32 physical = sample->buttons & BINDABLE_BUTTONS;
    u32 previous = state->previous_buttons;
    state->previous_buttons = physical;
    if (!gameplay) {
        state->gameplay = 0;
        state->camera_latched = 0;
        return;
    }
    if (mode != CAMERA_MODE_CIRCLE_PAD_PRO) {
        sample->look_x = 0;
        sample->look_y = 0;
    }
    if (!state->gameplay || state->mode != static_cast<int>(mode)) {
        /* a button held while the screen or mode changed must not become a fresh press */
        state->suppressed |= previous;
        state->camera_latched = 0;
    }
    state->gameplay = 1;
    state->mode = static_cast<int>(mode);
    state->suppressed &= physical;
    state->chord_consumed &= physical;

    const u16 *profile = mode_profile(mode);
    u32 held = physical & ~state->suppressed;
    /* a held chord suppresses its component buttons until each is released */
    u32 chord_buttons = 0;
    for (unsigned action = 0; action < BINDING_COUNT; action++) {
        if (action == ACTION_CAMERA_MODIFIER) {
            continue;
        }
        u32 binding = profile[action];
        if (binding && is_chord(binding) && (held & binding) == binding) {
            chord_buttons |= binding;
        }
    }

    u32 result = sample->buttons & ~BINDABLE_BUTTONS;
    u32 directions = 0;
    for (unsigned action = 0; action < BINDING_COUNT; action++) {
        if (action == ACTION_CAMERA_MODIFIER) {
            continue;
        }
        u32 binding = profile[action];
        if (!binding || (held & binding) != binding) {
            continue;
        }
        if (!is_chord(binding) && (binding & (chord_buttons | state->chord_consumed))) {
            continue;
        }
        if (action >= ACTION_LOOK_UP) {
            directions |= 1u << (action - ACTION_LOOK_UP);
        } else {
            result |= stock_buttons[action];
        }
    }
    state->chord_consumed |= chord_buttons;

    u32 modifier = profile[ACTION_CAMERA_MODIFIER];
    int modifier_held = modifier && (held & modifier) == modifier;
    int toggle = old3ds_camera_setting(CAMERA_SETTING_MODIFIER_TOGGLE) != 0;
    if (toggle && modifier_held && (previous & modifier) != modifier) {
        state->camera_latched = !state->camera_latched;
    }
    if (mode == CAMERA_MODE_L_CIRCLE_PAD && (toggle ? state->camera_latched : modifier_held)) {
        sample->look_x = static_cast<s16>(sample->move_x * CIRCLE_PAD_LOOK_NUMERATOR / CIRCLE_PAD_LOOK_DENOMINATOR);
        sample->look_y = static_cast<s16>(sample->move_y * CIRCLE_PAD_LOOK_NUMERATOR / CIRCLE_PAD_LOOK_DENOMINATOR);
        sample->move_x = 0;
        sample->move_y = 0;
        result &= ~CIRCLE_PAD_DIRECTION_FLAGS;
    } else if (mode == CAMERA_MODE_ABXY) {
        int x = look_axis(directions, LOOK_DIRECTION_RIGHT, LOOK_DIRECTION_LEFT);
        int y = look_axis(directions, LOOK_DIRECTION_UP, LOOK_DIRECTION_DOWN);
        int speed = x && y ? DIAGONAL_LOOK_SPEED : FULL_LOOK_SPEED;
        sample->look_x = static_cast<s16>(x * speed);
        sample->look_y = static_cast<s16>(y * speed);
    }
    sample->buttons = result;
    camera_mapping_scale_look(sample);
}
