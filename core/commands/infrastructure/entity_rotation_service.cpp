#include "../entity_rotation.h"
#include "../command_math.h"
#include "../../internal.h"

int command_entity_get_rotation(const void *entity, float rotation[2]) {
    if (!entity || !rotation) {
        return 0;
    }
    rotation[0] = *reinterpret_cast<const float *>(static_cast<const unsigned char *>(entity) + SEAM_Entity_xRotOffset);
    rotation[1] = *reinterpret_cast<const float *>(static_cast<const unsigned char *>(entity) + SEAM_Entity_yRotOffset);
    return 1;
}

int command_entity_resolve_rotation(void *entity, const float requested[2], const int relative[2],
                                    const int provided[2], float resolved[2]) {
    if (!entity || !requested || !relative || !provided || !resolved) {
        return 0;
    }
    if (!command_entity_get_rotation(entity, resolved)) {
        return 0;
    }
    float x_rot = resolved[0];
    float y_rot = resolved[1];
    if (provided[0]) {
        resolved[0] = relative[0] ? x_rot + requested[0] : requested[0];
    } else {
        resolved[0] = x_rot;
    }
    if (provided[1]) {
        resolved[1] = relative[1] ? y_rot + requested[1] : requested[1];
    } else {
        resolved[1] = y_rot;
    }
    resolved[0] = command_rotation_clamp_pitch(resolved[0]);
    resolved[1] = command_rotation_wrap_yaw(resolved[1]);
    return 1;
}
