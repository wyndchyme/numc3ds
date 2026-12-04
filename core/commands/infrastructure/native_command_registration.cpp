#include "../native_command_registration.h"
#include "../native_command_loader.h"
#include "../native_callbacks.h"
#include "../wsserver.h"
#include "../client_automation_commands.h"
#include "../help.h"
#include "../../internal.h"
#include <iterator>

struct NativeRegistration {
    const char *name;
    NativeCommandInvokerFn steps[3];
    u8 type;
    u8 client_steps;
    const char *overload;
    u8 version;

    constexpr NativeRegistration(const char *command, NativeCommandInvokerFn first,
                                 NativeCommandInvokerFn second = nullptr, NativeCommandInvokerFn third = nullptr,
                                 u8 command_type = 3, u8 client_step_mask = 0, const char *overload_name = nullptr,
                                 u8 command_version = 0)
        : name(command),
          steps{first, second, third},
          type(command_type),
          client_steps(command_type == 2 ? 1 : client_step_mask),
          overload(overload_name),
          version(command_version) {
    }
};
using VectorAllocateFn = void *(*)(u32, u32);

#define NATIVE_COMMAND_INVOKER(name)                                                               \
    static u32 invoke_##name(void *storage, void *origin, void *input_bag, void *output_bag) {     \
        return native_callback_invoke_handler(storage, origin, input_bag, output_bag, cmd_##name); \
    }
NATIVE_COMMAND_INVOKER(time)
NATIVE_COMMAND_INVOKER(gamemode)
NATIVE_COMMAND_INVOKER(tp)
NATIVE_COMMAND_INVOKER(kill)
NATIVE_COMMAND_INVOKER(difficulty)
NATIVE_COMMAND_INVOKER(setworldspawn)
NATIVE_COMMAND_INVOKER(say)
NATIVE_COMMAND_INVOKER(me)
NATIVE_COMMAND_INVOKER(list)
NATIVE_COMMAND_INVOKER(give)
NATIVE_COMMAND_INVOKER(clear)
NATIVE_COMMAND_INVOKER(effect)
NATIVE_COMMAND_INVOKER(enchant)
NATIVE_COMMAND_INVOKER(xp)
NATIVE_COMMAND_INVOKER(gamerule)
NATIVE_COMMAND_INVOKER(daylock)
NATIVE_COMMAND_INVOKER(tell)
NATIVE_COMMAND_INVOKER(title)
NATIVE_COMMAND_INVOKER(playsound)
NATIVE_COMMAND_INVOKER(testfor)
NATIVE_COMMAND_INVOKER(summon)
NATIVE_COMMAND_INVOKER(spawnpoint)
NATIVE_COMMAND_INVOKER(op)
NATIVE_COMMAND_INVOKER(deop)
NATIVE_COMMAND_INVOKER(weather)
NATIVE_COMMAND_INVOKER(toggledownfall)
NATIVE_COMMAND_INVOKER(setblock)
NATIVE_COMMAND_INVOKER(fill)
NATIVE_COMMAND_INVOKER(clone)
NATIVE_COMMAND_INVOKER(testforblock)
NATIVE_COMMAND_INVOKER(testforblocks)
NATIVE_COMMAND_INVOKER(spreadplayers)
NATIVE_COMMAND_INVOKER(execute)
NATIVE_COMMAND_INVOKER(locate)
NATIVE_COMMAND_INVOKER(stopsound)
NATIVE_COMMAND_INVOKER(replaceitem)
NATIVE_COMMAND_INVOKER(testall)
NATIVE_COMMAND_INVOKER(wgen)
NATIVE_COMMAND_INVOKER(listd)
NATIVE_COMMAND_INVOKER(setmaxplayers)
NATIVE_COMMAND_INVOKER(transferserver)
#undef NATIVE_COMMAND_INVOKER

static const NativeRegistration registrations[] = {
    {"help", help_by_name_v1, nullptr, nullptr, 2, 0, "byName", 1},
    {"help", help_by_name_v2, nullptr, nullptr, 2, 0, "byName", 2},
    {"help", help_by_page, nullptr, nullptr, 2, 0, "byPage"},
    {"time", invoke_time},
    {"gamemode", invoke_gamemode},
    {"tp", invoke_tp},
    {"kill", invoke_kill},
    {"difficulty", invoke_difficulty},
    {"setworldspawn", invoke_setworldspawn},
    {"say", invoke_say},
    {"me", invoke_me},
    {"list", invoke_list},
    {"give", invoke_give},
    {"clear", invoke_clear},
    {"effect", invoke_effect},
    {"enchant", invoke_enchant},
    {"xp", invoke_xp},
    {"gamerule", invoke_gamerule},
    {"daylock", invoke_daylock},
    {"tell", invoke_tell},
    {"title", invoke_title},
    {"playsound", invoke_playsound},
    {"testfor", invoke_testfor},
    {"summon", invoke_summon},
    {"spawnpoint", invoke_spawnpoint},
    {"op", invoke_op},
    {"deop", invoke_deop},
    {"weather", invoke_weather},
    {"toggledownfall", invoke_toggledownfall},
    {"setblock", invoke_setblock},
    {"fill", invoke_fill},
    {"clone", invoke_clone},
    {"testforblock", invoke_testforblock},
    {"testforblocks", invoke_testforblocks},
    {"spreadplayers", invoke_spreadplayers},
    {"execute", invoke_execute},
    {"locate", invoke_locate},
    {"stopsound", invoke_stopsound},
    {"replaceitem", invoke_replaceitem},
    {"testall", invoke_testall},
    {"wgen", invoke_wgen},
    {"listd", invoke_listd},
    {"setmaxplayers", invoke_setmaxplayers},
    {"transferserver", invoke_transferserver},
    {"wsserver", wsserver_validate, wsserver_connect, wsserver_complete, 3, 2},
    {"enableencryption", enableencryption, nullptr, nullptr, 2},
    {"closewebsocket", closewebsocket, nullptr, nullptr, 2},
    {"getlocalplayername", getlocalplayername, nullptr, nullptr, 2}};

static const NativeRegistration *find_registration(const NativeSchemaOverload &schema, unsigned version) {
    for (const auto &registration : registrations) {
        if (streq(registration.name, native_schema_text(schema.dispatch)) &&
            (!registration.overload || streq(registration.overload, native_schema_text(schema.name))) &&
            (!registration.version || registration.version == version)) {
            return &registration;
        }
    }
    return nullptr;
}

NativeCommandInvokerFn native_command_client_callback(const NativeSchemaOverload &schema, unsigned step,
                                                      unsigned version) {
    const auto *registration = find_registration(schema, version);
    return registration && step < std::size(registration->steps) && (registration->client_steps & (1 << step))
               ? registration->steps[step]
               : nullptr;
}

int native_command_registration_register(void *parser) {
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        const NativeSchemaRoot *root = &native_schema_roots[root_index];
        const NativeSchemaVersion *versions = native_schema_root_versions(root);
        const NativeSharedCommand *loaded = native_command_loader_versions(root_index);
        if (!loaded) {
            return 0;
        }
        for (unsigned version_index = 0; version_index < root->version_count; version_index++) {
            NativeCommand *command = reinterpret_cast<NativeCommand *>(loaded[version_index].object);
            const NativeSchemaOverload *schemas = native_schema_version_overloads(&versions[version_index]);
            if (!command) {
                return 0;
            }
            NativeSharedCommand *overloads;
            overloads = reinterpret_cast<NativeSharedCommand *>(command->overloads.begin);
            for (unsigned overload_index = 0; overload_index < versions[version_index].overload_count;
                 overload_index++) {
                NativeCommandOverload *overload =
                    reinterpret_cast<NativeCommandOverload *>(overloads[overload_index].object);
                const auto *registration = find_registration(schemas[overload_index], version_index + 1);
                if (!overload || !registration) {
                    return 0;
                }
                command->player_origin_policy = registration->type;
                if (overload->callbacks.begin != overload->callbacks.end) {
                    continue;
                }
                unsigned count = 0;
                for (const auto step : registration->steps) {
                    count += step != nullptr;
                }
                auto *callbacks = static_cast<NativeCommandCallback *>(reinterpret_cast<VectorAllocateFn>(
                    SEAM_gstd_allocator_allocate)(sizeof(NativeCommandCallback) * count, 0));
                if (!callbacks) {
                    return 0;
                }
                for (unsigned index = 0; index < count; index++) {
                    native_callback_init(&callbacks[index], &schemas[overload_index], registration->steps[index],
                                         parser);
                }
                overload->callbacks.begin = reinterpret_cast<u32>(callbacks);
                overload->callbacks.end = reinterpret_cast<u32>(callbacks + count);
                overload->callbacks.capacity = overload->callbacks.end;
            }
        }
    }
    return 1;
}
