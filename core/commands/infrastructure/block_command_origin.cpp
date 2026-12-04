#include "../../seams.h"
#include "block_command_origin.h"
#include "../../internal.h"

enum {
    BLOCK_ORIGIN_CLONE_NAME_SLOT = 5,
    BLOCK_ORIGIN_VTBL_EMPTY_NAME_SLOT = 3,
    BLOCK_ORIGIN_VTBL_COMMAND_BLOCK = 21,
};

constinit static NuMC3DS_Hook constructor_hook{};
constinit static u32 origin_vtable[24]{};

static void localized_name(u32 *out, const char *key) {
    u32 source = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&source, key, &scratch);
    reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(out, &source, nullptr);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source);
}

static void get_name(u32 *out, void *origin) {
    void *base =
        reinterpret_cast<void *(*)(void *)>((*static_cast<u32 **>(origin))[BLOCK_ORIGIN_VTBL_COMMAND_BLOCK])(origin);
    if (!base) {
        localized_name(out, "commandBlock.genericName");
        return;
    }
    const u32 *name = reinterpret_cast<const u32 *(*)(void *)>(SEAM_BaseCommandBlock_getName)(base);
    if (name && *name && *reinterpret_cast<const char *>(*name)) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(out, name);
        return;
    }
    localized_name(out, "commandBlock.shortName");
}

static void *construct(void *self, void *source, const int *position) {
    void *result =
        reinterpret_cast<void *(*)(void *, void *, const int *)>(constructor_hook.trampoline)(self, source, position);
    if (result) {
        *static_cast<u32 **>(result) = origin_vtable + 2;
    }
    return result;
}

int block_command_origin_install() {
    const u32 *stock = reinterpret_cast<const u32 *>(SEAM_BlockCommandOrigin_vtable);
    if (stock[BLOCK_ORIGIN_VTBL_EMPTY_NAME_SLOT] != 0 ||
        stock[BLOCK_ORIGIN_VTBL_COMMAND_BLOCK] != SEAM_BlockCommandOrigin_getWorldPosition) {
        return -90;
    }
    cp(origin_vtable, stock - 2, sizeof(origin_vtable));
    origin_vtable[BLOCK_ORIGIN_CLONE_NAME_SLOT] = reinterpret_cast<u32>(get_name);
    constructor_hook.target = SEAM_Vec3Option_ctorFirst;
    constructor_hook.replacement = reinterpret_cast<u32>(construct);
    constructor_hook.expected[0] = 0xE92D4070u;
    constructor_hook.expected[1] = 0xE1A04002u;
    return s->host.install_hook(&constructor_hook);
}
