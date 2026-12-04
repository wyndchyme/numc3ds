#include "../native_registry.h"
#include "../native_schema.h"
#include "../native_callbacks.h"
#include "../native_property_bag.h"
#include "../native_command_loader.h"
#include "../native_selector_registry.h"
#include "../native_command_registration.h"
#include "../client_command_output.h"
#include "../command_origin_access.h"
#include "../server/server_commands.h"

/* MinecraftCommands */
struct MinecraftCommandsView {
    u8 reserved00[0x8];
    u8 *parser;
};

static_assert(offsetof(MinecraftCommandsView, parser) == 0x8, "MinecraftCommandsView.parser");

using MapCloneFn = void *(*)(NativeCommandMap *, NativeCommandMapNode *, NativeCommandMapNode *);
using NameMapCloneFn = void *(*)(void *, NativeCommandNameMapNode *, NativeCommandNameMapNode *);
using StringCompareFn = int (*)(const NativeGstdString *, const NativeGstdString *);
using OperatorNewFn = void *(*)(u32);
using OperatorDeleteFn = void (*)(void *);
using GetCommandFn = u32 (*)(void *, NativeGstdString *, u32, NativeSharedCommand *);
using SharedAssignFn = void (*)(NativeSharedCommand *, u32, u32);

constinit static NativeCommandMapNode *source_overload_nodes{};
constinit static NativeCommandNameMapNode *source_name_nodes{};
constinit static NativeSharedCommand *source_command_vectors{};
constinit static unsigned *source_command_offsets{};
constinit static u32 *source_overload_key_scratch{};
constinit static u32 *source_name_key_scratch{};
constinit static u32 *source_name_value_scratch{};
constinit static unsigned *overload_order{};
constinit static unsigned *name_order{};
constinit static void *built_parser{};
constinit static void *built_commands{};

static void *temporary_allocate(unsigned bytes) {
    void *memory = reinterpret_cast<OperatorNewFn>(SEAM_operator_new)(bytes);
    if (memory) {
        zero(memory, bytes);
    }
    return memory;
}
static void temporary_free(void *memory) {
    if (memory) {
        reinterpret_cast<OperatorDeleteFn>(SEAM_operator_delete)(memory);
    }
}

static void sort_overload_order() {
    for (unsigned i = 0; i < native_schema_root_count; i++) {
        overload_order[i] = i;
    }
    for (unsigned i = 1; i < native_schema_root_count; i++) {
        unsigned int value = overload_order[i];
        unsigned int j = i;
        while (j && reinterpret_cast<StringCompareFn>(SEAM_gstd_string_compare)(
                        &source_overload_nodes[overload_order[j - 1]].key, &source_overload_nodes[value].key) > 0) {
            overload_order[j] = overload_order[j - 1];
            j--;
        }
        overload_order[j] = value;
    }
}

static void sort_name_order() {
    for (unsigned i = 0; i < native_schema_map_entry_count; i++) {
        name_order[i] = i;
    }
    for (unsigned i = 1; i < native_schema_map_entry_count; i++) {
        unsigned int value = name_order[i];
        unsigned int j = i;
        while (j && reinterpret_cast<StringCompareFn>(SEAM_gstd_string_compare)(
                        &source_name_nodes[name_order[j - 1]].key, &source_name_nodes[value].key) > 0) {
            name_order[j] = name_order[j - 1];
            j--;
        }
        name_order[j] = value;
    }
}

static NativeCommandMapNode *build_overload_tree(int low, int high, NativeCommandMapNode *parent) {
    if (low >= high) {
        return nullptr;
    }
    int middle = low + (high - low) / 2;
    NativeCommandMapNode *node = &source_overload_nodes[overload_order[middle]];
    node->parent = parent;
    node->left = build_overload_tree(low, middle, node);
    node->right = build_overload_tree(middle + 1, high, node);
    return node;
}

static NativeCommandNameMapNode *build_name_tree(int low, int high, NativeCommandNameMapNode *parent) {
    if (low >= high) {
        return nullptr;
    }
    int middle = low + (high - low) / 2;
    NativeCommandNameMapNode *node = &source_name_nodes[name_order[middle]];
    node->parent = parent;
    node->left = build_name_tree(low, middle, node);
    node->right = build_name_tree(middle + 1, high, node);
    return node;
}

static NativeCommandMapNode *leftmost_overload(NativeCommandMapNode *node) {
    while (node && node->left) {
        node = node->left;
    }
    return node;
}
static NativeCommandMapNode *rightmost_overload(NativeCommandMapNode *node) {
    while (node && node->right) {
        node = node->right;
    }
    return node;
}
static NativeCommandNameMapNode *leftmost_name(NativeCommandNameMapNode *node) {
    while (node && node->left) {
        node = node->left;
    }
    return node;
}
static NativeCommandNameMapNode *rightmost_name(NativeCommandNameMapNode *node) {
    while (node && node->right) {
        node = node->right;
    }
    return node;
}

static int build_source_nodes() {
    unsigned total_versions = 0;
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        total_versions += native_schema_roots[root_index].version_count;
    }
    source_overload_nodes = static_cast<NativeCommandMapNode *>(
        temporary_allocate(sizeof(*source_overload_nodes) * native_schema_root_count));
    source_name_nodes = static_cast<NativeCommandNameMapNode *>(
        temporary_allocate(sizeof(*source_name_nodes) * native_schema_map_entry_count));
    source_command_vectors =
        static_cast<NativeSharedCommand *>(temporary_allocate(sizeof(*source_command_vectors) * total_versions));
    source_command_offsets =
        static_cast<unsigned *>(temporary_allocate(sizeof(*source_command_offsets) * (native_schema_root_count + 1)));
    source_overload_key_scratch =
        static_cast<u32 *>(temporary_allocate(sizeof(*source_overload_key_scratch) * native_schema_root_count));
    source_name_key_scratch =
        static_cast<u32 *>(temporary_allocate(sizeof(*source_name_key_scratch) * native_schema_map_entry_count));
    source_name_value_scratch =
        static_cast<u32 *>(temporary_allocate(sizeof(*source_name_value_scratch) * native_schema_map_entry_count));
    overload_order = static_cast<unsigned *>(temporary_allocate(sizeof(*overload_order) * native_schema_root_count));
    name_order = static_cast<unsigned *>(temporary_allocate(sizeof(*name_order) * native_schema_map_entry_count));
    if (!source_overload_nodes || !source_name_nodes || !source_command_vectors || !source_command_offsets ||
        !source_overload_key_scratch || !source_name_key_scratch || !source_name_value_scratch || !overload_order ||
        !name_order) {
        return 0;
    }
    total_versions = 0;
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        const NativeSchemaRoot *root = &native_schema_roots[root_index];
        NativeCommandMapNode *node = &source_overload_nodes[root_index];
        node->color = 1;
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&node->key, native_schema_text(root->name),
                                                &source_overload_key_scratch[root_index]);
        source_command_offsets[root_index] = total_versions;
        {
            const NativeSharedCommand *loaded = native_command_loader_versions(root_index);
            if (!loaded) {
                return 0;
            }
            for (unsigned version_index = 0; version_index < root->version_count; version_index++) {
                source_command_vectors[total_versions++] = loaded[version_index];
            }
        }
        node->commands.begin = reinterpret_cast<u32>(&source_command_vectors[source_command_offsets[root_index]]);
        node->commands.end = reinterpret_cast<u32>(&source_command_vectors[total_versions]);
        node->commands.capacity = node->commands.end;
    }
    source_command_offsets[native_schema_root_count] = total_versions;
    for (unsigned entry_index = 0; entry_index < native_schema_map_entry_count; entry_index++) {
        const NativeSchemaMapEntry *entry = &native_schema_map_entries[entry_index];
        const NativeSchemaRoot *root = &native_schema_roots[entry->root_index];
        NativeCommandNameMapNode *node = &source_name_nodes[entry_index];
        node->color = 1;
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&node->key, native_schema_text(entry->name),
                                                &source_name_key_scratch[entry_index]);
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&node->value, native_schema_text(root->name),
                                                &source_name_value_scratch[entry_index]);
    }
    sort_overload_order();
    sort_name_order();
    return 1;
}

static void release_source_storage() {
    temporary_free(name_order);
    temporary_free(overload_order);
    temporary_free(source_name_value_scratch);
    temporary_free(source_name_key_scratch);
    temporary_free(source_overload_key_scratch);
    temporary_free(source_command_offsets);
    temporary_free(source_command_vectors);
    temporary_free(source_name_nodes);
    temporary_free(source_overload_nodes);
    name_order = nullptr;
    overload_order = nullptr;
    source_name_value_scratch = nullptr;
    source_name_key_scratch = nullptr;
    source_overload_key_scratch = nullptr;
    source_command_offsets = nullptr;
    source_command_vectors = nullptr;
    source_name_nodes = nullptr;
    source_overload_nodes = nullptr;
}

static void destroy_source_keys() {
    for (unsigned index = 0; index < native_schema_root_count; index++) {
        if (source_overload_nodes[index].key.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source_overload_nodes[index].key);
        }
    }
    for (unsigned index = 0; index < native_schema_map_entry_count; index++) {
        if (source_name_nodes[index].key.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source_name_nodes[index].key);
        }
        if (source_name_nodes[index].value.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source_name_nodes[index].value);
        }
    }
}

void *native_registry_commands_for_game(void *game) {
    if (!game) {
        return nullptr;
    }
    void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
    if (!client) {
        return nullptr;
    }
    void *owner = *reinterpret_cast<void **>(static_cast<u8 *>(client) + SEAM_ClientInstance_storageOwnerOffset);
    if (!owner) {
        return nullptr;
    }
    return *reinterpret_cast<void **>(static_cast<u8 *>(owner) + SEAM_StorageOwner_commandsOffset);
}

static int registry_live(void *commands, u8 *parser) {
    if (commands != built_commands || parser != built_parser) {
        return 0;
    }
    NativeCommandMapNode *command_header =
        *reinterpret_cast<NativeCommandMapNode **>(parser + SEAM_CommandParser_commandHeaderOffset);
    NativeCommandNameMapNode *name_header =
        *reinterpret_cast<NativeCommandNameMapNode **>(parser + SEAM_CommandParser_commandNameMapHeaderOffset);
    return command_header && name_header && command_header->parent && name_header->parent &&
           *reinterpret_cast<u32 *>(parser + SEAM_CommandParser_commandCountOffset) == native_schema_root_count &&
           *reinterpret_cast<u32 *>(parser + SEAM_CommandParser_commandNameMapCountOffset) ==
               native_schema_map_entry_count;
}

static int registry_resolves(void *parser) {
    NativeGstdString key;
    NativeSharedCommand result;
    u32 scratch = 0;
    zero(&key, sizeof(key));
    zero(&result, sizeof(result));
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&key, "help", &scratch);
    u32 code = reinterpret_cast<GetCommandFn>(SEAM_CommandParser_getCommand)(parser, &key, 0, &result);
    if (result.control) {
        reinterpret_cast<SharedAssignFn>(SEAM_std_shared_ptr_assign)(&result, 0, 0);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&key);
    return static_cast<u8>(code) != 0;
}

int native_registry_is_attached(void *minecraft_commands) {
    void *parser = minecraft_commands ? static_cast<MinecraftCommandsView *>(minecraft_commands)->parser : nullptr;
    return parser && registry_live(minecraft_commands, static_cast<u8 *>(parser));
}

void native_registry_prepare_local_parser(void *parser, void *origin) {
    void *level = native_command_origin_level(origin);
    if (!level || reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level)) {
        return;
    }
    auto *commands = reinterpret_cast<MinecraftCommandsView *(*)(void *)>(SEAM_Level_getMinecraftCommands)(level);
    if (commands && commands->parser == parser && !registry_live(commands, commands->parser)) {
        void *game = s->command_game ? s->command_game : s->host.minecraft_game;
        native_registry_attach(commands, game);
    }
}

int native_registry_attach(void *minecraft_commands, void *game) {
    native_command_trace('G');
    if (!minecraft_commands) {
        native_command_trace('g');
        return 0;
    }
    u8 *parser;
    parser = static_cast<MinecraftCommandsView *>(minecraft_commands)->parser;
    if (!parser) {
        native_command_trace('p');
        return 0;
    }
    if (!native_client_command_output_attach(minecraft_commands)) {
        return 0;
    }
    s->minecraft_commands = minecraft_commands;
    s->command_parser = parser;
    s->command_game = game;
    if (server_commands_active(parser)) {
        return 1;
    }
    if (registry_live(minecraft_commands, parser)) {
        native_command_trace('I');
        return 1;
    }
    NativeCommandMap *command_map = reinterpret_cast<NativeCommandMap *>(parser + SEAM_CommandParser_commandMapOffset);
    NativeCommandMapNode *command_header =
        *reinterpret_cast<NativeCommandMapNode **>(parser + SEAM_CommandParser_commandHeaderOffset);
    NativeCommandNameMapNode *name_header =
        *reinterpret_cast<NativeCommandNameMapNode **>(parser + SEAM_CommandParser_commandNameMapHeaderOffset);
    u32 name_count = *reinterpret_cast<u32 *>(parser + SEAM_CommandParser_commandNameMapCountOffset);
    if (!command_header || !name_header || !command_header->left || !command_header->right || !name_header->left ||
        !name_header->right) {
        native_command_trace('g');
        return 0;
    }
    if (command_map->count || name_count || command_header->parent || name_header->parent) {
        native_command_trace('h');
        return 0;
    }
    if (!native_selector_registry_load() || !native_command_loader_load(parser) ||
        !native_command_registration_register(parser) || !build_source_nodes()) {
        native_command_trace('i');
        return 0;
    }
    native_command_trace('H');
    NativeCommandMapNode *command_source_root =
        build_overload_tree(0, static_cast<int>(native_schema_root_count), command_header);
    NativeCommandNameMapNode *name_source_root =
        build_name_tree(0, static_cast<int>(native_schema_map_entry_count), name_header);
    NativeCommandMapNode *command_root = static_cast<NativeCommandMapNode *>(
        reinterpret_cast<MapCloneFn>(SEAM_CommandMap_cloneSubtree)(command_map, command_source_root, command_header));
    NativeCommandNameMapNode *name_root =
        static_cast<NativeCommandNameMapNode *>(reinterpret_cast<NameMapCloneFn>(SEAM_CommandNameMap_cloneSubtree)(
            parser + SEAM_CommandParser_commandNameMapAllocatorOffset, name_source_root, name_header));
    destroy_source_keys();
    release_source_storage();
    if (!command_root || !name_root) {
        native_command_trace('j');
        return 0;
    }
    native_command_trace('J');
    command_header->parent = command_root;
    command_header->left = leftmost_overload(command_root);
    command_header->right = rightmost_overload(command_root);
    name_header->parent = name_root;
    name_header->left = leftmost_name(name_root);
    name_header->right = rightmost_name(name_root);
    command_map->count = native_schema_root_count;
    *reinterpret_cast<u32 *>(parser + SEAM_CommandParser_commandCountOffset) = native_schema_root_count;
    *reinterpret_cast<u32 *>(parser + SEAM_CommandParser_commandNameMapCountOffset) = native_schema_map_entry_count;
    if (!registry_resolves(parser)) {
        native_command_trace('k');
        return 0;
    }
    built_parser = parser;
    built_commands = minecraft_commands;
    native_command_trace('T');
    return 1;
}
