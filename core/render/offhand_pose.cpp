#include "offhand_pose.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../item/item_instance_view.h"

namespace {
using MatrixScaleFn = void (*)(float *, float, float, float);
using MatrixTranslateFn = void (*)(float *, const float *);

constexpr float MainHandItemScale = 0.4f;
constexpr float SpriteCenter = 0.5f;
constinit NuMC3DS_Hook third_person_pose_hook{};

void prepare_third_person_pose(void *renderer, void *model, void *player, const ItemInstanceView *item) {
    const bool holding = item && item->valid && item->item &&
                         !reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_isNull)(item);
    reinterpret_cast<void (*)(void *, void *, void *, const void *)>(third_person_pose_hook.trampoline)(
        renderer, model, player, holding ? item : nullptr);
}

[[gnu::used, gnu::noinline]] void scale_offhand_pose(float *matrix, const HeldItemRenderCallView *call,
                                                    float x, float y, float z) asm("numc3ds_scale_offhand_pose");
void scale_offhand_pose(float *matrix, const HeldItemRenderCallView *call, float x, float y, float z) {
    const auto scale = reinterpret_cast<MatrixScaleFn>(SEAM_Matrix_scale);
    if (call->sprite) {
        scale(matrix, x, y, z);
        return;
    }

    // the offhand rotation puts sprite height on Z and depth on Y
    // keep the block's front face at the sprite plane
    const float offset[] = {SpriteCenter, -0.5f * MainHandItemScale * call->scale, SpriteCenter};
    reinterpret_cast<MatrixTranslateFn>(SEAM_Matrix_translate)(matrix, offset);
    scale(matrix, MainHandItemScale, MainHandItemScale, MainHandItemScale);
}

// the first scale call keeps the mesh record in r4 and the scale in s0-s2
[[gnu::naked]] void on_scale_offhand_pose() {
    __asm__ volatile("mov r1, r4\nb numc3ds_scale_offhand_pose\n");
}
}  // namespace

int offhand_pose_install() {
    int result = hook_manager_patch_call(SEAM_ItemInHandRenderer_offhandPoseScaleCall, 0xEB098844u,
                                         reinterpret_cast<u32>(on_scale_offhand_pose));
    return result ? result
                  : hook_install_layer_pair(&third_person_pose_hook, SEAM_PlayerRenderer_prepareOffhandPose,
                                            prepare_third_person_pose, 0xE92D4070u, 0xE1A06003u);
}
