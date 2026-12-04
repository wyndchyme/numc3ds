#include "opt/particle/particle_view.h"
#include "game_views.h"
#include "particle_fast.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../util/math_util.h"

enum {
    BLOCK_SOURCE_HEIGHT = 0x18,
    BLOCK_SOURCE_CACHED_CHUNK = 0x34,
    CHUNK_NATIVE_SECTIONS = 0x5C,
    PARTICLE_COLLISION_FLAG = 0xAD,
};

using ParticleMoveFn = void (*)(void *particle, float *motion);

constinit static NuMC3DS_Hook particle_move_hook{};

static inline u32 block_index(int x, int y, int z) {
    return ((static_cast<u32>(x) & 15u) << 8) | ((static_cast<u32>(z) & 15u) << 4) | (static_cast<u32>(y) & 15u);
}

void particle_move_fast(void *particle, float *motion) {
    if (!particle || !motion) {
        return;
    }

    if (static_cast<ParticleView *>(particle)->stopped != 0) {
        float *box = static_cast<ParticleView *>(particle)->bounds;
        float dx = motion[0];
        float dy = motion[1];
        float dz = motion[2];
        box[0] += dx;
        box[3] += dx;
        box[1] += dy;
        box[4] += dy;
        box[2] += dz;
        box[5] += dz;
        float *pos = static_cast<ParticleView *>(particle)->position;
        pos[0] = (box[3] - box[0]) * 0.5f + box[0];
        pos[1] = (box[4] - box[1]) * 0.5f + box[1];
        pos[2] = (box[5] - box[2]) * 0.5f + box[2];
        return;
    }

    const float *box = static_cast<ParticleView *>(particle)->bounds;
    float dx = motion[0];
    float dy = motion[1];
    float dz = motion[2];

    float min_x = box[0] + (dx < 0.0f ? dx : 0.0f);
    float max_x = box[3] + (dx > 0.0f ? dx : 0.0f);
    float min_y = box[1] + (dy < 0.0f ? dy : 0.0f);
    float max_y = box[4] + (dy > 0.0f ? dy : 0.0f);
    float min_z = box[2] + (dz < 0.0f ? dz : 0.0f);
    float max_z = box[5] + (dz > 0.0f ? dz : 0.0f);

    int bx0 = fast_floor(min_x);
    int bx1 = fast_floor(max_x);
    int by0 = fast_floor(min_y);
    int by1 = fast_floor(max_y);
    int bz0 = fast_floor(min_z);
    int bz1 = fast_floor(max_z);

    const u8 *region = static_cast<const u8 *>(static_cast<ParticleView *>(particle)->region);
    {
        if (!region) {
            goto fallback;
        }

        short height_limit = *reinterpret_cast<const short *>(region + BLOCK_SOURCE_HEIGHT);
        if (by0 < 0 || by1 >= height_limit) {
            goto fallback;
        }

        if ((bx1 - bx0) > 1 || (by1 - by0) > 1 || (bz1 - bz0) > 1) {
            goto fallback;
        }

        int cx0 = bx0 >> 4;
        int cx1 = bx1 >> 4;
        int cz0 = bz0 >> 4;
        int cz1 = bz1 >> 4;
        int sy0 = by0 >> 4;
        int sy1 = by1 >> 4;

        if (cx0 == cx1 && cz0 == cz1 && sy0 == sy1) {
            const u8 *chunk = *reinterpret_cast<const u8 *const *>(region + BLOCK_SOURCE_CACHED_CHUNK);
            if (chunk && reinterpret_cast<const LevelChunkView *>(chunk)->position[0] == cx0 &&
                reinterpret_cast<const LevelChunkView *>(chunk)->position[1] == cz0) {
                u32 section_count = reinterpret_cast<const LevelChunkView *>(chunk)->native_section_count;
                if (static_cast<u32>(sy0) < section_count) {
                    const u8 *subchunk = *reinterpret_cast<const u8 *const *>(chunk + CHUNK_NATIVE_SECTIONS +
                                                                              static_cast<u32>(sy0) * 4u);
                    if (!subchunk) {
                        goto apply_air_move;
                    }

                    if (bx0 == bx1 && by0 == by1 && bz0 == bz1) {
                        if (subchunk[block_index(bx0, by0, bz0)] == 0) {
                            goto apply_air_move;
                        }
                        goto fallback;
                    }

                    for (int x = bx0; x <= bx1; x++) {
                        for (int z = bz0; z <= bz1; z++) {
                            for (int y = by0; y <= by1; y++) {
                                if (subchunk[block_index(x, y, z)] != 0) {
                                    goto fallback;
                                }
                            }
                        }
                    }
                    goto apply_air_move;
                }
            }
        }
    }
fallback:
    reinterpret_cast<ParticleMoveFn>(particle_move_hook.trampoline)(particle, motion);
    return;

apply_air_move: {
    float *mut_box = static_cast<ParticleView *>(particle)->bounds;
    mut_box[0] += dx;
    mut_box[3] += dx;
    mut_box[1] += dy;
    mut_box[4] += dy;
    mut_box[2] += dz;
    mut_box[5] += dz;
    float *pos = static_cast<ParticleView *>(particle)->position;
    pos[0] = (mut_box[3] - mut_box[0]) * 0.5f + mut_box[0];
    pos[1] = (mut_box[4] - mut_box[1]) * 0.5f + mut_box[1];
    pos[2] = (mut_box[5] - mut_box[2]) * 0.5f + mut_box[2];
    *static_cast<u8 *>(static_cast<u8 *>(particle) + PARTICLE_COLLISION_FLAG) = 0;
}
}

static int particle_move_fast_install_hook() {
    particle_move_hook.target = SEAM_Particle_move;
    particle_move_hook.replacement = reinterpret_cast<u32>(particle_move_fast);
    particle_move_hook.expected[0] = 0xE92D41F0u;
    particle_move_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&particle_move_hook);
}

constinit static NuMC3DS_Hook particle_offsets_hook{};

static inline float poly_acos(float x) {
    return (1.57079637f - (x * 0.87266463f + (x * x * x) * 0.69813168f));
}

void particle_generate_vertex_offsets_fast(const void *particle, float *p_r1c, float *p_r1d, float *p_r1e, float *p_r1f,
                                           float *p_r20) {
    const float *cam =
        *reinterpret_cast<const float *const *>(SEAM_Particle_generateVertexOffsets_cameraPositionLiteral);
    if (!cam || !particle) {
        return;
    }

    const float *pos = static_cast<const ParticleView *>(particle)->position;
    float dx = cam[0] - pos[0];
    float dy = cam[1] - pos[1];
    float dz = cam[2] - pos[2];

    float f4 = dx;
    float f2 = dz;
    float abs_dx = (f4 < 0.0f) ? -f4 : f4;
    if (abs_dx <= 0.0f) {
        f4 = 0.00009999999747378752f;
    }

    float abs_dz = (f2 < 0.0f) ? -f2 : f2;
    if (abs_dz <= 0.0f) {
        f2 = 0.00009999999747378752f;
    }

    float xz_sq = f4 * f4 + f2 * f2;
    if (xz_sq <= 0.0f) {
        return;
    }

    float inv_xz = 1.0f / fast_sqrt(xz_sq);
    f2 *= inv_xz;
    f4 *= inv_xz;

    float in_s10 = (f4 > 0.0f) ? 1.0f : -1.0f;
    float f6 = -f2;

    float total_sq = dx * dx + dy * dy + dz * dz;
    if (total_sq <= 0.0f) {
        return;
    }

    float inv_3d = 1.0f / fast_sqrt(total_sq);
    float sign_y = (dy * inv_3d <= 0.0f) ? -1.0f : 1.0f;

    float f5 = (f4 * dx + f2 * dz) * inv_3d;

    float p0 = poly_acos(f5) * sign_y;
    float p1 = poly_acos(f6) * in_s10;

    const float rad_to_idx =
        **reinterpret_cast<const float *const *>(SEAM_Particle_generateVertexOffsets_radiansToIndexLiteral);
    const float *sin_table =
        *reinterpret_cast<const float *const *>(SEAM_Particle_generateVertexOffsets_sineTableLiteral);
    const float quarter = 16384.0f;

    int idx_cos_p = static_cast<int>(quarter + p1 * rad_to_idx) & 0xFFFF;
    int idx_sin_p = static_cast<int>(p1 * rad_to_idx) & 0xFFFF;
    int idx_sin_y = static_cast<int>(p0 * rad_to_idx) & 0xFFFF;
    int idx_cos_y = static_cast<int>(quarter + p0 * rad_to_idx) & 0xFFFF;

    float cos_p = sin_table[idx_cos_p];
    float sin_p = sin_table[idx_sin_p];
    float sin_y = sin_table[idx_sin_y];
    float cos_y = sin_table[idx_cos_y];

    *p_r1c = cos_p;
    *p_r1d = sin_p;
    *p_r1e = -(sin_p * sin_y);
    *p_r1f = sin_y * cos_p;
    *p_r20 = cos_y;
}

static int particle_offsets_fast_install_hook() {
    particle_offsets_hook.target = SEAM_Particle_generateVertexOffsets;
    particle_offsets_hook.replacement = reinterpret_cast<u32>(particle_generate_vertex_offsets_fast);
    particle_offsets_hook.expected[0] = 0xE92D41F0u;
    particle_offsets_hook.expected[1] = 0xE24DD018u;
    return s->host.install_hook(&particle_offsets_hook);
}

int particle_fast_install_hooks() {
    int result = particle_move_fast_install_hook();
    if (result) {
        return result;
    }
    result = particle_offsets_fast_install_hook();
    if (result) {
        return result;
    }
    return 0;
}
