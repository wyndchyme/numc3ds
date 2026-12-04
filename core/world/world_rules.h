#ifndef NUMC3DS_WORLD_RULES_H
#define NUMC3DS_WORLD_RULES_H

enum { WORLD_SIZE_LARGE = 2, WORLD_SIZE_INFINITE = 4 };
enum { GENERATOR_LEGACY = 0, GENERATOR_NORMAL = 1, GENERATOR_FLAT = 2 };

inline constexpr unsigned LEGACY_BUILD_HEIGHT = 128;
inline constexpr unsigned EXTENDED_BUILD_HEIGHT = 256;
inline constexpr unsigned SUBCHUNK_HEIGHT = 16;
inline constexpr unsigned EXTENDED_SUBCHUNK_COUNT = EXTENDED_BUILD_HEIGHT / SUBCHUNK_HEIGHT;

constexpr bool world_is_infinite(unsigned size, int generator) {
    return size == WORLD_SIZE_INFINITE && generator != GENERATOR_LEGACY;
}

constexpr int world_infinite_generator(int generator) {
    return generator == GENERATOR_LEGACY ? GENERATOR_NORMAL : generator;
}

constexpr unsigned world_remote_size(int generator) {
    return generator == GENERATOR_LEGACY ? WORLD_SIZE_LARGE : WORLD_SIZE_INFINITE;
}

#endif
