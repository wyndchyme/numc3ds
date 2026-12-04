#include "../../../diagnostics/timing.h"
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_atlas_build.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

struct PackAtlasBuild {
    PackAtlasDescription description;
    PackAtlasLayout layout;
    PackTexture levels[8];
    PackTexture source;
    PackTextureWriter *writer;
    PackAtlasLoadFn load;
    void *context;
    char uv_path[WT_FS_MAX_PATH];
    u32 next_level;
    u32 next_tile;
    int failed;
    int complete;
    u32 load_ms, render_ms, write_ms;
};

static int prepare_levels(PackAtlasBuild *build) {
    for (u32 level = 0; level < build->description.mip_count; level++) {
        PackTexture *atlas = &build->levels[level];
        u32 source_level = level + build->layout.mip_skip;
        atlas->width = build->layout.width >> source_level;
        atlas->height = build->layout.height >> source_level;
        atlas->pixels = static_cast<u8 *>(s->host.heap_alloc(atlas->width * atlas->height * 4u));
        if (!atlas->pixels) {
            return 0;
        }
        zero(atlas->pixels, atlas->width * atlas->height * 4u);
    }
    return 1;
}

static void release_images(PackAtlasBuild *build) {
    pack_texture_release(&build->source);
    for (u32 level = 0; level < 8; level++) {
        pack_texture_release(&build->levels[level]);
    }
}

PackAtlasBuild *pack_atlas_build_begin(const char *texture_path, const char *uv_path,
                                       const PackAtlasDescription *description, PackAtlasLoadFn load, void *context) {
    if (!texture_path || !uv_path || !description || !load || !description->sets || !description->set_count ||
        !description->coordinates || !description->coordinate_count || !description->mip_count ||
        description->mip_count > 8) {
        return nullptr;
    }
    PackAtlasBuild *build;
    build = static_cast<PackAtlasBuild *>(s->host.heap_alloc(sizeof(*build)));
    if (!build) {
        return nullptr;
    }
    zero(build, sizeof(*build));
    build->description = *description;
    build->load = load;
    build->context = context;
    if (!wt_fs_copy_text(build->uv_path, sizeof(build->uv_path), uv_path) ||
        !pack_atlas_layout(description->tiles, description->tile_count, description->padding,
                           description->minimum_tile_dimension, &build->layout)) {
        goto failure;
    }
    if (build->layout.mip_skip && build->description.mip_count > 4) {
        u32 reduced_count = build->description.mip_count >> build->layout.mip_skip;
        build->description.mip_count = reduced_count < 4 ? 4 : reduced_count;
    }
    build->writer =
        pack_texture_writer_begin(texture_path, build->layout.width >> build->layout.mip_skip,
                                  build->layout.height >> build->layout.mip_skip, build->description.mip_count);
    if (!build->writer || !prepare_levels(build)) {
        goto failure;
    }
    return build;
failure:
    pack_atlas_build_close(build);
    return nullptr;
}

struct AtlasRenderJob {
    PackAtlasBuild *build;
    u32 level;
};
static int render_level(void *context) {
    AtlasRenderJob *job = static_cast<AtlasRenderJob *>(context);
    PackAtlasBuild *build = job->build;
    for (u32 level = job->level; level < build->description.mip_count; level += 2) {
        if (!pack_atlas_render_tile(&build->levels[level], &build->source, &build->description.tiles[build->next_tile],
                                    &build->layout.placements[build->next_tile], build->layout.padding,
                                    level + build->layout.mip_skip)) {
            return -1;
        }
    }
    return 1;
}

int pack_atlas_build_step(PackAtlasBuild *build) {
    if (!build || build->failed) {
        return -1;
    }
    if (build->complete) {
        return 1;
    }
    if (build->next_tile < build->description.tile_count) {
        const PackAtlasTile *tile = &build->description.tiles[build->next_tile];
        u32 started = diagnostic_clock_milliseconds();
        if (!build->source.pixels && !build->load(build->context, tile->source_index, &build->source)) {
            goto failure;
        }
        build->load_ms += diagnostic_clock_milliseconds() - started;
        started = diagnostic_clock_milliseconds();
        AtlasRenderJob jobs[2] = {{build, 0}, {build, 1}};
        int pair = jobs[1].level < build->description.mip_count;
        /* Mips have independent destination images and share an immutable
           decoded source, both jobs finish before the source is released */
        if (pack_work_pair(render_level, &jobs[0], pair ? &jobs[1] : nullptr) < 0) {
            goto failure;
        }
        build->render_ms += diagnostic_clock_milliseconds() - started;
        pack_texture_release(&build->source);
        build->next_tile++;
        return 0;
    }
    if (build->next_level < build->description.mip_count) {
        PackTexture *atlas = &build->levels[build->next_level];
        u32 started = diagnostic_clock_milliseconds();
        if (!pack_texture_writer_level(build->writer, atlas)) {
            goto failure;
        }
        build->write_ms += diagnostic_clock_milliseconds() - started;
        pack_texture_release(atlas);
        build->next_level++;
        return 0;
    }
    if (!pack_atlas_write_uvs(build->uv_path, &build->layout, build->description.sets, build->description.set_count,
                              build->description.coordinates, build->description.coordinate_count) ||
        !pack_texture_writer_finish(build->writer)) {
        goto failure;
    }
    build->complete = 1;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_pack_atlas_build_atlas_build_timing(build->description.tile_count, build->load_ms,
                                                                         build->render_ms, build->write_ms));
    return 1;
failure:
    build->failed = 1;
    release_images(build);
    pack_texture_writer_close(build->writer);
    build->writer = nullptr;
    return -1;
}

void pack_atlas_build_close(PackAtlasBuild *build) {
    if (build) {
        release_images(build);
        pack_texture_writer_close(build->writer);
        pack_atlas_layout_release(&build->layout);
        s->host.heap_free(build);
    }
}

u32 pack_atlas_build_mip_count(const PackAtlasBuild *build) {
    return build ? build->description.mip_count : 0;
}
