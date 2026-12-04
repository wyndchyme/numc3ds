#ifndef NUMC3DS_CHUNK_POPULATION_ORDER_H
#define NUMC3DS_CHUNK_POPULATION_ORDER_H

inline constexpr unsigned chunk_population_phase_count = 4;

/* MCPE decorates even/even, odd/even, odd/odd, then even/odd neighboring chunks */
constexpr unsigned chunk_population_order_phase(int x, int z) {
    unsigned column = static_cast<unsigned>(x) & 1u;
    unsigned row = static_cast<unsigned>(z) & 1u;
    return (row << 1) | (column ^ row);
}

constexpr int chunk_population_order_required_state(int x, int z, int dx, int dz) {
    return chunk_population_order_phase(x + dx, z + dz) < chunk_population_order_phase(x, z) ? 4 : 2;
}

bool chunk_population_order_ready(void *source, const void *chunk);
void chunk_population_order_resume_neighbors(void *source, const void *chunk);

#endif
