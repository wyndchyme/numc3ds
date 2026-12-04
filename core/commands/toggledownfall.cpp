#include "../internal.h"
#include "native_command_context.h"
#include "weather_command_service.h"

int cmd_toggledownfall(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *source = native_command_context_block_source();
    if (!source) {
        return fail_command_localized("commands.generic.dimension.notFound");
    }
    int rain_level = command_weather_toggle_downfall(level, source);
    native_command_context_output_int("rainLevel", rain_level);
    return 1;
}
