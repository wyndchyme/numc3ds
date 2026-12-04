#include "sd_logger.h"
#include "minecart_placement_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"

enum {
    MINECART_ITEM_TYPE = 0xAC,
};

constinit static NuMC3DS_Hook placement_hook{};
using UseOnFn = int (*)(void *, void *, void *, const int *, u8, float, float, float);

static int use_on(void *item, void *stack, void *player, const int *position, u8 face, float hit_x, float hit_y,
                  float hit_z) {
    if (!sd_logger_enabled()) {
        return (reinterpret_cast<UseOnFn>(placement_hook.trampoline))(item, stack, player, position, face, hit_x, hit_y,
                                                                      hit_z);
    }
    unsigned type = *(static_cast<const u8 *>(item) + MINECART_ITEM_TYPE);
    if (net_log_enabled(NET_LOG_INFO)) {
        u32 definition[3] = {};
        if (type == 0 || type == 6) {
            reinterpret_cast<void (*)(void *, u32)>(SEAM_EntityDefinition_InitById)(definition,
                                                                                    type == 6 ? 0x80064 : 0x80054);
        }
        if (net_log_open(NET_LOG_INFO, "minecart", "place_begin")) {
            net_log_dec("subtype", type);
            net_log_dec("item_id", reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_getId)(stack));
            net_log_hex("definition_key", definition[1]);
            net_log_signed("x", position[0]);
            net_log_signed("y", position[1]);
            net_log_signed("z", position[2]);
            net_log_close();
        }
    }
    int result =
        reinterpret_cast<UseOnFn>(placement_hook.trampoline)(item, stack, player, position, face, hit_x, hit_y, hit_z);
    if (net_log_open(NET_LOG_INFO, "minecart", "place_result")) {
        net_log_dec("subtype", type);
        net_log_dec("accepted", result);
        net_log_close();
    }
    return result;
}

void minecart_placement_trace_factory_failure(const u32 *definition) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "entity", "factory_failed")) {
        net_log_hex("namespace_key", definition ? definition[0] : 0);
        net_log_hex("type_key", definition ? definition[1] : 0);
        net_log_hex("variant_key", definition ? definition[2] : 0);
        net_log_close();
    }
}

int minecart_placement_trace_install() {
    return hook_install_pair(&placement_hook, SEAM_MinecartItem_useOn, use_on, 0xE92D47F0u, 0xE24DD058u);
}
