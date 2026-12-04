#include "../native_result_formatter.h"
#include "../native_property_bag.h"
#include "../command_feedback.h"
#include "../command_format_text.h"
#include "../../internal.h"

struct NativeCommandStringResultFormatter {
    u32 vtable;
    NativeCommandOverload *overload;
    NativeVector format_strings;
};

using VectorAllocateFn = void *(*)(u32, u32);
using VectorDeallocateFn = void (*)(void *, u32, int);
using OperatorDeleteFn = void (*)(void *);
using FunctionWrapperManagerFn = void (*)(void *, void *, int);

static void *vector_allocate(u32 bytes) {
    return (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(bytes, 0);
}
static int string_init(NativeGstdString *value, const char *text) {
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(value, text ? text : "", &scratch);
    return value->handle != 0;
}
static void format_string_destroy(NativeCommandFormatString *value);

static int condition_manager(void *destination, const void *source, int operation) {
    if (operation == 2 && destination && source) {
        cp(destination, source, 8);
    }
    return 0;
}

static u32 condition_invoke(void *storage, void *bag) {
    const NativeSchemaFormatCondition *condition =
        storage ? *static_cast<const NativeSchemaFormatCondition **>(storage) : nullptr;
    int value;
    if (!condition || !bag) {
        return 0;
    }
    const char *name;
    name = native_schema_text(condition->name);
    if (condition->kind == NATIVE_SCHEMA_FORMAT_IS_TRUE) {
        return native_bag_get_bool(bag, name, &value) && value;
    }
    if (condition->kind == NATIVE_SCHEMA_FORMAT_NOT_EMPTY) {
        return native_bag_value_not_empty(bag, name, condition->parameter_type);
    }
    return 0;
}

static int load_name_vector(NativeVector *vector, const NativeSchemaFormatString *schema) {
    if (!schema->parameter_name_count) {
        return 1;
    }
    NativeGstdString *names;
    names = static_cast<NativeGstdString *>(vector_allocate(schema->parameter_name_count * sizeof(*names)));
    if (!names) {
        return 0;
    }
    zero(names, schema->parameter_name_count * sizeof(*names));
    vector->begin = reinterpret_cast<u32>(names);
    vector->end = reinterpret_cast<u32>(names);
    vector->capacity = reinterpret_cast<u32>(names + schema->parameter_name_count);
    for (unsigned index = 0; index < schema->parameter_name_count; index++) {
        vector->end = reinterpret_cast<u32>(names + index + 1);
        if (!string_init(
                &names[index],
                native_schema_text(native_schema_format_parameter_names[schema->parameter_name_start + index]))) {
            return 0;
        }
    }
    return 1;
}

static int load_condition_vector(NativeVector *vector, const NativeSchemaFormatString *schema) {
    if (!schema->condition_count) {
        return 1;
    }
    NativeCommandCallback *conditions;
    conditions = static_cast<NativeCommandCallback *>(vector_allocate(schema->condition_count * sizeof(*conditions)));
    if (!conditions) {
        return 0;
    }
    zero(conditions, schema->condition_count * sizeof(*conditions));
    vector->begin = reinterpret_cast<u32>(conditions);
    vector->end = reinterpret_cast<u32>(conditions);
    vector->capacity = reinterpret_cast<u32>(conditions + schema->condition_count);
    for (unsigned index = 0; index < schema->condition_count; index++) {
        conditions[index].storage[0] =
            reinterpret_cast<u32>(&native_schema_format_conditions[schema->condition_start + index]);
        conditions[index].manager = reinterpret_cast<u32>(condition_manager);
        conditions[index].invoker = reinterpret_cast<u32>(condition_invoke);
        vector->end = reinterpret_cast<u32>(conditions + index + 1);
    }
    return 1;
}

static int load_format_string(NativeCommandFormatString *destination, const NativeSchemaFormatString *schema) {
    zero(destination, sizeof(*destination));
    if (!string_init(&destination->format, native_schema_text(schema->format))) {
        return 0;
    }
    if (!string_init(&destination->color, native_schema_text(schema->color))) {
        goto failed;
    }
    if (!load_name_vector(&destination->parameter_names, schema)) {
        goto failed;
    }
    if (load_condition_vector(&destination->conditions, schema)) {
        return 1;
    }
failed:
    format_string_destroy(destination);
    zero(destination, sizeof(*destination));
    return 0;
}

static void format_string_destroy(NativeCommandFormatString *value) {
    NativeGstdString *name = reinterpret_cast<NativeGstdString *>(value->parameter_names.begin),
                     *name_end = reinterpret_cast<NativeGstdString *>(value->parameter_names.end);
    NativeCommandCallback *condition = reinterpret_cast<NativeCommandCallback *>(value->conditions.begin),
                          *condition_end = reinterpret_cast<NativeCommandCallback *>(value->conditions.end);
    while (name != name_end) {
        if (name->handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(name);
        }
        name++;
    }
    if (value->parameter_names.begin) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(value->parameter_names.begin),
            (value->parameter_names.capacity - value->parameter_names.begin) / sizeof(NativeGstdString), 0);
    }
    while (condition != condition_end) {
        if (condition->manager) {
            reinterpret_cast<FunctionWrapperManagerFn>(condition->manager)(condition, condition, 3);
        }
        condition++;
    }
    if (value->conditions.begin) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(value->conditions.begin),
            (value->conditions.capacity - value->conditions.begin) / sizeof(NativeCommandCallback), 0);
    }
    if (value->color.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&value->color);
    }
    if (value->format.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&value->format);
    }
}

static void formatter_destroy(NativeCommandStringResultFormatter *formatter) {
    NativeCommandFormatString *value = reinterpret_cast<NativeCommandFormatString *>(formatter->format_strings.begin),
                              *end = reinterpret_cast<NativeCommandFormatString *>(formatter->format_strings.end);
    while (value != end) {
        format_string_destroy(value++);
    }
    if (formatter->format_strings.begin) {
        reinterpret_cast<VectorDeallocateFn>(SEAM_gstd_allocator_deallocate)(
            reinterpret_cast<void *>(formatter->format_strings.begin),
            (formatter->format_strings.capacity - formatter->format_strings.begin) / sizeof(NativeCommandFormatString),
            0);
    }
}

static void formatter_destructor(NativeCommandStringResultFormatter *formatter) {
    formatter_destroy(formatter);
}
static void formatter_deleting_destructor(NativeCommandStringResultFormatter *formatter) {
    formatter_destroy(formatter);
    reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(formatter);
}

enum { FORMAT_PARAMETER_CAPACITY = 16 };

struct CommandFormatWorkspace {
    char coordinates[FORMAT_PARAMETER_CAPACITY][32];
    const char *values[FORMAT_PARAMETER_CAPACITY];
    const char *arguments[FORMAT_PARAMETER_CAPACITY];
    char pattern[COMMAND_OUTPUT_CAPACITY];
    char localized[COMMAND_OUTPUT_CAPACITY];
    char line[COMMAND_OUTPUT_CAPACITY];
    unsigned value_count;
    unsigned argument_count;
    unsigned field_capacity;
    char fields[][COMMAND_OUTPUT_CAPACITY];
};

static int localize_pattern(char *out, const char *pattern, const char *const *arguments, unsigned count) {
    NativeGstdString source = {};
    NativeGstdString result = {};
    NativeGstdString values[FORMAT_PARAMETER_CAPACITY] = {};
    NativeVector parameters;
    int success = 0;
    if (count > FORMAT_PARAMETER_CAPACITY) {
        return 0;
    }
    if (!string_init(&source, pattern)) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        if (!string_init(&values[index], arguments[index])) {
            goto cleanup;
        }
    }
    parameters.begin = reinterpret_cast<u32>(values);
    parameters.end = reinterpret_cast<u32>(values + count);
    parameters.capacity = parameters.end;
    reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(&result, &source, count ? &parameters : nullptr);
    const char *bytes;
    u32 length;
    if (native_string_view(&result, &bytes, &length) && length < COMMAND_OUTPUT_CAPACITY) {
        cp(out, bytes, length);
        out[length] = 0;
        success = 1;
    }
cleanup:
    if (result.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&result);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source);
    for (unsigned index = 0; index < count; index++) {
        if (values[index].handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&values[index]);
        }
    }
    return success;
}

static int format_should_show(const NativeCommandFormatString *format, void *bag) {
    NativeCommandCallback *condition = reinterpret_cast<NativeCommandCallback *>(format->conditions.begin);
    NativeCommandCallback *end = reinterpret_cast<NativeCommandCallback *>(format->conditions.end);
    while (condition != end) {
        if (!condition->invoker ||
            !reinterpret_cast<u32 (*)(void *, void *)>(condition->invoker)(condition->storage, bag)) {
            return 0;
        }
        condition++;
    }
    return 1;
}

static const NativeCommandParameter *find_output(const NativeCommandParameter *begin, const NativeCommandParameter *end,
                                                 const char *name) {
    while (begin != end) {
        if (streq(reinterpret_cast<const char *>(begin->name.handle), name)) {
            return begin;
        }
        begin++;
    }
    return nullptr;
}

static int append_output(CommandFormatWorkspace *work, void *bag, const NativeCommandParameter *parameter) {
    unsigned index = work->value_count;
    const char *name = reinterpret_cast<const char *>(parameter->name.handle);
    if (index >= FORMAT_PARAMETER_CAPACITY || index >= work->field_capacity) {
        return 0;
    }
    char *value = work->fields[index];
    work->values[index] = value;
    work->value_count++;
    if (parameter->type == NATIVE_PARAM_BLOCKPOS) {
        int position[3] = {};
        int relative[3];
        unsigned length = 0;
        native_bag_get_blockpos(bag, name, position, relative);
        value[0] = 0;
        for (unsigned axis = 0; axis < 3; axis++) {
            unsigned argument = work->argument_count;
            unsigned coordinate_length = 0;
            if (argument >= FORMAT_PARAMETER_CAPACITY) {
                return 0;
            }
            work->coordinates[argument][0] = 0;
            append_int(work->coordinates[argument], sizeof(work->coordinates[argument]), &coordinate_length,
                       position[axis]);
            work->arguments[argument] = work->coordinates[argument];
            work->argument_count++;
            if (axis) {
                append(value, COMMAND_OUTPUT_CAPACITY, &length, ", ");
            }
            append(value, COMMAND_OUTPUT_CAPACITY, &length, work->coordinates[argument]);
        }
        return 1;
    }
    native_bag_value_text(bag, name, value, COMMAND_OUTPUT_CAPACITY);
    if (work->argument_count >= FORMAT_PARAMETER_CAPACITY) {
        return 0;
    }
    work->arguments[work->argument_count++] = value;
    return 1;
}

static int render_format(CommandFormatWorkspace *work, const NativeCommandFormatString *format,
                         NativeCommandOverload *overload, void *bag, int localize) {
    const NativeCommandParameter *output = reinterpret_cast<const NativeCommandParameter *>(overload->output.begin);
    const NativeCommandParameter *end = reinterpret_cast<const NativeCommandParameter *>(overload->output.end);
    const NativeGstdString *selected = reinterpret_cast<const NativeGstdString *>(format->parameter_names.begin);
    const NativeGstdString *selected_end = reinterpret_cast<const NativeGstdString *>(format->parameter_names.end);
    work->value_count = 0;
    work->argument_count = 0;
    if (selected != selected_end) {
        while (selected != selected_end) {
            const NativeCommandParameter *parameter =
                find_output(output, end, reinterpret_cast<const char *>(selected->handle));
            if (!parameter || !append_output(work, bag, parameter)) {
                return 0;
            }
            selected++;
        }
    } else {
        while (output != end) {
            if (!append_output(work, bag, output++)) {
                return 0;
            }
        }
    }
    if (!command_format_fields(work->pattern, sizeof(work->pattern),
                               reinterpret_cast<const char *>(format->format.handle), work->values,
                               work->value_count)) {
        return 0;
    }
    if (!localize_pattern(work->line, work->pattern, work->arguments, work->argument_count)) {
        return 0;
    }
    const char *color = reinterpret_cast<const char *>(format->color.handle);
    if (localize && color &&
        (streq(color, "red") || (static_cast<u8>(color[0]) == 0xC2u && static_cast<u8>(color[1]) == 0xA7u))) {
        unsigned length = 0;
        work->localized[0] = 0;
        append(work->localized, sizeof(work->localized), &length,
               streq(color, "red") ? "\xC2\xA7"
                                     "c"
                                   : color);
        append(work->localized, sizeof(work->localized), &length, work->line);
        copy_text(work->line, work->localized, sizeof(work->line) - 1);
    }
    return 1;
}

static void formatter_format(NativeGstdString *out, NativeCommandStringResultFormatter *formatter, void *bag,
                             int localize) {
    NativeCommandFormatString *format = reinterpret_cast<NativeCommandFormatString *>(formatter->format_strings.begin);
    NativeCommandFormatString *end = reinterpret_cast<NativeCommandFormatString *>(formatter->format_strings.end);
    unsigned field_capacity =
        (formatter->overload->output.end - formatter->overload->output.begin) / sizeof(NativeCommandParameter);
    for (NativeCommandFormatString *entry = format; entry != end; entry++) {
        unsigned selected = (entry->parameter_names.end - entry->parameter_names.begin) / sizeof(NativeGstdString);
        if (selected > field_capacity) {
            field_capacity = selected;
        }
    }
    if (field_capacity > FORMAT_PARAMETER_CAPACITY) {
        field_capacity = FORMAT_PARAMETER_CAPACITY;
    }
    CommandFormatWorkspace *work = static_cast<CommandFormatWorkspace *>(
        s->host.heap_alloc(sizeof(*work) + field_capacity * COMMAND_OUTPUT_CAPACITY));
    char *result = static_cast<char *>(s->host.heap_alloc(COMMAND_OUTPUT_CAPACITY));
    unsigned length = 0;
    u32 scratch = 0;
    if (work && result) {
        work->field_capacity = field_capacity;
        result[0] = 0;
        while (format != end) {
            if (format_should_show(format, bag) && render_format(work, format, formatter->overload, bag, localize)) {
                if (length) {
                    append(result, COMMAND_OUTPUT_CAPACITY, &length, "\n");
                }
                append(result, COMMAND_OUTPUT_CAPACITY, &length, work->line);
            }
            format++;
        }
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(out, work && result ? result : "", &scratch);
    if (result) {
        s->host.heap_free(result);
    }
    if (work) {
        s->host.heap_free(work);
    }
}
static const u32 formatter_vtable[] = {reinterpret_cast<u32>(formatter_destructor),
                                       reinterpret_cast<u32>(formatter_deleting_destructor),
                                       reinterpret_cast<u32>(formatter_format)};

bool native_command_overload_create_formats(NativeCommandOverload *overload, unsigned count,
                                            NativeCommandFormatString **out) {
    if (!overload || !out) {
        return false;
    }
    auto *formatter = static_cast<NativeCommandStringResultFormatter *>(
        reinterpret_cast<void *(*)(u32)>(SEAM_operator_new)(sizeof(NativeCommandStringResultFormatter)));
    if (!formatter) {
        return false;
    }
    zero(formatter, sizeof(*formatter));
    auto *formats =
        count ? static_cast<NativeCommandFormatString *>(vector_allocate(count * sizeof(NativeCommandFormatString)))
              : nullptr;
    if (count && !formats) {
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(formatter);
        return false;
    }
    if (formats) {
        zero(formats, count * sizeof(*formats));
    }
    formatter->vtable = reinterpret_cast<u32>(formatter_vtable);
    formatter->overload = overload;
    formatter->format_strings = {reinterpret_cast<u32>(formats),
                                 reinterpret_cast<u32>(formats) + count * sizeof(*formats),
                                 reinterpret_cast<u32>(formats) + count * sizeof(*formats)};
    overload->formatter = reinterpret_cast<u32>(formatter);
    *out = formats;
    return true;
}

int native_command_overload_set_format_strings(NativeCommandOverload *overload, const NativeSchemaOverload *schema) {
    if (!overload || !schema) {
        return 0;
    }
    NativeCommandStringResultFormatter *formatter;
    formatter = static_cast<NativeCommandStringResultFormatter *>(
        (reinterpret_cast<void *(*)(u32)>(SEAM_operator_new))(sizeof(*formatter)));
    if (!formatter) {
        return 0;
    }
    zero(formatter, sizeof(*formatter));
    formatter->vtable = reinterpret_cast<u32>(formatter_vtable);
    formatter->overload = overload;
    overload->formatter = reinterpret_cast<u32>(formatter);
    if (!schema->format_count) {
        return 1;
    }
    NativeCommandFormatString *formats;
    formats = static_cast<NativeCommandFormatString *>(vector_allocate(schema->format_count * sizeof(*formats)));
    if (!formats) {
        goto failed;
    }
    zero(formats, schema->format_count * sizeof(*formats));
    formatter->format_strings.begin = reinterpret_cast<u32>(formats);
    formatter->format_strings.end = reinterpret_cast<u32>(formats);
    formatter->format_strings.capacity = reinterpret_cast<u32>(formats + schema->format_count);
    const NativeSchemaFormatString *source;
    source = native_schema_overload_formats(schema);
    for (unsigned index = 0; index < schema->format_count; index++) {
        formatter->format_strings.end = reinterpret_cast<u32>(formats + index + 1);
        if (!load_format_string(&formats[index], &source[index])) {
            goto failed;
        }
    }
    return 1;
failed:
    overload->formatter = 0;
    formatter_deleting_destructor(formatter);
    return 0;
}

static_assert(sizeof(NativeCommandFormatString) == 0x20, "NativeCommandFormatString ABI");
static_assert(sizeof(NativeCommandStringResultFormatter) == 0x14, "NativeCommandStringResultFormatter ABI");
