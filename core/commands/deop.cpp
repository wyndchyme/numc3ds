#include "../internal.h"
#include "entity_message_service.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "entity_classification.h"
#include "command_csv.h"
#include "../entity/entity_display_name.h"

namespace {

struct PlayerResults {
    NativeOwnedString successful;
    NativeOwnedString failed;
    unsigned count{};
};

int revoke_operator(void *user, void *player) {
    if (!command_entity_is_player(player)) {
        return 1;
    }
    auto &results = *static_cast<PlayerResults *>(user);
    results.count++;
    NativeOwnedString name;
    entity_display_name(name.out(), player);
    if (reinterpret_cast<GetPermissionsLevel>(SEAM_Player_getPermissionsLevel)(player) != 2) {
        command_append_csv(*results.failed.get(), *name.get());
    } else {
        reinterpret_cast<SetPermissionsLevel>(SEAM_Player_setPermissionsLevel)(player, 0);
        command_entity_display_localizable(player, "commands.deop.message", nullptr, 0);
        command_append_csv(*results.successful.get(), *name.get());
    }
    return 1;
}

}  // namespace

int cmd_deop(void *, void *, void *, const char *) {
    const auto *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    PlayerResults results;
    native_bag_visit_targets(context->origin, context->input_bag, "player", revoke_operator, &results);
    if (!results.count) {
        return fail_command_localized("commands.generic.noTargetMatch");
    }
    native_command_context_output_string("playersSuccess", results.successful.c_str());
    native_command_context_output_string("playersFailed", results.failed.c_str());
    return 1;
}
