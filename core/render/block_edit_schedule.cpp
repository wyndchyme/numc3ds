#include "block_edit_schedule.h"
#include "render_chunk_access.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../runtime/auxiliary_workers.h"
#include "../world/chunk/level_chunk_storage.h"
#include "../util/console_model.h"
#include "../../diagnostics/mesh_schedule_trace.h"
#include "../../diagnostics/block_edit_timing.h"

struct EditNotification {
    RenderSectionPosition position;
    unsigned direct;
};

struct EditNotifications {
    EditNotification *positions;
    unsigned count;
    unsigned capacity;
};

/* hold an edit group's meshes until its required sections can publish together. lead identifies the edited
   section. safe identifies edits whose neighbor faces remain covered until publication */
struct EditGroupMember {
    RenderSectionPosition position;
    unsigned group;
    unsigned started_frame;
    void *held_completion;
    unsigned char lead, safe;
};

struct EditGroupMembers {
    EditGroupMember *members;
    unsigned count;
    unsigned capacity;
};

struct EditSchedule {
    EditSchedule *next;
    void *builder;
    unsigned queued_builds;
    unsigned build_limit;
    EditNotifications incoming;
    EditNotifications processing;
    EditGroupMembers groups;
    unsigned next_group;
    unsigned collecting_group;
    unsigned char collecting_safe;
    RenderSectionPosition collecting_section;
    void *collecting_source;
    unsigned frame;
    /* camera position of the last traversal, for dispatch after a level tick */
    float camera[3];
    int has_camera;
};

enum {
    BUILDER_FREE_BEGIN = 0x858,
    BUILDER_FREE_END = 0x85c,
    BUILDER_CAMERA = 0x908,
    CAMERA_REGION = 0x370,
    REGION_CHUNK_SOURCE = 0x10,
    MESH_CHUNK_VIEW = 0x10,
    CHUNK_SOURCE_DIMENSION = 0xC,
    CHUNK_SOURCE_PARENT = 0x10,
    CHUNK_VIEW_OWNER = 0x1C, /* points to who gets the chunks back */
    CHUNK_VIEW_BEGIN = 0x7C,
    CHUNK_VIEW_END = 0x80,
    COMPLETION_CAPTURE = 4,
    COMPLETION_CLONE = 0,
    COMPLETION_DELETE = 2,
    /* Allow roughly one second for stalled group members before publication, normal groups complete within
       that deadline */
    EDIT_GROUP_MAX_FRAMES = 30,
    WORLD_SECTION_HEIGHT = 16,
    BLOCK_UPDATE_IMMEDIATE = 1u << 16,
    /* streaming completions taken per frame before traversal while edits are
       outstanding: one per section of a typical two-section edit */
    EDIT_STREAMING_COMPLETIONS = 2,
    /* old 3DS has four deferred builders, each held edit section holds one builder */
    EDIT_RESERVED_BUILDERS = 2
};

constinit static EditSchedule *schedules{};
/* set while edit dispatch queues rebuilds, which bypass the admission limit */
constinit static int dispatching_edits{};
constinit static NuMC3DS_Hook priority_hook{};
constinit static NuMC3DS_Hook constructor_hook{}, destructor_hook{}, dirty_hook{}, traversal_hook{}, completion_hook{},
    queue_hook{};
constinit static NuMC3DS_Hook block_changed_hook{}, level_tick_hook{};

/* meshes being built, entries are reused and there are never more than native mesh builders. a dimension frees its
   chunks without asking who still reads them, so its unfinished meshes are marked when it is destroyed */
struct UnfinishedMesh {
    UnfinishedMesh *next;
    const void *chunk;
    void *view;
    const void *dimension;
    int dimension_destroyed;
};
constinit static UnfinishedMesh *unfinished_meshes{};

static EditSchedule *find_schedule(void *builder) {
    for (EditSchedule *schedule = schedules; schedule; schedule = schedule->next) {
        if (schedule->builder == builder) {
            return schedule;
        }
    }
    return nullptr;
}

static int same_position(const RenderSectionPosition *a, const RenderSectionPosition *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

static void notify(EditSchedule *schedule, const RenderSectionPosition *position, unsigned direct) {
    EditNotifications *queue = &schedule->incoming;
    for (unsigned i = 0; i < queue->count; i++) {
        EditNotification *queued = &queue->positions[i];
        if (same_position(&queued->position, position)) {
            queued->direct |= direct;
            return;
        }
    }
    if (queue->count == queue->capacity) {
        unsigned capacity = queue->capacity ? queue->capacity * 2 : 32;
        if (capacity < queue->capacity || capacity > ~0u / sizeof(*queue->positions)) {
            return;
        }
        EditNotification *positions =
            static_cast<EditNotification *>(s->host.heap_alloc(capacity * sizeof(*positions)));
        if (!positions) {
            return;
        }
        if (queue->count) {
            cp(positions, queue->positions, queue->count * sizeof(*positions));
        }
        if (queue->positions) {
            s->host.heap_free(queue->positions);
        }
        queue->positions = positions;
        queue->capacity = capacity;
    }
    queue->positions[queue->count++] = (EditNotification){*position, direct};
}

static EditGroupMember *find_member(EditGroupMembers *groups, const RenderSectionPosition *position) {
    for (unsigned i = 0; i < groups->count; i++) {
        if (same_position(&groups->members[i].position, position)) {
            return &groups->members[i];
        }
    }
    return nullptr;
}

/* joins a section to the edit being collected, a section already waiting in
   another group merges that group into this one */
static void join_group(EditSchedule *schedule, const RenderSectionPosition *position) {
    EditGroupMembers *groups = &schedule->groups;
    unsigned group = schedule->collecting_group;
    unsigned char lead = static_cast<unsigned char>(same_position(position, &schedule->collecting_section));
    EditGroupMember *member = find_member(groups, position);
    if (member) {
        unsigned previous = member->group;
        member->lead |= lead;
        member->safe &= schedule->collecting_safe;
        for (unsigned i = 0; i < groups->count; i++) {
            if (groups->members[i].group == previous) {
                groups->members[i].group = group;
            }
        }
        return;
    }
    if (groups->count == groups->capacity) {
        unsigned capacity = groups->capacity ? groups->capacity * 2 : 16;
        if (capacity < groups->capacity || capacity > ~0u / sizeof(*groups->members)) {
            return;
        }
        EditGroupMember *members = static_cast<EditGroupMember *>(s->host.heap_alloc(capacity * sizeof(*members)));
        if (!members) {
            return;
        }
        if (groups->count) {
            cp(members, groups->members, groups->count * sizeof(*members));
        }
        if (groups->members) {
            s->host.heap_free(groups->members);
        }
        groups->members = members;
        groups->capacity = capacity;
    }
    groups->members[groups->count++] =
        (EditGroupMember){*position, group, schedule->frame, nullptr, lead, schedule->collecting_safe};
}

static unsigned group_size(const EditGroupMembers *groups, unsigned group) {
    unsigned size = 0;
    for (unsigned i = 0; i < groups->count; i++) {
        size += groups->members[i].group == group;
    }
    return size;
}

/* runs the native completion (mesh publication, builder return) and the
   follow-up notification for edits that arrived while the section was meshing */
static void publish_completion(EditSchedule *schedule, void *completion) {
    void *chunk = (*reinterpret_cast<void ***>(static_cast<u8 *>(completion) + COMPLETION_CAPTURE))[0];
    reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(completion);
    /* startRebuild clears dirty ticks before work starts, edits arriving during that work keep their immediate flag
       and ticks through native endRebuild */
    if (render_chunk_is_immediate(chunk)) {
        RenderSectionPosition position = render_chunk_section_position(schedule->builder, chunk);
        notify(schedule, &position, 0);
    }
}

static void publish_held(EditSchedule *schedule, void *completion) {
    publish_completion(schedule, completion);
    void **methods = *static_cast<void ***>(completion);
    reinterpret_cast<void (*)(void *)>(methods[COMPLETION_DELETE])(completion);
}

/* a member can publish once its mesh is held, or when it has neither a build in
   progress nor a pending immediate edit (for example, it left the camera grid) */
static int member_ready(EditSchedule *schedule, const EditGroupMember *member) {
    if (member->held_completion) {
        return 1;
    }
    void *chunk = render_chunk_at(schedule->builder, &member->position);
    return !chunk || (!render_chunk_is_building(chunk) && !render_chunk_is_immediate(chunk));
}

static int group_ready(EditSchedule *schedule, unsigned group) {
    for (unsigned i = 0; i < schedule->groups.count; i++) {
        const EditGroupMember *member = &schedule->groups.members[i];
        if (member->group == group && !member_ready(schedule, member)) {
            return 0;
        }
    }
    return 1;
}

enum PublishMembers { PUBLISH_ALL, PUBLISH_LEADS, PUBLISH_HELD };

static int selected(const EditGroupMember *member, PublishMembers which) {
    return which == PUBLISH_ALL || (which == PUBLISH_LEADS ? member->lead : member->held_completion != nullptr);
}

/* removes the selected members before publishing, so completions triggered by
   publication cannot observe them, held meshes publish in one main-thread pass
   returns how many members left the group */
static unsigned publish_members(EditSchedule *schedule, unsigned group, PublishMembers which) {
    void *held[8];
    unsigned held_count = 0;
    EditGroupMembers *groups = &schedule->groups;
    unsigned kept = 0;
    for (unsigned i = 0; i < groups->count; i++) {
        EditGroupMember member = groups->members[i];
        if (member.group != group || !selected(&member, which)) {
            groups->members[kept++] = member;
            continue;
        }
        if (!member.held_completion) {
            continue;
        }
        if (held_count == sizeof(held) / sizeof(held[0])) {
            publish_held(schedule, held[--held_count]);
        }
        held[held_count++] = member.held_completion;
    }
    unsigned removed = groups->count - kept;
    groups->count = kept;
    while (held_count) {
        publish_held(schedule, held[--held_count]);
    }
    return removed;
}

static void publish_group(EditSchedule *schedule, unsigned group) {
    publish_members(schedule, group, PUBLISH_ALL);
}

/* publish a complete group together, safe edits publish edited sections first, then each neighbor as its mesh
   arrives, this order keeps neighbor faces covered during replacement */
static int publish_available(EditSchedule *schedule, unsigned group) {
    if (group_ready(schedule, group)) {
        publish_group(schedule, group);
        return 1;
    }
    int leads = 0;
    int leads_ready = 1;
    int held_lead = 0;
    for (unsigned i = 0; i < schedule->groups.count; i++) {
        const EditGroupMember *member = &schedule->groups.members[i];
        if (member->group != group) {
            continue;
        }
        if (!member->safe) {
            return 0;
        }
        if (member->lead) {
            leads = 1;
            leads_ready &= member_ready(schedule, member);
            held_lead |= member->held_completion != nullptr;
        }
    }
    if (leads) {
        return leads_ready && held_lead && publish_members(schedule, group, PUBLISH_LEADS);
    }
    return publish_members(schedule, group, PUBLISH_HELD) != 0;
}

static unsigned group_started_frame(const EditGroupMembers *groups, unsigned group) {
    unsigned started = ~0u;
    for (unsigned i = 0; i < groups->count; i++) {
        if (groups->members[i].group == group && groups->members[i].started_frame < started) {
            started = groups->members[i].started_frame;
        }
    }
    return started;
}

static int builders_exhausted(const void *builder) {
    return *reinterpret_cast<u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_FREE_BEGIN) ==
           *reinterpret_cast<u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_FREE_END);
}

/* publishes ready groups, groups past the frame limit, and every held mesh when
   held meshes keep the native builder vector empty */
static void publish_ready_groups(EditSchedule *schedule) {
    int force = builders_exhausted(schedule->builder);
    for (unsigned i = 0; i < schedule->groups.count;) {
        unsigned group = schedule->groups.members[i].group;
        unsigned age = schedule->frame - group_started_frame(&schedule->groups, group);
        if (force || age > EDIT_GROUP_MAX_FRAMES) {
            publish_group(schedule, group);
            i = 0;
        } else if (publish_available(schedule, group)) {
            i = 0;
        } else {
            i++;
        }
    }
}

/* a builder without a schedule can not be told from a destroyed one */
constinit static int untracked_builders{};

static void *construct(void *builder, void *level, void *renderer, void *camera) {
    void *result = reinterpret_cast<void *(*)(void *, void *, void *, void *)>(constructor_hook.trampoline)(
        builder, level, renderer, camera);
    auxiliary_workers_ensure();
    EditSchedule *schedule = static_cast<EditSchedule *>(s->host.heap_alloc(sizeof(*schedule)));
    if (schedule) {
        zero(schedule, sizeof(*schedule));
        schedule->builder = builder;
        const u8 *workers = *reinterpret_cast<const u8 *const *>(SEAM_WorkerPool_groups);
        unsigned begin = *reinterpret_cast<const unsigned *>(workers + 4);
        unsigned end = *reinterpret_cast<const unsigned *>(workers + 8);
        unsigned mesh_workers = (end - begin) / sizeof(void *);
        /* keep two streaming slots per native worker, edits bypass this limit */
        schedule->build_limit = 2 * mesh_workers;
        schedule->next = schedules;
        schedules = schedule;
    } else {
        untracked_builders = 1;
    }
    return result;
}

static void *destroy(void *builder) {
    EditSchedule **link = &schedules;
    while (*link && (*link)->builder != builder) {
        link = &(*link)->next;
    }
    if (*link) {
        EditSchedule *schedule = *link;
        /* held meshes still hold native builders and render chunk references, so publish them while the builder and
           its camera are intact */
        while (schedule->groups.count) {
            publish_group(schedule, schedule->groups.members[0].group);
        }
        *link = schedule->next;
        if (schedule->groups.members) {
            s->host.heap_free(schedule->groups.members);
        }
        if (schedule->incoming.positions) {
            s->host.heap_free(schedule->incoming.positions);
        }
        if (schedule->processing.positions) {
            s->host.heap_free(schedule->processing.positions);
        }
        s->host.heap_free(schedule);
    }
    return (reinterpret_cast<void *(*)(void *)>(destructor_hook.trampoline))(builder);
}

/* True when world storage proves the section holds no blocks: it cannot gain
   faces from a neighboring edit, so it needs no rebuild for one, unknown chunk
   or section layouts return false */
static int section_has_no_blocks(void *builder, void *source, const RenderSectionPosition *section) {
    if (render_chunk_section_height(builder) != WORLD_SECTION_HEIGHT || section->y < 0) {
        return 0;
    }
    int origin[3] = {section->x * WORLD_SECTION_HEIGHT, section->y * WORLD_SECTION_HEIGHT,
                     section->z * WORLD_SECTION_HEIGHT};
    void *chunk =
        reinterpret_cast<void *(*)(void *, const int *)>(SEAM_BlockSource_getLevelChunkFromBlockPos)(source, origin);
    unsigned count = chunk ? level_chunk_subchunk_count(chunk) : 0;
    if (!count) {
        return 0;
    }
    return static_cast<unsigned>(section->y) >= count ||
           !level_chunk_subchunk(chunk, static_cast<unsigned>(section->y));
}

/* an edit can change faces within its section and its six face-sharing neighbors, Diagonal sections share
   edges or corners and can publish lighting and ambient-occlusion changes independently */
static int shares_face(const RenderSectionPosition *a, const RenderSectionPosition *b) {
    unsigned axes = (a->x != b->x) + (a->y != b->y) + (a->z != b->z);
    return axes <= 1;
}

static void set_dirty(void *builder, const RenderSectionPosition *position, int immediate, int visibility) {
    EditSchedule *edit = find_schedule(builder);
    /* an edit dirties sections within one block, empty neighbor sections keep their empty meshes outside the edit
       group */
    if (edit && edit->collecting_group && !same_position(position, &edit->collecting_section) &&
        section_has_no_blocks(builder, edit->collecting_source, position)) {
        return;
    }
    reinterpret_cast<void (*)(void *, const void *, int, int)>(dirty_hook.trampoline)(builder, position, immediate,
                                                                                      visibility);
    EditSchedule *schedule = immediate ? edit : nullptr;
    if (schedule && render_chunk_at(builder, position)) {
        notify(schedule, position, 0);
        if (schedule->collecting_group && shares_face(position, &schedule->collecting_section)) {
            join_group(schedule, position);
        }
    }
}

/* an edit is safe when every newly exposed neighbor face already exists, Removing air and placing an opaque
   unit cube satisfy that condition */
static int edit_is_safe(const void *new_block, const void *old_block) {
    unsigned char air = *reinterpret_cast<const unsigned char *>(SEAM_BlockID_air);
    if (!old_block || *static_cast<const unsigned char *>(old_block) == air) {
        return 1;
    }
    if (!new_block) {
        return 0;
    }
    void *block =
        reinterpret_cast<void *const *>(SEAM_BlockRegistry_byNumericId)[*static_cast<const unsigned char *>(new_block)];
    return block && reinterpret_cast<int (*)(void *)>(SEAM_Block_isOpaque)(block) &&
           reinterpret_cast<int (*)(void *)>(SEAM_Block_isUnitCubeOccluder)(block);
}

/* the native callback dirties every section within one block of the edit, those
   immediate sections form the edit's publication group */
static void block_changed(void *builder, void *source, const int *position, const void *new_block,
                          const void *old_block, unsigned flags, void *actor) {
    EditSchedule *schedule = find_schedule(builder);
    if (schedule) {
        if (!++schedule->next_group) {
            schedule->next_group = 1;
        }
        schedule->collecting_group = schedule->next_group;
        schedule->collecting_safe = static_cast<unsigned char>(edit_is_safe(new_block, old_block));
        schedule->collecting_section = render_chunk_section_at_block(builder, position);
        schedule->collecting_source = source;
        void *chunk = render_chunk_at(builder, &schedule->collecting_section);
        if (schedule->has_camera && chunk && render_chunk_is_near(chunk, schedule->camera)) {
            flags |= BLOCK_UPDATE_IMMEDIATE;
        }
    }
    reinterpret_cast<void (*)(void *, void *, const int *, const void *, const void *, unsigned, void *)>(
        block_changed_hook.trampoline)(builder, source, position, new_block, old_block, flags, actor);
    if (schedule) {
        unsigned group = schedule->collecting_group;
        schedule->collecting_group = 0;
        /* a one-section edit has no sibling to wait for */
        if (group_size(&schedule->groups, group) == 1) {
            publish_group(schedule, group);
        }
        RenderSectionPosition section = render_chunk_section_at_block(builder, position);
        void *chunk = render_chunk_at(builder, &section);
        if (chunk && render_chunk_is_immediate(chunk)) {
            notify(schedule, &section, 1);
        }
    }
}

static void sort_edits(EditNotifications *queue, void *builder, const float *camera) {
    unsigned count = 0;
    for (unsigned i = 0; i < queue->count; i++) {
        void *chunk = render_chunk_at(builder, &queue->positions[i].position);
        if (chunk && render_chunk_is_immediate(chunk) && render_chunk_is_near(chunk, camera)) {
            queue->positions[count++] = queue->positions[i];
        }
    }
    queue->count = count;
    for (unsigned i = 1; i < queue->count; i++) {
        EditNotification notification = queue->positions[i];
        void *chunk = render_chunk_at(builder, &notification.position);
        float distance = render_chunk_distance_squared(chunk, camera);
        unsigned insertion = i;
        while (insertion) {
            EditNotification previous_notification = queue->positions[insertion - 1];
            chunk = render_chunk_at(builder, &previous_notification.position);
            float previous = render_chunk_distance_squared(chunk, camera);
            if (previous_notification.direct > notification.direct ||
                (previous_notification.direct == notification.direct && previous <= distance)) {
                break;
            }
            queue->positions[insertion] = queue->positions[insertion - 1];
            insertion--;
        }
        queue->positions[insertion] = notification;
    }
}

static unsigned free_builders(const void *builder) {
    return static_cast<unsigned>(
               *reinterpret_cast<u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_FREE_END) -
               *reinterpret_cast<u8 *const *>(static_cast<const u8 *>(builder) + BUILDER_FREE_BEGIN)) /
           sizeof(void *);
}

static void *pointer_at(const void *object, u32 offset) {
    return *reinterpret_cast<void *const *>(static_cast<const u8 *>(object) + offset);
}

static void *mesh_chunk_view(const void *chunk) {
    const void *mesh_builder = static_cast<const RenderChunkView *>(chunk)->builder;
    return mesh_builder ? pointer_at(mesh_builder, MESH_CHUNK_VIEW) : nullptr;
}

static UnfinishedMesh *find_unfinished(const void *chunk) {
    for (UnfinishedMesh *mesh = unfinished_meshes; mesh; mesh = mesh->next) {
        if (mesh->chunk == chunk) {
            return mesh;
        }
    }
    return nullptr;
}

static void track_unfinished(const void *chunk) {
    void *view = mesh_chunk_view(chunk);
    if (!view) {
        return;
    }
    UnfinishedMesh *mesh = find_unfinished(chunk);
    if (!mesh) {
        mesh = find_unfinished(nullptr);
    }
    if (!mesh) {
        mesh = static_cast<UnfinishedMesh *>(s->host.heap_alloc(sizeof(*mesh)));
        if (!mesh) {
            return;
        }
        mesh->next = unfinished_meshes;
        unfinished_meshes = mesh;
    }
    mesh->chunk = chunk;
    mesh->view = view;
    mesh->dimension = pointer_at(view, CHUNK_SOURCE_DIMENSION);
    mesh->dimension_destroyed = 0;
}

void block_edit_schedule_release_dimension(const void *dimension) {
    for (UnfinishedMesh *mesh = unfinished_meshes; mesh; mesh = mesh->next) {
        if (mesh->chunk && mesh->dimension == dimension) {
            mesh->dimension_destroyed = 1;
        }
    }
}

static void return_to_parent(void *view, const void *source) {
    if (!view || *static_cast<const u32 *>(view) != SEAM_ChunkViewSource_vtable ||
        pointer_at(view, CHUNK_SOURCE_PARENT) != source) {
        return;
    }
    void *parent = pointer_at(source, CHUNK_SOURCE_PARENT);
    void **owner = static_cast<void **>(pointer_at(view, CHUNK_VIEW_OWNER));
    if (owner && owner[1] == source) {
        owner[1] = parent;
    }
    *reinterpret_cast<void **>(static_cast<u8 *>(view) + CHUNK_SOURCE_PARENT) = parent;
}

void block_edit_schedule_release_player_source(const void *source) {
    for (UnfinishedMesh *mesh = unfinished_meshes; mesh; mesh = mesh->next) {
        if (mesh->chunk) {
            return_to_parent(mesh->view, source);
        }
    }
    for (EditSchedule *schedule = schedules; schedule; schedule = schedule->next) {
        for (unsigned i = 0; i < schedule->groups.count; i++) {
            if (const void *held = schedule->groups.members[i].held_completion) {
                void *const *capture = static_cast<void *const *>(pointer_at(held, COMPLETION_CAPTURE));
                return_to_parent(mesh_chunk_view(capture[0]), source);
            }
        }
    }
}

static void queue_rebuild(void *builder, void **chunk, int urgent) {
    EditSchedule *schedule = find_schedule(builder);
    if (schedule) {
        block_edit_timing_attempt(builder, *chunk);
    }
    /* Reserve Old 3DS builders for edit groups, background admission is bounded, and edit sections keep access to
       the edit worker so their groups can finish */
    if (schedule && !dispatching_edits) {
        if (schedule->queued_builds >= schedule->build_limit) {
            mesh_schedule_trace_admission(builder, schedule->queued_builds, schedule->build_limit, MESH_DEFERRED_LIMIT);
            return;
        }
        if (console_is_old3ds() && free_builders(builder) <= EDIT_RESERVED_BUILDERS) {
            mesh_schedule_trace_admission(builder, schedule->queued_builds, schedule->build_limit,
                                          MESH_DEFERRED_RESERVE);
            return;
        }
    }
    reinterpret_cast<void (*)(void *, void **, int)>(queue_hook.trampoline)(builder, chunk, urgent);
    int building = *chunk && render_chunk_is_building(*chunk);
    if (building) {
        track_unfinished(*chunk);
    }
    if (schedule && building) {
        schedule->queued_builds++;
    }
    if (schedule) {
        mesh_schedule_trace_admission(builder, schedule->queued_builds, schedule->build_limit,
                                      building ? MESH_ADMITTED : MESH_NATIVE_REJECTED);
    }
}

static void dispatch_edits(EditSchedule *schedule, const float *camera) {
    EditNotifications swap = schedule->processing;
    schedule->processing = schedule->incoming;
    schedule->incoming = swap;
    sort_edits(&schedule->processing, schedule->builder, camera);
    for (unsigned i = 0; i < schedule->processing.count; i++) {
        const EditNotification notification = schedule->processing.positions[i];
        const RenderSectionPosition position = notification.position;
        /* keep coordinates across camera remapping while releasing mesh objects */
        void *chunk = render_chunk_at(schedule->builder, &position);
        if (!chunk || !render_chunk_is_immediate(chunk) || !render_chunk_is_near(chunk, camera)) {
            continue;
        }
        reinterpret_cast<void (*)(void *, const float *)>(SEAM_RenderChunk_updateDistance)(chunk, camera);
        dispatching_edits = 1;
        reinterpret_cast<void (*)(void *, void **, const float *, int)>(SEAM_LevelBuilder_tryRebuild)(
            schedule->builder, &chunk, camera, 0);
        dispatching_edits = 0;
        if (render_chunk_is_immediate(chunk)) {
            notify(schedule, &position, notification.direct);
        }
    }
    schedule->processing.count = 0;
}

static int complete_worker_job(void *worker) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_BackgroundWorker_popAndDispatchJob))(worker);
}

/* collect completed edit meshes on the main thread before traversal, drain edit workers up to the admission
   limit and poll bounded streaming completions while edit work is outstanding */
static void complete_finished_edits(EditSchedule *schedule) {
    for (unsigned w = 0; w < auxiliary_worker_count(); w++) {
        void *edit_worker = auxiliary_worker_at(w);
        for (unsigned i = 0; i < schedule->build_limit && complete_worker_job(edit_worker); i++) {
        }
    }
    if (!schedule->queued_builds && !schedule->groups.count) {
        return;
    }
    const u8 *pool = *reinterpret_cast<const u8 *const *>(SEAM_WorkerPool_groups);
    void *const *workers = *reinterpret_cast<void *const *const *>(pool + 4);
    void *const *end = *reinterpret_cast<void *const *const *>(pool + 8);
    unsigned taken = 0;
    for (; workers != end && taken < EDIT_STREAMING_COMPLETIONS; workers++) {
        while (taken < EDIT_STREAMING_COMPLETIONS && *workers && complete_worker_job(*workers)) {
            taken++;
        }
    }
}

static int traverse(void *builder, const float *camera, void *context, int) {
    EditSchedule *schedule = find_schedule(builder);
    if (schedule) {
        schedule->frame++;
        schedule->camera[0] = camera[0];
        schedule->camera[1] = camera[1];
        schedule->camera[2] = camera[2];
        schedule->has_camera = 1;
        complete_finished_edits(schedule);
        publish_ready_groups(schedule);
        dispatch_edits(schedule, camera);
    }
    /* queue nearby edits through the native ownership path, existing meshes remain visible until main-thread
       completion publishes replacements */
    return (reinterpret_cast<int (*)(void *, const float *, void *, int)>(traversal_hook.trampoline))(builder, camera,
                                                                                                      context, 0);
}

static int is_main_thread() {
    return (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id))() ==
           *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId);
}

/* dispatch edit meshes after level ticking to include that tick's block changes, use the last traversal
   camera and collect completed edits before the next traversal */
static void level_tick(void *level) {
    reinterpret_cast<void (*)(void *)>(level_tick_hook.trampoline)(level);
    if (!is_main_thread()) {
        return;
    }
    for (EditSchedule *schedule = schedules; schedule; schedule = schedule->next) {
        if (schedule->queued_builds || schedule->groups.count) {
            complete_finished_edits(schedule);
            publish_ready_groups(schedule);
        }
        if (schedule->has_camera && schedule->incoming.count) {
            dispatch_edits(schedule, schedule->camera);
        }
    }
}

/* Holding clones the native completion, which holds a reference to the render chunk, native job cleanup then deletes
   the original, the chunk stays in its building state until publication, so no second rebuild of it can start
   meanwhile */
static int hold_completion(EditSchedule *schedule, void *job, void *chunk) {
    if (*static_cast<const u32 *>(job) != SEAM_LevelBuilder_completionVtable) {
        return 0;
    }
    RenderSectionPosition position = render_chunk_section_position(schedule->builder, chunk);
    EditGroupMember *member = find_member(&schedule->groups, &position);
    if (!member || member->held_completion) {
        return 0;
    }
    unsigned group = member->group;
    void *held = reinterpret_cast<void *(*)(void *)>((*static_cast<void ***>(job))[COMPLETION_CLONE])(job);
    if (!held) {
        return 0;
    }
    member->held_completion = held;
    publish_available(schedule, group);
    return 1;
}

/* returns whether the dimension this mesh was built from is gone. destroying the mesh later returns its chunks to the
   chunk source by position, and the source of a new dimension can have the same address by then. it would count the
   returns for its own chunks and free them while they are still used, so the mesh forgets its chunks here */
static int finish_mesh(const void *chunk) {
    UnfinishedMesh *mesh = find_unfinished(chunk);
    if (!mesh) {
        return 0;
    }
    mesh->chunk = nullptr;
    if (!mesh->dimension_destroyed) {
        return 0;
    }
    u8 *view = static_cast<u8 *>(mesh_chunk_view(chunk));
    if (view) {
        *reinterpret_cast<void **>(view + CHUNK_VIEW_END) = pointer_at(view, CHUNK_VIEW_BEGIN);
    }
    return 1;
}

/* the renderer of a new dimension can get the address of the old one. a mesh started before the change then finds a
   builder here, but its own mesh builder still reads from the chunk source of the old dimension, which is freed. a new
   chunk source can get the old address too, so the dimension is compared as well */
static int from_old_dimension(const void *builder, const void *chunk) {
    const void *view = mesh_chunk_view(chunk);
    const void *source = pointer_at(pointer_at(pointer_at(builder, BUILDER_CAMERA), CAMERA_REGION), REGION_CHUNK_SOURCE);
    return view && (pointer_at(view, CHUNK_SOURCE_PARENT) != source ||
                    pointer_at(view, CHUNK_SOURCE_DIMENSION) != pointer_at(source, CHUNK_SOURCE_DIMENSION));
}

static void complete(void *job) {
    void **capture = *reinterpret_cast<void ***>(static_cast<u8 *>(job) + COMPLETION_CAPTURE);
    void *chunk = capture[0];
    void *builder = capture[1];
    if (finish_mesh(chunk)) {
        return;
    }
    EditSchedule *schedule = find_schedule(builder);
    if (!schedule) {
        /* leaving a world can destroy the builder while a mesh is still being built. publishing it would write into
           the freed builder, so the mesh is dropped and job cleanup releases the chunk */
        if (untracked_builders) {
            reinterpret_cast<void (*)(void *)>(completion_hook.trampoline)(job);
        }
        return;
    }
    if (from_old_dimension(builder, chunk)) {
        /* publishing would put the old mesh builder into the pool of the new dimension */
        return;
    }
    if (schedule->queued_builds) {
        schedule->queued_builds--;
    }
    if (!hold_completion(schedule, job, chunk)) {
        publish_completion(schedule, job);
    }
}

[[gnu::used, gnu::noinline]] static int edit_priority(void *builder, void *chunk) asm("edit_priority");
[[gnu::used, gnu::noinline]] static int edit_priority(void *builder, void *chunk) {
    EditSchedule *schedule = find_schedule(builder);
    unsigned direct = 0;
    if (schedule) {
        RenderSectionPosition position = render_chunk_section_position(builder, chunk);
        const EditNotifications *queues[2] = {&schedule->incoming, &schedule->processing};
        for (unsigned q = 0; q < 2; q++) {
            for (unsigned i = 0; i < queues[q]->count; i++) {
                const EditNotification *notification = &queues[q]->positions[i];
                if (notification->direct && same_position(&notification->position, &position)) {
                    direct = 1;
                    break;
                }
            }
        }
    }
    float distance = static_cast<const RenderChunkView *>(chunk)->distance_squared;
    __asm__("vsqrt.f32 %0, %1" : "=t"(distance) : "t"(distance));
    return static_cast<int>(distance) - (direct ? 64 : 32);
}

/* entry: Z selects ordinary work and r6 is the chunk, the completion capture at [SP+0xC] holds the builder in its
   second word, return edit priority in r2, preserve the other core registers, flags and SP across the 24-byte save */
[[gnu::naked]] static void urgent_priority() {
    __asm__ volatile(
        "ldreq pc, =%c1\n"
        "push {r0, r1, r3, r4, r12, lr}\n"
        "mrs r4, apsr\n"
        "ldr r0, [sp, #36]\n"
        "cmp r0, #0\n"
        "ldrne r0, [r0, #4]\n"
        "mov r1, r6\n"
        "bl edit_priority\n"
        "mov r2, r0\n"
        "msr apsr_nzcvq, r4\n"
        "pop {r0, r1, r3, r4, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelBuilder_urgentPriorityResume), "i"(SEAM_LevelBuilder_distancePriorityResume));
}

/* native selection still advances the group cursor before explicit routing */
[[gnu::used, gnu::noinline]] static void *select_mesh_worker(int group, int urgent) asm("select_mesh_worker");
[[gnu::used, gnu::noinline]] static void *select_mesh_worker(int group, int urgent) {
    void *selected = reinterpret_cast<void *(*)(int)>(SEAM_WorkerPool_getNextWorkerInGroup)(group);
    return (urgent || group == 0) ? auxiliary_worker_choose_mesh(selected) : selected;
}

/* replaces the worker-choice call in queueRenderChunkRebuild. fp holds the urgent flag that the following
   native instruction tests */
/* call entry: r0 is the worker group and fp is the urgent flag
   Tail-call with urgency in r1, preserving fp for the following native test */
[[gnu::naked]] static void choose_mesh_worker() {
    __asm__ volatile("mov r1, fp\nb select_mesh_worker\n");
}

int block_edit_schedule_install() {
    int result = hook_manager_patch_call(SEAM_LevelBuilder_meshWorkerCall, 0xEBFCC08Eu,
                                         reinterpret_cast<u32>(choose_mesh_worker));
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&constructor_hook, SEAM_LevelBuilder_constructor, construct, 0xE92D47F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&destructor_hook, SEAM_LevelBuilder_destructor, destroy, 0xE92D41F0u, 0xE1A06000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&dirty_hook, SEAM_LevelBuilder_setDirty, set_dirty, 0xE92D4FFFu, 0xE24DD014u);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&queue_hook, SEAM_LevelBuilder_queueRebuild, queue_rebuild, 0xE92D4FF0u, 0xE24DD03Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&block_changed_hook, SEAM_LevelBuilder_onBlockChanged, block_changed, 0xE92D43F0u,
                                     0xE24DD034u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&completion_hook, SEAM_LevelBuilder_completeRebuild, complete, 0xE92D40F0u,
                                     0xE24DD01Cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&priority_hook, SEAM_LevelBuilder_urgentPriorityHook, urgent_priority, 0x13A02000u,
                               0x1A000003u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&level_tick_hook, SEAM_Level_tick, level_tick, 0xE92D47F0u, 0xE24DD028u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&traversal_hook, SEAM_LevelBuilder_scheduleChunksForBuildAndCull, traverse,
                                   0xE92D4FFFu, 0xE1A04000u);
}
