#include "pack_repository_order.h"
#include "pack_view.h"
#include "../hook_manager.h"
#include "../seams.h"
#include <algorithm>

namespace {
constexpr int native_insertion_sort_limit = 16;
constinit NuMC3DS_Hook resource_order_hook{};
constinit NuMC3DS_Hook behavior_order_hook{};

void partition_packs(void **begin, void **end, unsigned) {
    if (begin == end || end - begin <= native_insertion_sort_limit) {
        return;
    }
    // Partition the two source priorities without moving ownership out of the repository
    std::partition(begin, end, [](const void *pack) { return static_cast<const PackView *>(pack)->source == 1; });
}
}  // namespace

int pack_repository_order_install() {
    int result = hook_install_pair(&resource_order_hook, SEAM_ResourcePackRepository_sortResources, partition_packs,
                                   0xE92D4FFFu, 0xE24DD04Cu);
    if (!result) {
        result = hook_install_pair(&behavior_order_hook, SEAM_ResourcePackRepository_sortBehaviors, partition_packs,
                                   0xE92D4FFFu, 0xE24DD04Cu);
    }
    return result;
}
