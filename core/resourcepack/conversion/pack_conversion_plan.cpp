#include "pack_conversion_plan.h"
#include "pack_image.h"
#include "pack_texture.h"

int pack_conversion_output_size(const char *path, u32 *bytes) {
    u32 width, height;
    if (!bytes || !pack_image_file_dimensions(path, &width, &height) || !pack_texture_fit_dimensions(&width, &height)) {
        return 0;
    }
    *bytes = 32 + pack_texture_storage_dimension(width) * pack_texture_storage_dimension(height) * 4;
    return 1;
}
