#include "ui/framework/ui_types.h"
#include "ui_toggle.h"
#include "ui_control_metrics.h"
#include "ui_types.h"
#include "ui_menu_theme.h"
#include "../../hook_manager.h"
#include "../../rt.h"

constinit static NuMC3DS_Hook build_sprite{};
constinit static u32 sprite_location[5]{};
constinit static int location_ready{};

static void build_state_sprites(void *button) {
    u32 texture[8];
    void *game = (static_cast<UiButtonView *>(button))->game;
    int *source = (static_cast<UiSwitchButtonView *>(button))->source;
    float *source_size = (static_cast<UiSwitchButtonView *>(button))->source_size;
    if (!location_ready) {
        (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(sprite_location, "textures/gui/controls",
                                                                             0);
        location_ready = 1;
    }
    (reinterpret_cast<TexturePathStateInit>(SEAM_TexturePathStateInit))(
        texture, *reinterpret_cast<void **>(static_cast<u8 *>(game) + GAME_SMALL_FONT_OFFSET - 4), sprite_location, 0);
    (reinterpret_cast<TexturePtrAssign>(SEAM_TexturePtrAssign))(
        static_cast<u8 *>((static_cast<UiSwitchButtonView *>(button))->texture), texture);
    (reinterpret_cast<TexturePtrDtor>(SEAM_TexturePtrDtor))(texture);
    source[0] = 0;
    source[1] = 0;
    source[2] = UI_TOGGLE_WIDTH;
    source[3] = UI_TOGGLE_HEIGHT;
    source_size[0] = UI_TOGGLE_WIDTH;
    source_size[1] = UI_TOGGLE_HEIGHT;
    (static_cast<UiElementView *>(button))->width = UI_TOGGLE_WIDTH;
    (static_cast<UiElementView *>(button))->height = UI_TOGGLE_HEIGHT;
}

int ui_toggle_install() {
    return hook_install_pair(&build_sprite, SEAM_SwitchButton_buildThumb, build_state_sprites, 0xE92D4030u,
                             0xE24DD04Cu);
}
