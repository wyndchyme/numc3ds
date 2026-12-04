#ifndef NUMC3DS_RESOURCE_PACK_PACKET_VIEWS_H
#define NUMC3DS_RESOURCE_PACK_PACKET_VIEWS_H

#include "server_pack_packets.h"

/* native resource-pack packets, each starts with the 8-byte Packet base */
struct ResourcePacksInfoPacketView {
    u8 base[0x8];
    u8 required;
    u8 reserved09[0x3];
    ServerPackNativeVector behavior_packs;
    ServerPackNativeVector resource_packs;
};

static_assert(offsetof(ResourcePacksInfoPacketView, required) == 0x8, "ResourcePacksInfoPacketView.required");
static_assert(offsetof(ResourcePacksInfoPacketView, behavior_packs) == 0xC,
              "ResourcePacksInfoPacketView.behavior_packs");
static_assert(offsetof(ResourcePacksInfoPacketView, resource_packs) == 0x18,
              "ResourcePacksInfoPacketView.resource_packs");

struct ResourcePackStackPacketView {
    u8 base[0x8];
    ServerPackNativeVector behavior_packs;
    ServerPackNativeVector resource_packs;
    u8 required;
};

static_assert(offsetof(ResourcePackStackPacketView, behavior_packs) == 0x8,
              "ResourcePackStackPacketView.behavior_packs");
static_assert(offsetof(ResourcePackStackPacketView, resource_packs) == 0x14,
              "ResourcePackStackPacketView.resource_packs");
static_assert(offsetof(ResourcePackStackPacketView, required) == 0x20, "ResourcePackStackPacketView.required");

struct ResourcePackClientResponsePacketView {
    u8 base[0x8];
    ServerPackNativeVector pack_ids;
    u8 status;
};

static_assert(offsetof(ResourcePackClientResponsePacketView, pack_ids) == 0x8,
              "ResourcePackClientResponsePacketView.pack_ids");
static_assert(offsetof(ResourcePackClientResponsePacketView, status) == 0x14,
              "ResourcePackClientResponsePacketView.status");

struct ResourcePackChunkRequestPacketView {
    u8 base[0x8];
    NativeGstdString pack_id;
    u32 chunk_index;
};

static_assert(offsetof(ResourcePackChunkRequestPacketView, pack_id) == 0x8,
              "ResourcePackChunkRequestPacketView.pack_id");
static_assert(offsetof(ResourcePackChunkRequestPacketView, chunk_index) == 0xC,
              "ResourcePackChunkRequestPacketView.chunk_index");

struct ResourcePackDataInfoPacketView {
    u8 base[0x8];
    NativeGstdString pack_id;
    u32 chunk_size;
    u32 chunk_count;
    u8 reserved14[0x4];
    u64 file_size;
    NativeGstdString hash;
};

static_assert(offsetof(ResourcePackDataInfoPacketView, pack_id) == 0x8, "ResourcePackDataInfoPacketView.pack_id");
static_assert(offsetof(ResourcePackDataInfoPacketView, chunk_size) == 0xC, "ResourcePackDataInfoPacketView.chunk_size");
static_assert(offsetof(ResourcePackDataInfoPacketView, chunk_count) == 0x10,
              "ResourcePackDataInfoPacketView.chunk_count");
static_assert(offsetof(ResourcePackDataInfoPacketView, file_size) == 0x18, "ResourcePackDataInfoPacketView.file_size");
static_assert(offsetof(ResourcePackDataInfoPacketView, hash) == 0x20, "ResourcePackDataInfoPacketView.hash");

struct ResourcePackChunkDataPacketView {
    u8 base[0x8];
    NativeGstdString pack_id;
    u32 chunk_index;
    u64 offset;
    ServerPackNativeVector data;
};

static_assert(offsetof(ResourcePackChunkDataPacketView, pack_id) == 0x8, "ResourcePackChunkDataPacketView.pack_id");
static_assert(offsetof(ResourcePackChunkDataPacketView, chunk_index) == 0xC,
              "ResourcePackChunkDataPacketView.chunk_index");
static_assert(offsetof(ResourcePackChunkDataPacketView, offset) == 0x10, "ResourcePackChunkDataPacketView.offset");
static_assert(offsetof(ResourcePackChunkDataPacketView, data) == 0x18, "ResourcePackChunkDataPacketView.data");

/* native FileInfo */
struct UploadFileInfo {
    NativeGstdString path;
    u32 padding;
    u64 size;
    NativeGstdString checksum;
};

static_assert(sizeof(UploadFileInfo) == 24, "Native FileInfo layout");

/* FileUploadManager state values written by the host upload path */
enum { FILE_UPLOAD_STARTED = 1, FILE_UPLOAD_FAILED = 5 };

struct FileUploadManagerView {
    u8 reserved00[0x10];
    UploadFileInfo file;
    u8 reserved28[0x28];
    u8 state;
    u8 reserved51[0x3];
    u32 chunk_size;
    u8 reserved58[0x8];
    void *uploader;
};

static_assert(offsetof(FileUploadManagerView, file) == 0x10, "FileUploadManagerView.file");
static_assert(offsetof(FileUploadManagerView, state) == 0x50, "FileUploadManagerView.state");
static_assert(offsetof(FileUploadManagerView, chunk_size) == 0x54, "FileUploadManagerView.chunk_size");
static_assert(offsetof(FileUploadManagerView, uploader) == 0x60, "FileUploadManagerView.uploader");

/* ServerFileChunkUploader. checksum identifies the file whose chunks it sends */
struct ServerFileChunkUploaderView {
    u8 reserved00[0xC];
    void *sender;
    void *recipient;
    u8 reserved14[0x4];
    NativeGstdString pack_id;
    NativeGstdString checksum;
};

static_assert(offsetof(ServerFileChunkUploaderView, sender) == 0xC, "ServerFileChunkUploaderView.sender");
static_assert(offsetof(ServerFileChunkUploaderView, recipient) == 0x10, "ServerFileChunkUploaderView.recipient");
static_assert(offsetof(ServerFileChunkUploaderView, pack_id) == 0x18, "ServerFileChunkUploaderView.pack_id");
static_assert(offsetof(ServerFileChunkUploaderView, checksum) == 0x1C, "ServerFileChunkUploaderView.checksum");

#endif
