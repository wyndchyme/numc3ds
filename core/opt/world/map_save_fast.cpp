#include "map_save_fast.h"
#include "../../hook_manager.h"
#include "../../native_string.h"
#include "../../rt.h"
#include "../../seams.h"

/* The game writes every loaded map each time it saves, 128 KB apiece, and a new world already has 32 of them, mostly
   blank. Remember what storage already holds for each map and only write the ones that differ. */
namespace {
enum { MAX_MAPS = 256 };

struct Fingerprint {
    u32 words[2];

    bool operator==(const Fingerprint &other) const {
        return words[0] == other.words[0] && words[1] == other.words[1];
    }
};

struct StoredMap {
    const void *storage;
    Fingerprint key;
    Fingerprint value;
};

using StoreValue = void (*)(void *, const NativeGstdString *, const NativeGstdString *);
using LoadValue = void (*)(NativeGstdString *, void *, const NativeGstdString *);

constinit StoredMap maps[MAX_MAPS]{};
constinit u32 map_count{};
constinit u32 next_replaced{};
constinit NuMC3DS_Hook level_destructor_hook{};

inline u32 rotate(u32 value, unsigned bits) {
    return value << bits | value >> (32u - bits);
}

Fingerprint fingerprint(const char *bytes, u32 length) {
    u32 first = length;
    u32 second = ~length;
    for (u32 offset = 0; offset < length; offset += 4) {
        u32 word = 0;
        cp(&word, bytes + offset, length - offset < 4 ? length - offset : 4);
        first = rotate(first ^ rotate(word * 0xCC9E2D51u, 15) * 0x1B873593u, 13) * 5u + 0xE6546B64u;
        second = rotate(second ^ rotate(word * 0x85EBCA77u, 17) * 0xC2B2AE3Du, 11) * 9u + 0x27D4EB2Fu;
    }
    first ^= first >> 16;
    second ^= second >> 15;
    return {{first * 0x85EBCA6Bu, second * 0xC2B2AE35u}};
}

bool view(const NativeGstdString *text, Fingerprint *result) {
    const char *bytes;
    u32 length;
    if (!native_string_view(text, &bytes, &length) || !length) {
        return false;
    }
    *result = fingerprint(bytes, length);
    return true;
}

StoredMap *find(const void *storage, const Fingerprint &key) {
    for (u32 i = 0; i < map_count; i++) {
        if (maps[i].storage == storage && maps[i].key == key) {
            return &maps[i];
        }
    }
    return nullptr;
}

void remember(const void *storage, const Fingerprint &key, const Fingerprint &value) {
    StoredMap *map = find(storage, key);
    if (!map) {
        map = &maps[map_count < MAX_MAPS ? map_count++ : next_replaced++ % MAX_MAPS];
    }
    *map = {storage, key, value};
}

void store_map(void *storage, const NativeGstdString *name, const NativeGstdString *value, StoreValue store) {
    Fingerprint key;
    Fingerprint contents;
    if (!view(name, &key) || !view(value, &contents)) {
        store(storage, name, value);
        return;
    }
    const StoredMap *known = find(storage, key);
    if (known && known->value == contents) {
        return;
    }
    store(storage, name, value);
    remember(storage, key, contents);
}

void load_map(NativeGstdString *result, void *storage, const NativeGstdString *name, LoadValue load) {
    load(result, storage, name);
    Fingerprint key;
    Fingerprint contents;
    if (view(name, &key) && view(result, &contents)) {
        remember(storage, key, contents);
    }
}

/* the next world may get its storage at the same address */
void *destroy_level(void *level) {
    void *result = reinterpret_cast<void *(*)(void *)>(level_destructor_hook.trampoline)(level);
    map_count = 0;
    next_replaced = 0;
    return result;
}
}  // namespace

int map_save_fast_install() {
    int result = hook_install_layer_pair(&level_destructor_hook, SEAM_Level_destructor, destroy_level, 0xE92D4FF0u,
                                         0xE1A05000u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_Level_loadMapValueCall, 0xE12FFF33u, reinterpret_cast<u32>(load_map));
    return result ? result
                  : hook_manager_patch_call(SEAM_Level_storeMapValueCall, 0xE12FFF33u,
                                            reinterpret_cast<u32>(store_map));
}
