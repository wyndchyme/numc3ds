#include "keyboard_sound.h"
#include "seams.h"
#include "ui_widgets.h"

constinit static u32 keyboard_event{};

static void play(void *screen, u32 event) {
    u32 previous = keyboard_event;
    keyboard_event = event;
    ui_play_button_sound(screen);
    keyboard_event = previous;
}

void keyboard_sound_play_key(void *screen) {
    play(screen, 0x5B3D3B6Du);
}

void keyboard_sound_play_focus(void *screen) {
    play(screen, 0x6AC0484Cu);
}

u32 keyboard_sound_event(u32 sound) {
    /* JOAAT("numc3ds.keyboard.press"), registered in sounds/sounds.bjson */
    if (sound == SEAM_UiButtonClickSoundHash && keyboard_event) {
        return keyboard_event;
    }
    return sound;
}
