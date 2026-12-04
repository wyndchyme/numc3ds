#ifndef NUMC3DS_MUSIC_PATH_H
#define NUMC3DS_MUSIC_PATH_H

static inline int music_path_compare(const void *name) {
    const unsigned char *text = *static_cast<const unsigned char *const *>(name);
    const unsigned char *prefix = reinterpret_cast<const unsigned char *>("music/");
    if (!text) {
        return -1;
    }
    while (*prefix) {
        int difference = *text++ - *prefix++;
        if (difference) {
            return difference;
        }
    }
    return 0;
}

#endif
