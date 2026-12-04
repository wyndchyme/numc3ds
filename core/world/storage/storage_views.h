#ifndef NUMC3DS_STORAGE_VIEWS_H
#define NUMC3DS_STORAGE_VIEWS_H

#include "rt.h"
#include "native_string.h"

struct FixedSlotDatabaseView {
    u8 reserved00[0x4];
    void *index;
    u8 reserved08[0xC];
    u8 mutex[12];
    u8 reserved20[0x2C];
    u8 record_buffers[0x54];
    u8 *cached_buffer;
    u8 reserveda4[0x4];
    u32 cached_written;
    u32 cached_capacity;
    u8 reservedb0[0x4];
    void *storage;
};

static_assert(offsetof(FixedSlotDatabaseView, index) == 0x4, "FixedSlotDatabaseView.index");
static_assert(offsetof(FixedSlotDatabaseView, mutex) == 0x14, "FixedSlotDatabaseView.mutex");
static_assert(offsetof(FixedSlotDatabaseView, record_buffers) == 0x4C, "FixedSlotDatabaseView.record_buffers");
static_assert(offsetof(FixedSlotDatabaseView, cached_buffer) == 0xA0, "FixedSlotDatabaseView.cached_buffer");
static_assert(offsetof(FixedSlotDatabaseView, cached_written) == 0xA8, "FixedSlotDatabaseView.cached_written");
static_assert(offsetof(FixedSlotDatabaseView, cached_capacity) == 0xAC, "FixedSlotDatabaseView.cached_capacity");
static_assert(offsetof(FixedSlotDatabaseView, storage) == 0xB4, "FixedSlotDatabaseView.storage");

struct LevelStorageView {
    u8 reserved00[0x4];
    /* StoragePaths_getWorldsDirectory reads the worlds directory from this object */
    void *paths;
    u8 reserved08[0x4];
    void *database;
    u8 reserved10[0x4];
    u8 corrupt;
    u8 reserved15[0xB];
    u32 directory;
};

static_assert(offsetof(LevelStorageView, paths) == 0x4, "LevelStorageView.paths");
static_assert(offsetof(LevelStorageView, database) == 0xC, "LevelStorageView.database");
static_assert(offsetof(LevelStorageView, corrupt) == 0x14, "LevelStorageView.corrupt");
static_assert(offsetof(LevelStorageView, directory) == 0x20, "LevelStorageView.directory");

struct ChunkSourceView {
    u32 vtable;
    u8 reserved04[0x4];
    void *level;
    u8 reserved0c[0x4];
    void *parent;
    u8 reserved14[0x34];
    void *storage;
};

static_assert(offsetof(ChunkSourceView, vtable) == 0x0, "ChunkSourceView.vtable");
static_assert(offsetof(ChunkSourceView, level) == 0x8, "ChunkSourceView.level");
static_assert(offsetof(ChunkSourceView, parent) == 0x10, "ChunkSourceView.parent");
static_assert(offsetof(ChunkSourceView, storage) == 0x48, "ChunkSourceView.storage");

struct FixedSlotRecordView {
    u8 version;
    u8 reserved01[0x3];
    s32 coordinates[3];
    u32 sizes[6];
    NativeGstdString raw[6];
    NativeGstdString compressed[6];
};

static_assert(offsetof(FixedSlotRecordView, version) == 0x0, "FixedSlotRecordView.version");
static_assert(offsetof(FixedSlotRecordView, coordinates) == 0x4, "FixedSlotRecordView.coordinates");
static_assert(offsetof(FixedSlotRecordView, sizes) == 0x10, "FixedSlotRecordView.sizes");
static_assert(offsetof(FixedSlotRecordView, raw) == 0x28, "FixedSlotRecordView.raw");
static_assert(offsetof(FixedSlotRecordView, compressed) == 0x40, "FixedSlotRecordView.compressed");

#endif
