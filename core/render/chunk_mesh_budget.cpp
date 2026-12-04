#include "chunk_mesh_budget.h"
#include "render_chunk_access.h"
#include "../hook_manager.h"

struct TessellatorBudgetView {
    u8 reserved00[0xF8];
    u32 dropped_vertices;
};

struct BlockTessellatorBudgetView {
    u8 reserved00[0x2EC];
    TessellatorBudgetView *tessellator;
};

struct RenderChunkBuilderBudgetView {
    u8 reserved00[0x14];
    BlockTessellatorBudgetView *block_tessellator;
};

static_assert(offsetof(TessellatorBudgetView, dropped_vertices) == 0xF8);
static_assert(offsetof(BlockTessellatorBudgetView, tessellator) == 0x2EC);
static_assert(offsetof(RenderChunkBuilderBudgetView, block_tessellator) == 0x14);

constinit static NuMC3DS_Hook rebuild_hook{};

static void rebuild(void *chunk, void *context, void *parameters) {
    auto *builder = static_cast<RenderChunkBuilderBudgetView *>(static_cast<RenderChunkView *>(chunk)->builder);
    if (builder && builder->block_tessellator && builder->block_tessellator->tessellator) {
        // empty sections skip Tessellator::begin, which normally clears the previous job's failure count
        builder->block_tessellator->tessellator->dropped_vertices = 0;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(rebuild_hook.trampoline)(chunk, context, parameters);
}

int chunk_mesh_budget_install() {
    return hook_install_layer_pair(&rebuild_hook, SEAM_RenderChunk_rebuild, rebuild, 0xE92D4070u, 0xE1A04000u);
}
