#include "music_streams.h"

#include "music_path.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../../diagnostics/music_startup_trace.h"

enum {
    BACKEND_MUSIC_RECORDS_BEGIN = 0x18,
    BACKEND_MUSIC_RECORDS_END = 0x1c,
    BACKEND_ALTERNATE_RECORDS_BEGIN = 0xc,
    BACKEND_ALTERNATE_RECORDS_END = 0x10,
    SOUND_NODE_RIGHT = 0xc,
    BACKEND_SOUND_MAP_SENTINEL = 0x70,
    BACKEND_ACTIVE_CHANNEL = 0x5c,
    SOUND_NODE_VALUE = 0x14,
    SOUND_NODE_KEY = 0x10,
};

enum {
    BACKEND_MUSIC_LOCK = 0x7C,
    SOUND_NODE_NAME = 0x10,
    BACKEND_ACTIVE_SOUND_HASH = 0x84,
    BACKEND_SOUND_MAP = 0x60,
    SOUND_RECORD_VOLUME = 0xC,
};

using LoadSoundFn = int(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, int, int, float, int);

constinit static NuMC3DS_Hook selection_hook{};
constinit static void *fade_backend{};
constinit static void *fade_channel{};
constinit static u32 fade_hash{};
constinit static u8 update_count{};

static void *pointer_at(void *object, unsigned offset) {
    return *reinterpret_cast<void **>(static_cast<u8 *>(object) + offset);
}

static void lock_sounds(void *backend) {
    u32 expected;
    do {
        expected = 0;
    } while (!reinterpret_cast<int (*)(void *, u32 *, u32)>(SEAM_AtomicState_tryChangeState)(
        static_cast<u8 *>(backend) + BACKEND_MUSIC_LOCK, &expected, 1));
}

static void unlock_sounds(void *backend) {
    reinterpret_cast<void (*)(void *, u32)>(SEAM_AtomicStore)(static_cast<u8 *>(backend) + BACKEND_MUSIC_LOCK, 0);
}

static int channel_active(void *channel) {
    int playing = 0;
    if (!channel) {
        return 0;
    }
    /* a failed status query doesn't prove the sound stopped, so keep it */
    return (reinterpret_cast<int (*)(void *, int *)>(SEAM_FMOD_Channel_IsPlaying))(channel, &playing) != 0 || playing;
}

static int sound_referenced(void *backend, void *sound) {
    void *child = nullptr;
    /* registered loops keep their parent sound alive even while inaudible */
    u8 *record;
    for (record = static_cast<u8 *>(pointer_at(backend, BACKEND_MUSIC_RECORDS_BEGIN));
         record != pointer_at(backend, BACKEND_MUSIC_RECORDS_END); record += 0x40) {
        if (pointer_at(record, 8) == sound) {
            return 1;
        }
    }
    if (reinterpret_cast<int (*)(void *, int, void **)>(SEAM_FMOD_Sound_GetSubSound)(sound, 0, &child) != 0) {
        return 1;
    }
    for (record = static_cast<u8 *>(pointer_at(backend, BACKEND_ALTERNATE_RECORDS_BEGIN));
         record != pointer_at(backend, BACKEND_ALTERNATE_RECORDS_END); record += 12) {
        if (pointer_at(record, 8) == child) {
            return 1;
        }
    }
    return 0;
}

static void *next_node(void *node, void *sentinel) {
    void *next = pointer_at(node, SOUND_NODE_RIGHT);
    if (next) {
        while (pointer_at(next, 8)) {
            next = pointer_at(next, 8);
        }
        return next;
    }
    next = pointer_at(node, 4);
    while (next != sentinel && node == pointer_at(next, SOUND_NODE_RIGHT)) {
        node = next;
        next = pointer_at(next, 4);
    }
    return next;
}

static void collect_music(void *backend) {
    lock_sounds(backend);
    void *sentinel = pointer_at(backend, BACKEND_SOUND_MAP_SENTINEL);
    /* keys are sorted, so jump to the music range instead of scanning every loaded sound effect */
    void *node = sentinel;
    for (void *branch = pointer_at(sentinel, 4); branch;) {
        if (music_path_compare(static_cast<u8 *>(branch) + SOUND_NODE_NAME) >= 0) {
            node = branch;
            branch = pointer_at(branch, 8);
        } else {
            branch = pointer_at(branch, SOUND_NODE_RIGHT);
        }
    }
    int current_active = node != sentinel && music_path_compare(static_cast<u8 *>(node) + SOUND_NODE_NAME) == 0 &&
                         channel_active(pointer_at(backend, BACKEND_ACTIVE_CHANNEL));
    while (node != sentinel && music_path_compare(static_cast<u8 *>(node) + SOUND_NODE_NAME) == 0) {
        void *next = next_node(node, sentinel);
        void *sound = pointer_at(node, SOUND_NODE_VALUE);
        u32 hash = reinterpret_cast<u32 (*)(const char *)>(SEAM_StringUtils_hashCode)(
            static_cast<const char *>(pointer_at(node, SOUND_NODE_KEY)));
        if (sound &&
            !(current_active &&
              hash == *reinterpret_cast<u32 *>(static_cast<u8 *>(backend) + BACKEND_ACTIVE_SOUND_HASH)) &&
            !(backend == fade_backend && fade_channel && hash == fade_hash) && !sound_referenced(backend, sound) &&
            reinterpret_cast<int (*)(void *)>(SEAM_FMOD_Sound_Release)(sound) == 0) {
            /* native erase destroys the key and recycles the map node */
            reinterpret_cast<void (*)(void **, void *, void **)>(SEAM_SoundNameMap_erase)(
                &next, static_cast<u8 *>(backend) + BACKEND_SOUND_MAP, &node);
        }
        node = next;
    }
    unlock_sounds(backend);
}

static void *select_sound(void *definitions, u32 event) {
    u8 *record =
        static_cast<u8 *>(reinterpret_cast<void *(*)(void *, u32)>(selection_hook.trampoline)(definitions, event));
    void *backend = static_cast<u8 *>(definitions) - 0xE0;
    if (!record || music_path_compare(record + 4) != 0) {
        return record;
    }
    const char *path = static_cast<const char *>(pointer_at(record, 4));
    music_startup_trace("collect-begin", path, 0);
    collect_music(backend);
    music_startup_trace("collect-end", path, 0);
    lock_sounds(backend);
    void *node;
    reinterpret_cast<void (*)(void **, void *, void *)>(SEAM_SoundNameMap_find)(
        &node, static_cast<u8 *>(backend) + BACKEND_SOUND_MAP, record + 4);
    int loaded = node != pointer_at(backend, BACKEND_SOUND_MAP_SENTINEL) && pointer_at(node, SOUND_NODE_VALUE);
    unlock_sounds(backend);
    if (!loaded) {
        music_startup_trace("load-begin", path, 0);
        loaded = reinterpret_cast<LoadSoundFn>(SEAM_SoundSystemFMOD_load)(
            backend, record + 4, record[0x10], record[0x12], *reinterpret_cast<float *>(record + SOUND_RECORD_VOLUME),
            record[0x11]);
        music_startup_trace("load-end", path, loaded ? 0 : -1);
    }
    if (!loaded) {
        return nullptr;
    }
    return record;
}

void music_streams_crossfade(void *backend, void *channel, unsigned name_hash) {
    fade_backend = backend;
    fade_channel = channel;
    fade_hash = name_hash;
}

void music_streams_update(void *backend) {
    /* cleanup runs after native channel retirement, once per 64 updates */
    if ((++update_count & 63) == 0) {
        collect_music(backend);
    }
}

int music_streams_install() {
    int result =
        hook_install_pair(&selection_hook, SEAM_SoundDefinitions_selectRecord, select_sound, 0xE92D40F0u, 0xE1A05000u);
    music_startup_trace("hooks-ready", "", result);
    return result;
}
