#ifndef NUMC3DS_UPDATE_MANIFEST_H
#define NUMC3DS_UPDATE_MANIFEST_H

#include <3ds/types.h>

constexpr u32 UpdateManifestLimit = 96 * 1024;
constexpr u32 UpdateEntryLimit = 384;
constexpr u32 UpdateNotesLimit = 4096;
constexpr char UpdateCodePatchPath[] = "code.ips";
constexpr char UpdateNativeModulePath[] = "romfs/numc3ds/native.bin";

struct UpdateEntry {
    const char *path;
    const char *tag;
    const char *hash_text;
    u8 hash[32];
    u32 size;
    bool remove;
    bool changed;
    bool backed_up;
    bool installed;
};

struct UpdateManifest {
    u32 base_build;
    u32 build;
    u32 count;
    char notes[UpdateNotesLimit + 1];
    UpdateEntry entries[UpdateEntryLimit];
};

bool update_manifest_parse(UpdateManifest &manifest, u8 *bytes, u32 length);

#endif
