#ifndef NUMC3DS_FEATURE_WRITE_FAST_H
#define NUMC3DS_FEATURE_WRITE_FAST_H

struct FeatureWriteCounts {
    unsigned fast, final_chunk, other_native, native_ticks;
};

int feature_write_fast_install_hooks();
/* returns and clears the feature write counts since the previous sample, counted while SD logging is on */
void feature_write_fast_sample(FeatureWriteCounts *counts);

#endif
