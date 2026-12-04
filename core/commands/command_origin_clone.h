#ifndef NUMC3DS_COMMAND_ORIGIN_CLONE_H
#define NUMC3DS_COMMAND_ORIGIN_CLONE_H

#include <memory>

struct NativeCommandOriginDeleter {
    void operator()(void *origin) const;
};
using NativeOwnedCommandOrigin = std::unique_ptr<void, NativeCommandOriginDeleter>;

NativeOwnedCommandOrigin native_command_origin_clone(void *origin);
NativeOwnedCommandOrigin native_command_origin_for_entity(void *entity);
struct NativeGstdString;
NativeOwnedCommandOrigin native_automation_player_origin(void *player, const NativeGstdString &request_id);
int command_origin_clone_install();

#endif
