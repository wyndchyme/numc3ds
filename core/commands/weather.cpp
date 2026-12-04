#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_random.h"
#include "weather_command_service.h"

int cmd_weather(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int raining;
    int thunder;
    if (!context) {
        return fail_syntax();
    }
    CommandRandom random;
    command_random_construct(&random);
    int duration = 6000 + static_cast<int>(command_random_local_next_u32(&random) % 600u) * 20;
    native_bag_get_int(context->input_bag, "duration", &duration);
    if (duration < 1) {
        return fail_number_too_small(duration, 1);
    }
    if (duration > 1000000) {
        return fail_number_too_big(duration, 1000000);
    }
    const char *type_ = native_bag_get_string(context->input_bag, "type");
    if (!type_) {
        return fail_syntax();
    }
    if (str_case_eq(type_, "clear")) {
        raining = 0;
        thunder = 0;
    } else if (str_case_eq(type_, "rain")) {
        raining = 1;
        thunder = 0;
    } else if (str_case_eq(type_, "thunder")) {
        raining = 1;
        thunder = 1;
    } else {
        return fail_syntax();
    }
    command_weather_apply(level, native_command_context_block_source(), raining, thunder, duration);
    command_weather_broadcast(level, raining, thunder);
    native_command_context_output_string("format", thunder   ? "commands.weather.thunder"
                                                   : raining ? "commands.weather.rain"
                                                             : "commands.weather.clear");
    return 1;
}
