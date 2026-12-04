#ifndef NUMC3DS_UI_H
#define NUMC3DS_UI_H
#include "numc3ds_abi.h"

enum { NUMC3DS_UI_SERVICE = 0x55493031u, NUMC3DS_UI_VERSION = 2 };

/* strings are borrowed until the catalogue closes, all callbacks run on the game's UI thread, edit receives the
   catalogue screen as its parent */
typedef struct {
    const char *name, *author, *version, *description, *icon, *status;
    numc3ds_s32 icon_type, icon_width, icon_height, editable;
} NuMC3DS_UiCatalogueItem;

typedef struct {
    numc3ds_u32 size;
    void *context;
    numc3ds_u32 (*count)(void *context);
    numc3ds_s32 (*item)(void *context, numc3ds_u32 index, NuMC3DS_UiCatalogueItem *item);
    void (*edit)(void *context, numc3ds_u32 index, void *parent);
    void (*release)(void *context);
} NuMC3DS_UiCatalogueSource;

/* stock main menu buttons, identified by the id the game assigns them */
enum {
    NUMC3DS_MENU_PLAY = 0,
    NUMC3DS_MENU_OPTIONS = 1,
    NUMC3DS_MENU_SKINS = 2,
    NUMC3DS_MENU_ACHIEVEMENTS = 3,
    NUMC3DS_MENU_MANUAL = 4,
    NUMC3DS_MENU_MULTIPLAYER = 5,
    NUMC3DS_MENU_STORE = 6
};

enum { NUMC3DS_MENU_BUTTON_REPLACE = 1, NUMC3DS_MENU_BUTTON_REMOVE = 2 };

/* Bottom-screen pixel geometry of a replaced button for one draw, the icon
 * rectangle is the stock icon slot, already shifted while the button is pressed */
typedef struct {
    numc3ds_s32 x, y, width, height;
    numc3ds_s32 icon_x, icon_y, icon_width, icon_height;
    numc3ds_s32 pressed, selected;
} NuMC3DS_UiMenuButtonFrame;

/* REPLACE keeps the stock button + position, changes label, routes presses to pressed. draw_icon (if set) draws
   instead of the stock icon, Screen takes the stock rect fill call. REMOVE drops the button and moves the ones below up */
typedef struct {
    numc3ds_u32 size;
    numc3ds_s32 stock_id;
    numc3ds_u32 action;
    const char *label; /* Copied, REPLACE only */
    void *context;
    void (*draw_icon)(void *context, void *screen, const NuMC3DS_UiMenuButtonFrame *frame);
    void (*pressed)(void *context, void *screen);
} NuMC3DS_UiMenuButton;

typedef struct {
    numc3ds_u32 size, version;
    /* takes ownership of source.context only on success */
    numc3ds_s32 (*show_catalogue)(void *parent, const NuMC3DS_UiCatalogueSource *source);
    const char *host_build_label;
    /* returns 0 on success, register before the main menu is first shown, a later registration for the same
       stock button replaces the earlier one */
    numc3ds_s32 (*set_main_menu_button)(const NuMC3DS_UiMenuButton *button);
} NuMC3DS_UiServiceV2;

#endif
