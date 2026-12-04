#include <cstdint>
#include "sd_logger.h"
#include "../core/state.h"
#include "entity_spawn_trace.h"
#include "network_debug.h"

enum {
    ADD_ENTITY_PACKET_TYPE = 0x3C,
    ADD_ENTITY_PACKET_RUNTIME_ID_LOW = 0x30,
    ADD_ENTITY_PACKET_RUNTIME_ID_HIGH = 0x34,
    ADD_ENTITY_PACKET_POSITION_X = 0x40,
    ADD_ENTITY_PACKET_POSITION_Y = 0x44,
    ADD_ENTITY_PACKET_POSITION_Z = 0x48,
    DISPLAY_ITEM_ID = 0xC,
};

using EntityTypeFn = u32 (*)(void *);
using SynchedFlagsFn = u64 (*)(void *, int);
using SynchedItemFn = void *(*)(void *, int);

struct EntityLinkView {
    u8 type;
    u8 reserved01[7];
    u32 parent_id[2];
    u32 rider_id[2];
    u8 immediate;
    u8 reserved19[7];
};

struct EntityLinksView {
    const EntityLinkView *begin;
    const EntityLinkView *end;
    const EntityLinkView *capacity;
};

struct AddEntityLinksView {
    u8 reserved00[8];
    EntityLinksView links;
};

struct LegacyHandlerLinksView {
    u8 reserved00[0x54];
    EntityLinksView links;
};

static_assert(sizeof(EntityLinkView) == 32, "EntityLink layout");
static_assert(offsetof(EntityLinkView, parent_id) == 8, "EntityLink parent ID");
static_assert(offsetof(EntityLinkView, rider_id) == 16, "EntityLink rider ID");
static_assert(offsetof(AddEntityLinksView, links) == 8, "AddEntityPacket links");
static_assert(offsetof(LegacyHandlerLinksView, links) == 0x54, "LegacyClientNetworkHandler pending links");

static u32 link_count(const EntityLinksView *links) {
    u32 begin = reinterpret_cast<u32>(links->begin);
    u32 end = reinterpret_cast<u32>(links->end);
    u32 capacity = reinterpret_cast<u32>(links->capacity);
    if (begin > end || end > capacity || (end - begin) % sizeof(EntityLinkView)) {
        return UINT32_MAX;
    }
    return (end - begin) / sizeof(EntityLinkView);
}

static void trace_links(const void *packet, const void *handler) {
    const EntityLinksView *packet_links = &static_cast<const AddEntityLinksView *>(packet)->links;
    const EntityLinksView *pending_links = &static_cast<const LegacyHandlerLinksView *>(handler)->links;
    if (net_log_open(NET_LOG_INFO, "entity", "links")) {
        u32 packet_count = link_count(packet_links);
        net_log_dec("packet_count", packet_count);
        net_log_dec("pending_count", link_count(pending_links));
        if (packet_count != 0 && packet_count != UINT32_MAX) {
            const EntityLinkView *first = packet_links->begin;
            net_log_dec("first_type", first->type);
            net_log_hex("parent_lo", first->parent_id[0]);
            net_log_hex("parent_hi", first->parent_id[1]);
            net_log_hex("rider_lo", first->rider_id[0]);
            net_log_hex("rider_hi", first->rider_id[1]);
        }
        net_log_close();
    }
}

void entity_spawn_trace(void *entity, const void *packet, const void *handler) asm("entity_spawn_trace");
void entity_spawn_trace(void *entity, const void *packet, const void *handler) {
    if (!sd_logger_enabled()) {
        return;
    }

    if (!entity || !packet || !net_log_enabled(NET_LOG_INFO)) {
        return;
    }

    void **vtable = *static_cast<void ***>(entity);
    u32 entity_type = reinterpret_cast<EntityTypeFn>(vtable[0x1d4 / sizeof(void *)])(entity);
    void *synched_data = static_cast<u8 *>(entity) + SEAM_Entity_synchedDataOffset;
    u64 flags = reinterpret_cast<SynchedFlagsFn>(SEAM_SynchedEntityData_getDouble)(synched_data, 0);

    if (net_log_open(NET_LOG_INFO, "entity", "spawn")) {
        net_log_hex("wire_type",
                    *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + ADD_ENTITY_PACKET_TYPE));
        net_log_hex("created_type", entity_type);
        net_log_hex("runtime_lo",
                    *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + ADD_ENTITY_PACKET_RUNTIME_ID_LOW));
        net_log_hex("runtime_hi", *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) +
                                                                 ADD_ENTITY_PACKET_RUNTIME_ID_HIGH));
        net_log_hex("flags_lo", static_cast<u32>(flags));
        net_log_hex("flags_hi", static_cast<u32>(flags >> 32));
        net_log_close();
    }
    trace_links(packet, handler);

    if ((entity_type & 0x080000u) != 0) {
        /* keep cart details in a separate line within the logger's 256-byte limit
           coordinates retain their exact wire float bits for later decoding */
        if (net_log_open(NET_LOG_INFO, "entity", "cart_display")) {
            net_log_hex("runtime_lo", *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) +
                                                                     ADD_ENTITY_PACKET_RUNTIME_ID_LOW));
            net_log_hex("runtime_hi", *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) +
                                                                     ADD_ENTITY_PACKET_RUNTIME_ID_HIGH));
            net_log_hex("x_bits",
                        *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + ADD_ENTITY_PACKET_POSITION_X));
            net_log_hex("y_bits",
                        *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + ADD_ENTITY_PACKET_POSITION_Y));
            net_log_hex("z_bits",
                        *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + ADD_ENTITY_PACKET_POSITION_Z));

            void *display = reinterpret_cast<SynchedItemFn>(SEAM_SynchedEntityData_find)(synched_data, 16);
            /* native metadata type 2 stores its packed block/data integer at +0x0c */
            if (display && *(static_cast<u8 *>(display) + 4) == 2) {
                net_log_hex("display", *reinterpret_cast<u32 *>(static_cast<u8 *>(display) + DISPLAY_ITEM_ID));
            }
            void *custom_display = reinterpret_cast<SynchedItemFn>(SEAM_SynchedEntityData_find)(synched_data, 18);
            /* native metadata type 0 stores its byte payload at +0x09 */
            if (custom_display && *(static_cast<u8 *>(custom_display) + 4) == 0) {
                net_log_dec("custom_display", *(static_cast<u8 *>(custom_display) + 9));
            }
            net_log_close();
        }
    }
}

constinit static NuMC3DS_Hook spawn_trace_hook{};
[[gnu::naked]] static void trace_spawned_entity() {
    /* metadata has been applied, preserve the caller's registers before the
       native Entity::reload call at the continuation */
    __asm__ volatile(
        "push {r0-r3,r12,lr}\n"
        "mov r0,r7\n"
        "mov r1,r5\n"
        "mov r2,r8\n"
        "bl entity_spawn_trace\n"
        "pop {r0-r3,r12,lr}\n"
        "mov r0,r7\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_ClientNetworkHandler_addEntity_spawnResume) "\n");
}

int entity_spawn_trace_install() {
    spawn_trace_hook.target = SEAM_ClientNetworkHandler_addEntity_spawnHook;
    spawn_trace_hook.expected[0] = 0xE1A00007u;
    spawn_trace_hook.expected[1] = 0xE320F000u;
    spawn_trace_hook.replacement = reinterpret_cast<u32>(trace_spawned_entity);
    return s->host.install_hook(&spawn_trace_hook);
}
