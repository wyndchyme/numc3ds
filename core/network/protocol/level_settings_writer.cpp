#include "world/storage/level_settings_view.h"
#include "../../../diagnostics/network/protocol_trace.h"
#include "../../seams.h"
#include "level_settings_writer.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/network_debug.h"

constinit static NuMC3DS_Hook write_hook{};

static void write_int(void *stream, int value) {
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeVarInt)(stream, static_cast<u32>(value));
}

static void write_byte(void *stream, u8 value) {
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeByte)(stream, value);
}

static void write_float(void *stream, float value) {
    u32 bits;
    cp(&bits, &value, sizeof(bits));
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeFloat)(stream, bits);
}

static void on_write(void *stream, const LevelSettingsView *settings) {
    void *rules = nullptr;
    /* serialize<LevelSettings>::write in Android 1.1.5 (0x0134DB9C) */
    write_int(stream, settings->seed);
    write_int(stream, settings->dimension);
    write_int(stream, settings->generator);
    write_int(stream, settings->game_type);
    write_int(stream, settings->difficulty);
    write_int(stream, settings->spawn[0]);
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(
        stream, static_cast<u32>(settings->spawn[1]));
    write_int(stream, settings->spawn[2]);
    write_byte(stream, settings->achievements_disabled);
    write_int(stream, settings->time);
    write_byte(stream, settings->education_world);
    write_float(stream, settings->rain);
    write_float(stream, settings->lightning);
    write_byte(stream, settings->commands_enabled);
    write_byte(stream, settings->texture_packs_required);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_GameRules_packRulesForNetwork)(&rules, settings->game_rules);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_GameRulesChangedPacket_write)(rules, stream);
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(rules))[NATIVE_VTBL_DELETE])(rules);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_level_settings_writer_world_settings_written());
}

int level_settings_writer_install() {
    return hook_install_pair(&write_hook, SEAM_LevelSettings_write, on_write, 0xE92D41F0u, 0xE1A04000u) ? -123 : 0;
}
