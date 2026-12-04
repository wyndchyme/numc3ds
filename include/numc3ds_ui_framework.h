#ifndef NUMC3DS_UI_FRAMEWORK_H
#define NUMC3DS_UI_FRAMEWORK_H
#include "numc3ds_abi.h"


enum { NUMC3DS_UI_FRAMEWORK_SERVICE = 0x55494631u, NUMC3DS_UI_FRAMEWORK_VERSION = 1u };

struct InventoryNative;
struct InventoryStack;
struct UiButtonView;
typedef struct InventorySlot {
    const void *collection;
    int index;
} InventorySlot;
typedef struct InventoryAccess {
    void (*read)(void *, InventorySlot, struct InventoryStack *);
    numc3ds_u32 (*flags)(void *, InventorySlot);
    int (*can_take)(void *, InventorySlot, numc3ds_u32);
    int (*can_place)(void *, InventorySlot, const struct InventoryStack *);
    numc3ds_u32 (*limit)(void *, InventorySlot, const struct InventoryStack *);
    int (*replace)(void *, InventorySlot, const struct InventoryStack *, const struct InventoryStack *);
    int (*move)(void *, InventorySlot, InventorySlot, const struct InventoryStack *, const struct InventoryStack *,
                numc3ds_u32);
    int (*can_select_cursor_quantity)(void *, InventorySlot);
} InventoryAccess;

typedef struct {
    int x, y, width, height;
} NuMC3DS_UiRect;

typedef struct {
    NuMC3DS_UiRect bounds;
    int id, active, visible, selected;
} NuMC3DS_UiButtonInfo;

/* native screen and widget pointers are borrowed on the UI thread, buttons belong to the screen they were created
   on, optional inventory adapters preserve the intercepted entry points' native ABI */
typedef struct {
    numc3ds_u32 size, version;
    void *(*create_button)(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                           int screen_mask);
    void (*set_button_label)(void *button, const char *label);
    void (*set_manual_render)(void *button, int manual);
    void (*draw_button)(void *screen, void *button, int touch_x, int touch_y);
    void (*button_info)(const void *button, NuMC3DS_UiButtonInfo *output);
    void (*button_state)(void *button, int active, int visible);
    void *(*find_button)(void *screen, int id);
    void (*fill)(void *screen, NuMC3DS_UiRect bounds, const float color[4]);
    void (*draw_stack)(void *screen, const void *stack, int x, int y);
    void (*play_click)(void *screen);
    void (*refresh_inventory)(void *screen);
    int (*reserve_inventory)(void *screen, numc3ds_u32 slots);
    int (*inventory_open)(struct InventoryNative *, void *screen);
    int (*inventory_is_slot)(const struct InventoryNative *, int id);
    numc3ds_u32 (*inventory_enumerate)(const struct InventoryNative *, struct InventorySlot *);
    numc3ds_u32 (*inventory_destinations)(const struct InventoryNative *, int source, struct InventorySlot *);
    void (*inventory_render)(void *screen, numc3ds_u32 mask);
    void *(*inventory_screen)(const struct InventoryNative *);
    const InventoryAccess *inventory_access;
    InventorySlot (*inventory_slot)(const struct InventoryNative *, int id);
    int (*inventory_hover)(void *screen, int *id);
    int (*inventory_open_as)(struct InventoryNative *, void *screen, numc3ds_u32 layout_vtable);
    int (*inventory_bind_button)(void *screen, void *button);
    void (*remove_button)(void *screen, void *button);
    int (*button_pressed)(void *screen, const void *button);
    void (*touch_position)(void *screen, int *x, int *y);
    void (*cancel_inventory_gesture)(void *screen);
    const struct InventoryNative *(*inventory_context)(void *screen);
    void (*inventory_focus)(void *screen, struct UiButtonView *button);
    numc3ds_u32 (*inventory_transfer)(const struct InventoryNative *, InventorySlot source, InventorySlot destination,
                                   numc3ds_u32 count);
    /* Destroy sprites and text caches before their screen */
    void *(*create_sprite)(void *screen, const char *resource, int resource_type, int x, int y, int width, int height,
                           int source_x, int source_y, int source_width, int source_height);
    void (*draw_sprite)(void *sprite);
    void (*destroy_sprite)(void *sprite);
    void *(*create_text)(void *screen, const char *text);
    void (*set_text)(void *screen, void *text, const char *value);
    void (*draw_text)(void *screen, void *text, int x, int y, const float color[4]);
    void (*destroy_text)(void *text);
    /* cursor movement from anchor. next is the spatial choice and may be null, returning anchor keeps the
       cursor in place */
    struct UiButtonView *(*inventory_navigate)(void *screen, struct UiButtonView *anchor, int direction,
                                               struct UiButtonView *next);
    /* native nine-patches, source pixels and borders use the resource's image dimensions, Destroy each layer before
       its screen is destroyed */
    void *(*create_nine_patch)(void *screen, const char *resource, int resource_type, NuMC3DS_UiRect source,
                               int border_x, int border_y, int width, int height);
    void (*draw_nine_patch)(void *layer, NuMC3DS_UiRect bounds);
    void (*destroy_nine_patch)(void *layer);
    /* draw a borrowed button's native background with an explicit visual state */
    void (*draw_button_background)(void *button, NuMC3DS_UiRect bounds, int pressed);
} NuMC3DS_UiFrameworkV1;

#endif
