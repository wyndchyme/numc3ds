#include "pack_block_export.h"
#include "pack_json.h"
#include "pack_binary_json.h"
#include "../../util/native_json.h"

static int disable_rotation(void *context, const char *, void *block) {
    return !native_json_is_object(block) || pack_json_copy_member(block, "isotropic", context);
}

int pack_block_export(const char *source, int binary, const PackExportStream *stream, u32 *size) {
    /* MCPE 1.1.5 enables isotropy for these blocks in vanilla/blocks.json */
    static const char *const isotropic[] = {"grass",
                                            "dirt",
                                            "lava",
                                            "sand",
                                            "leaves",
                                            "sponge",
                                            "sandstone",
                                            "tnt",
                                            "obsidian",
                                            "snow_layer",
                                            "snow",
                                            "clay",
                                            "netherrack",
                                            "magma",
                                            "glowstone",
                                            "mycelium",
                                            "sandstone_stairs",
                                            "stained_hardened_clay",
                                            "leaves2",
                                            "hardened_clay",
                                            "red_sandstone",
                                            "red_sandstone_stairs",
                                            "grass_path",
                                            "podzol"};
    NativeJsonValue blocks = {}, disabled = {};
    int ok = !source || !*source ? pack_json_parse(reinterpret_cast<const u8 *>("{}"), 2, &blocks)
                                 : (binary ? pack_binary_json_read(source, &blocks) : pack_json_read(source, &blocks));
    native_json_value_construct_bool(&disabled, 0);
    ok = ok && native_json_is_object(&blocks) && pack_json_visit(&blocks, disable_rotation, &disabled);
    for (u32 index = 0; ok && index < sizeof(isotropic) / sizeof(*isotropic); index++) {
        void *block = native_json_value_insert_cstring(&blocks, isotropic[index]);
        ok = (native_json_is_object(block) || native_json_value_is_null(block)) &&
             pack_json_copy_member(block, "isotropic", &disabled);
    }
    ok = ok && pack_json_export(&blocks, stream, size);
    pack_json_release(&disabled);
    pack_json_release(&blocks);
    return ok;
}
