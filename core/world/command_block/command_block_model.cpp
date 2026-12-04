#include "world/world_views.h"
#include "game_views.h"
#include "../../seams.h"
#include "command_block_model.h"
#include "../../entity/minecart_command_block.h"
#include "../../internal.h"

using UpdateBlockFn = void (*)(void *, void *, void *, void *, int, int, int, void *, int);

static void *model_source(const CommandBlockModel *model) {
    return model->player ? static_cast<EntityView *>(model->player)->region : nullptr;
}

static void *model_entity(const CommandBlockModel *model) {
    void *source = model_source(model);
    if (!source) {
        return nullptr;
    }
    void *entity =
        reinterpret_cast<void *(*)(void *, const int *)>(SEAM_BlockSource_getBlockEntity)(source, model->position);
    return entity && reinterpret_cast<int (*)(void *, int)>(SEAM_BlockEntity_isType)(entity, 0x1a) ? entity : nullptr;
}

int command_block_can_use(void *player) {
    return player && reinterpret_cast<int (*)(void *)>(SEAM_Player_canInstantBuild)(player);
}

const char *command_block_model_text(u32 field) {
    return field ? reinterpret_cast<const char *>(field) : "";
}

void command_block_model_set_text(u32 *field, const char *text) {
    u32 replacement = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&replacement, text ? text : "", &scratch);
    if (!replacement) {
        return;
    }
    if (*field) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(field);
    }
    *field = replacement;
}

void command_block_model_destroy(CommandBlockModel *model) {
    if (model->command) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&model->command);
    }
    if (model->name) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&model->name);
    }
    if (model->output) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&model->output);
    }
    zero(model, sizeof(*model));
}

int command_block_model_valid(const CommandBlockModel *model) {
    if (!model || !model->player || !command_block_can_use(model->player)) {
        return 0;
    }
    void *source = model_source(model);
    if (!source || static_cast<BlockSourceView *>(source)->level != model->level) {
        return 0;
    }
    if (model->is_minecart) {
        return model->entity != nullptr && is_minecart_command_block(model->entity);
    }
    return model_entity(model) != nullptr;
}

int command_block_model_init(CommandBlockModel *model, void *player, const int position[3]) {
    zero(model, sizeof(*model));
    model->player = player;
    cp(model->position, position, sizeof(model->position));
    void *source = model_source(model);
    if (!source || !command_block_can_use(player)) {
        return 0;
    }
    model->level = static_cast<BlockSourceView *>(source)->level;
    void *entity = model_entity(model);
    if (!entity) {
        return 0;
    }
    model->mode =
        static_cast<u8>((reinterpret_cast<int (*)(void *, void *)>(SEAM_CommandBlockEntity_getMode))(entity, source));
    model->conditional = static_cast<u8>(
        (reinterpret_cast<int (*)(void *, void *)>(SEAM_CommandBlockEntity_isConditional))(entity, source));
    model->redstone = static_cast<CommandBlockEntityView *>(entity)->redstone;
    model->track_output = static_cast<CommandBlockEntityView *>(entity)->track_output;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->command, reinterpret_cast<u8 *>(&static_cast<CommandBlockEntityView *>(entity)->command));
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->name, reinterpret_cast<u8 *>(&static_cast<CommandBlockEntityView *>(entity)->name));
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->output, reinterpret_cast<u8 *>(&static_cast<CommandBlockEntityView *>(entity)->output));
    return model->command && model->name && model->output;
}

int command_block_model_init_entity(CommandBlockModel *model, void *player, void *entity) {
    zero(model, sizeof(*model));
    if (!player || !entity || !command_block_can_use(player)) {
        return 0;
    }
    model->player = player;
    model->entity = entity;
    model->is_minecart = 1;
    void *source = model_source(model);
    if (!source) {
        return 0;
    }
    model->level = static_cast<BlockSourceView *>(source)->level;
    void *comp = minecart_command_block_get_or_create_component(entity);
    if (!comp) {
        return 0;
    }
    void *base;
    base = &static_cast<CommandBlockComponentView *>(comp)->base;
    model->track_output = static_cast<BaseCommandBlockView *>(base)->track_output;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->output, &static_cast<BaseCommandBlockView *>(base)->output);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->command, &static_cast<BaseCommandBlockView *>(base)->command);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(
        &model->name, &static_cast<BaseCommandBlockView *>(base)->name);
    model->mode = 0;
    model->conditional = 0;
    model->redstone = 1;
    return model->command && model->name && model->output;
}

int command_block_model_save(CommandBlockModel *model) {
    if (!command_block_model_valid(model)) {
        return 0;
    }
    if (model->is_minecart) {
        void *comp = minecart_command_block_get_or_create_component(model->entity);
        if (!comp) {
            return 0;
        }
        using OnCbUpdateFn = void (*)(void *, const void *, const void *, int, const void *);
        reinterpret_cast<OnCbUpdateFn>(SEAM_BaseCommandBlock_onUpdated)(comp, &model->command, &model->name,
                                                                        model->track_output, &model->output);
        return 1;
    }
    if (model->mode > 2) {
        return 0;
    }
    void *source = model_source(model);
    void *entity = model_entity(model);
    if (!entity) {
        return 0;
    }
    reinterpret_cast<UpdateBlockFn>(SEAM_CommandBlockEntity_updateBlock)(
        entity, source, &model->command, &model->name, model->mode, model->conditional, model->redstone,
        reinterpret_cast<u8 *>(&static_cast<CommandBlockEntityView *>(entity)->output), model->track_output);
    return 1;
}
