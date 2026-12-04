#include "command_block_event.h"
#include "native_event.h"
#include "../game_views.h"

namespace {

void add_unsigned(NativeEvent &event, const char *name, u32 value) {
    NativeOwnedString key(name);
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, const u32 *)>(
        SEAM_MinecraftEvent_addUnsignedProperty)(&event, key.get(), &value);
}

void add_signed(NativeEvent &event, const char *name, int value) {
    NativeOwnedString key(name);
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, const int *)>(
        SEAM_MinecraftEvent_addSignedProperty)(&event, key.get(), &value);
}

}  // namespace

void minecraft_eventing_command_blocks_placed(void *game, u8 block, u8 data, u32 count) {
    void *eventing = game ? static_cast<MinecraftGameView *>(game)->eventing : nullptr;
    if (!eventing) {
        return;
    }
    void *manager = *reinterpret_cast<void **>(static_cast<u8 *>(eventing) + 8);
    NativeOwnedString name("BlockPlaced"), measurement("Count");
    NativeEvent event;
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, void *, u32)>(SEAM_MinecraftEvent_construct)(
        &event, name.get(), static_cast<u8 *>(manager) + 0x28, 0);
    event.native_gameplay = 1;
    add_unsigned(event, "Type", block);
    add_unsigned(event, "AuxType", data);
    add_signed(event, "ToolItemType", -1);
    add_signed(event, "PlacementMethod", 1);
    reinterpret_cast<void (*)(NativeEvent *, const NativeGstdString *, int, const u32 *)>(
        SEAM_MinecraftEvent_addUnsignedMeasurement)(&event, measurement.get(), 0, &count);
    NativeEvent copy;
    reinterpret_cast<void (*)(NativeEvent *, const NativeEvent *)>(SEAM_MinecraftEvent_copyConstruct)(&copy, &event);
    reinterpret_cast<void (*)(void *, NativeEvent *)>(SEAM_MinecraftEvent_record)(manager, &copy);
    reinterpret_cast<void (*)(NativeEvent *)>(SEAM_MinecraftEvent_destroy)(&copy);
    reinterpret_cast<void (*)(NativeEvent *)>(SEAM_MinecraftEvent_destroy)(&event);
}
