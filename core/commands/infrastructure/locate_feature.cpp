#include "../locate_feature.h"
#include "../../internal.h"

using FeatureIdFn = unsigned char (*)(void *);
using FindNearestFeatureFn = int (*)(void *, unsigned char, void *, const int *, int *);

int locate_feature_find(void *source, void *level, const int origin[3], const char *feature, int destination[3]) {
    u32 feature_string = 0;
    if (!source || !level || !origin || !destination || !feature || !*feature) {
        return 0;
    }
    void *dimension = reinterpret_cast<void *(*)(void *)>(SEAM_BlockSource_getDimension)(source);
    if (!dimension) {
        return 0;
    }
    void *chunk_source = *reinterpret_cast<void **>(static_cast<u8 *>(dimension) + SEAM_Dimension_chunkSourceOffset);
    if (!chunk_source) {
        return 0;
    }
    make_str(&feature_string, feature);
    unsigned char feature_id = reinterpret_cast<FeatureIdFn>(SEAM_ChunkSource_getFeatureId)(&feature_string);
    drop_str(&feature_string);
    if (feature_id == 0xffu) {
        return 0;
    }
    zero(destination, sizeof(int) * 3);
    return (reinterpret_cast<FindNearestFeatureFn>(SEAM_ChunkSource_findNearestFeature))(
               chunk_source, feature_id, source, origin, destination) != 0;
}
