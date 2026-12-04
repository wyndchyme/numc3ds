#include "world/world_views.h"
#include "game_views.h"
#include "minecart_command_block.h"
#include "../ui/screens/command_block/command_block_screen.h"
#include "../world/command_block/command_block_model.h"
#include "../internal.h"
#include "../seams.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "../../diagnostics/trade_trace.h"

enum {
    MINECART_COMMAND_COMPONENT = 0xDC4,
    MINECART_COMMAND_ACTIVE = 0xD4B,
    ENTITY_UNIQUE_ID_ADDRESS = 0x48,
};

constinit static NuMC3DS_Hook state_entity_get_interaction{};
constinit static NuMC3DS_Hook state_player_interact{};
constinit static NuMC3DS_Hook state_minecart_cb_tick{};

using EntityGetInteractionFn = int (*)(void *, void *, void *);
using PlayerInteractFn = int (*)(void *, void *);
using MinecartTickFn = void (*)(void *);

int is_minecart_command_block(void *entity) {
    using EntityIsTypeFn = int (*)(void *, unsigned);
    if (!entity) {
        return 0;
    }
    return (reinterpret_cast<EntityIsTypeFn>(SEAM_EntityClassTree_isInstanceOf))(entity, 0x080064u) != 0;
}

void *minecart_command_block_get_or_create_component(void *entity) {
    if (!is_minecart_command_block(entity)) {
        return nullptr;
    }

    void *comp = *reinterpret_cast<void **>(static_cast<char *>(entity) + MINECART_COMMAND_COMPONENT);
    if (!comp) {
        GameAllocWithSelector alloc = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector);
        comp = alloc(0x40, reinterpret_cast<void *>(SEAM_game_alloc_selector));
        if (!comp) {
            return nullptr;
        }
        zero(comp, 0x40);

        reinterpret_cast<void (*)(void *, void *)>(SEAM_CommandBlockComponent_init)(comp, entity);

        static_cast<CommandBlockComponentView *>(comp)->tick_delay = 0;
        static_cast<CommandBlockComponentView *>(comp)->tick_count = 1;
        static_cast<CommandBlockComponentView *>(comp)->should_tick = 1;

        *reinterpret_cast<void **>(static_cast<char *>(entity) + MINECART_COMMAND_COMPONENT) = comp;
    }
    return comp;
}

void minecart_command_block_cleanup(void *entity) {
    void *base;
    if (!is_minecart_command_block(entity)) {
        return;
    }

    void *comp = *reinterpret_cast<void **>(static_cast<char *>(entity) + MINECART_COMMAND_COMPONENT);
    if (comp) {
        base = &static_cast<CommandBlockComponentView *>(comp)->base;
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&static_cast<BaseCommandBlockView *>(base)->output);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&static_cast<BaseCommandBlockView *>(base)->command);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&static_cast<BaseCommandBlockView *>(base)->name);
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(comp);
        *reinterpret_cast<void **>(static_cast<char *>(entity) + MINECART_COMMAND_COMPONENT) = nullptr;
    }
}

static int on_entity_get_interaction(void *entity, void *player, void *interaction) {
    if (is_minecart_command_block(entity)) {
        if (command_block_can_use(player)) {
            return 1;
        }
        return 0;
    }
    const int available =
        reinterpret_cast<EntityGetInteractionFn>(state_entity_get_interaction.trampoline)(entity, player, interaction);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_trade_interaction_query(entity, player, available));
    return available;
}

static int on_player_interact(void *player, void *target) {
    if (is_minecart_command_block(target)) {
        if (command_block_can_use(player)) {
            minecart_command_block_get_or_create_component(target);
            command_block_screen_open_entity(player, target);
            return 1;
        }
        return 0;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_trade_interaction_begin(target, player));
    const int result = reinterpret_cast<PlayerInteractFn>(state_player_interact.trampoline)(player, target);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_trade_interaction_end(result));
    return result;
}

static void on_minecart_normal_tick(void *entity) {
    void *base;
    char origin[0x60];

    reinterpret_cast<MinecartTickFn>(state_minecart_cb_tick.trampoline)(entity);

    if (!is_minecart_command_block(entity)) {
        return;
    }

    if (!reinterpret_cast<int (*)(void *)>(SEAM_Entity_isAlive)(entity)) {
        return;
    }
    if (*reinterpret_cast<u8 *>(static_cast<char *>(entity) + MINECART_COMMAND_ACTIVE)) {
        return;
    }

    void *comp = minecart_command_block_get_or_create_component(entity);
    if (!comp) {
        return;
    }

    u8 should_tick;
    should_tick = static_cast<CommandBlockComponentView *>(comp)->should_tick;
    if (!should_tick) {
        return;
    }

    int *tick_delay;
    tick_delay = &static_cast<CommandBlockComponentView *>(comp)->tick_delay;
    if (*tick_delay > 0) {
        (*tick_delay)--;
        return;
    }

    void *source = static_cast<EntityView *>(entity)->region;
    if (source) {
        base = &static_cast<CommandBlockComponentView *>(comp)->base;
        zero(origin, sizeof(origin));
        reinterpret_cast<void (*)(void *, void *, const void *)>(SEAM_EntityCommandOrigin_ctor)(
            origin, source, static_cast<char *>(entity) + ENTITY_UNIQUE_ID_ADDRESS);
        reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_BaseCommandBlock_performCommandInternal)(base, source,
                                                                                                         origin);
        reinterpret_cast<void (*)(void *)>(SEAM_EntityCommandOrigin_dtor)(origin);
    }
    *tick_delay = 4;
}

int minecart_command_block_install_hooks() {
    NuMC3DS_Hook *hook = &state_entity_get_interaction;
    zero(hook, sizeof(*hook));
    hook->target = SEAM_Entity_getInteraction;
    hook->expected[0] = 0xE92D43F0u;
    hook->expected[1] = 0xE1A04000u;
    hook->replacement = reinterpret_cast<u32>(on_entity_get_interaction);
    int res = s->host.install_hook(hook);
    if (res != 0) {
        return res;
    }

    hook = &state_player_interact;
    zero(hook, sizeof(*hook));
    hook->target = SEAM_Player_interact;
    hook->expected[0] = 0xE92D4070u;
    hook->expected[1] = 0xE24DD050u;
    hook->replacement = reinterpret_cast<u32>(on_player_interact);
    res = s->host.install_hook(hook);
    if (res != 0) {
        return res;
    }

    hook = &state_minecart_cb_tick;
    zero(hook, sizeof(*hook));
    hook->target = SEAM_Minecart_normalTick;
    hook->expected[0] = 0xE92D4FF0u;
    hook->expected[1] = 0xE1A04000u;
    hook->replacement = reinterpret_cast<u32>(on_minecart_normal_tick);
    res = s->host.install_hook(hook);
    if (res != 0) {
        return res;
    }

    return 0;
}
