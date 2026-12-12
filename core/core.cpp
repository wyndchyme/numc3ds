#include "../diagnostics/messages.h"
#include "external_loader.h"
#include "../diagnostics/minecart_placement_trace.h"
#include "../include/numc3ds_abi.h"
#include "internal.h"
#include "state.h"
#include "nbt/list_tag.h"
#include "input/remapping_layout.h"
#include "input/controller_mapping.h"
#include "input/binding_capture.h"
#include "input/old3ds_camera.h"
#include "hook_manager.h"
#include "settings/render_distance.h"
#include "../diagnostics/render_distance_trace.h"
#include "render/render_distance_depth.h"
#include "render/villager_professions.h"
#include "settings/options_file.h"
#include "render/video_render_settings.h"
#include "ui/vanilla/patch_notes_build_info.h"
#include "../diagnostics/particle_texture_trace.h"
#include "../diagnostics/offhand_render_trace.h"
#include "resource_lifecycle.h"
#include "world/generation/structure_placement.h"
#include "world/generation/mega_tree_clearance.h"
#include "world/generation/feature_section_reads.h"
#include "world/generation/end_terrain.h"
#include "world/chunk/runtime_section_reads.h"
#include "render/map/minimap_bounds.h"
#include "resourcepack/resource_pack_startup.h"
#include "ui/screens/keyboard/keyboard_input.h"
#include "ui/screens/keyboard/native_text_keyboard.h"
#include "ui/screens/chat/chat_ui.h"
#include "ui/overlays/title_service.h"
#include "ui/overlays/profiler_overlay.h"
#include "ui/vanilla/options_dpad_values.h"
#include "../diagnostics/commands/command_test_runner.h"
#include "ui/screens/command_block/command_block_screen.h"
#include "ui/screens/sign/sign_screen.h"
#include "ui/framework/ui_text_style.h"
#include "ui/text/font_fallback.h"
#include "ui/framework/ui_click_sound.h"
#include "ui/framework/ui_screen_stack.h"
#include "ui/framework/ui_selection_style.h"
#include "ui/framework/ui_menu_theme.h"
#include "ui/framework/ui_background.h"
#include "ui/framework/ui_immediate_mesh_cache.h"
#include "ui/vanilla/world_settings_ui.h"
#include "ui/overlays/achievement_banner.h"
#include "ui/vanilla/options_ui.h"
#include "ui/overlays/hand_visibility.h"
#include "ui/overlays/experience_hud.h"
#include "ui/overlays/hud_text.h"
#include "ui/vanilla/progress_screen_ui.h"
#include "ui/vanilla/main_menu_buttons.h"
#include "ui/vanilla/pause_players.h"
#include "ui/overlays/map_ui.h"
#include "render/map/client_minimap.h"
#include "render/sign_text.h"
#include "ui/vanilla/offhand_inventory_ui.h"
#include "ui/vanilla/inventory_slot_feedback.h"
#include "ui/inventory/inventory_session.h"
#include "item/map_item.h"
#include "item/creative_item_service.h"
#include "entity/boat_control_fix.h"
#include "entity/fishing_hook_collision_fix.h"
#include "entity/inventory_drop_fix.h"
#include "entity/remote_player.h"
#include "entity/movement_sound.h"
#include "entity/player_save.h"
#include "entity/minecart_command_block.h"
#include "entity/item_pickup.h"
#include "entity/minecart_type_registry.h"
#include "entity/entity_factory_validation.h"
#include "world_transfer/world_transfer_service.h"
#include "world/extended_chunk_storage.h"
#include "world/block_source_height.h"
#include "world/dimension/world_limits.h"
#include "world/storage/level_storage_version.h"
#include "world/storage/level_metadata.h"
#include "world/storage/fixed_slot_failure.h"
#include "world/storage/chunk_storage.h"
#include "world/storage/synchronous_file_write.h"
#include "world/storage/saved_data_serialization.h"
#include "world/weather_authority.h"
#include "world/scheduled_tick_retention.h"
#include "world/structure_cache.h"
#include "world/generation/noise/simplex_noise.h"
#include "world/generation/overworld_density.h"
#include "world/generation/overworld_terrain.h"
#include "render/gui_item_render_guard.h"
#include "render/graphics_memory.h"
#include "render/cloud_render.h"
#include "render/fog_control.h"
#include "render/frame_presentation.h"
#include "render/entity_render_limits.h"
#include "render/terrain_occlusion.h"
#include "render/terrain_draw_batch.h"
#include "render/cactus_faces.h"
#include "render/offhand_pose.h"
#include "render/gpu_stream_flush.h"
#include "render/shader_matrix_cache.h"
#include "render/shader_constant_cache.h"
#include "opt/render/build_candidates_fast.h"
#include "world/old3ds_world_limits.h"
#include "render/render_chunk_grid.h"
#include "render/block_tessellator_cache.h"
#include "render/render_chunk_builder.h"
#include "render/render_chunk_dirty.h"
#include "render/block_edit_schedule.h"
#include "render/render_chunk_visibility.h"
#include "render/chunk_mesh_budget.h"
#include "render/chunk_mesh_residency.h"
#include "../diagnostics/chunk_pipeline_trace.h"
#include "../diagnostics/block_edit_timing.h"
#include "../diagnostics/mesh_cost_timing.h"
#include "render/block_hit_feedback.h"
#include "render/local_mining_progress.h"
#include "render/texture_load_guard.h"
#include "render/texture_mip_upload.h"
#include "audio/music_streams.h"
#include "audio/ui_sound_samples.h"
#include "runtime/worker_completion.h"
#include "runtime/blocked_runtime.h"
#include "runtime/auxiliary_workers.h"
#include "../diagnostics/worker_timing.h"
#include "../diagnostics/frame_timing.h"
#include "../diagnostics/spawn_timing.h"
#include "numc3ds_perf_diagnostics.h"
#include "../diagnostics/entity_census.h"
#include "../diagnostics/client_update_cost.h"
#include "../diagnostics/render_timing.h"
#include "../diagnostics/graphics_stall.h"
#include "../diagnostics/dlc_trace.h"
#include "world/chunk/initial_lighting_neighbors.h"
#include "../diagnostics/load_profile.h"
#include "../diagnostics/graphics_allocation_accounting.h"
#include "../diagnostics/inventory_render_timing.h"
#include "../diagnostics/texture_memory_trace.h"
#include "../diagnostics/ui_scrolling_pane_trace.h"
#include "ui/components/ui_scrolling_pane_lifetime.h"
#include "ui/vanilla/world_delete_confirmation.h"
#include "world/chunk/chunk_preparation_priority.h"
#include "world/chunk/chunk_preparation_progress.h"
#include "world/chunk/player_chunk_demand.h"
#include "world/chunk/player_chunk_region.h"
#include "world/chunk/chunk_generation_tasks.h"
#include "world/achievement_eligibility.h"
#include "opt/opt.h"
#include "skin/custom_skin_service.h"
#include "resourcepack/resource_pack_hooks.h"
#include "network/network_module.h"
#include "network/session/stale_player_guard.h"
#include "extension.h"
#include "../diagnostics/sd_logger.h"

constinit static State module_state{};
#ifdef NUMC3DS_LIGHTING_AUDIT
int lighting_audit_install();
#endif
State *s = reinterpret_cast<State *>(0xFFFFFFFFu);

static void rollback_installed_hooks(State *state) {
    if (!state || !state->host.remove_hook) {
        return;
    }
    world_transfer_remove_hooks();
    hook_manager_rollback_all();
}

using SubsystemInstaller = int (*)();
struct SubsystemRegistration {
    const char *name;
    SubsystemInstaller install;
};

static const SubsystemRegistration subsystems[] = {
    {"keyboard_input", keyboard_input_install_hook},
    {"native_text_keyboard", native_text_keyboard_install},
    {"chat_ui", chat_ui_install_hooks},
    {"title_service", title_service_install_hooks},
    {"command_test_runner", command_test_runner_install_hook},
    {"extension_early", numc3ds_extension_install_early_hooks},
    {"command_block_screen", command_block_screen_install},
    {"sign_screen", sign_screen_install},
    {"sign_text", sign_text_install},
    {"ui_click_sound", ui_click_sound_install_hooks},
    {"ui_screen_stack", ui_screen_stack_install},
    {"ui_selection_style", ui_selection_style_install_hooks},
    {"ui_menu_theme", ui_menu_theme_install},
    {"ui_background", ui_background_install_hooks},
    {"ui_immediate_mesh_cache", ui_immediate_mesh_cache_install},
    {"ui_text_style", ui_text_style_install_hooks},
    {"inventory_slot_feedback", inventory_slot_feedback_install},
    {"inventory_session", inventory_session_install},
    {"stale_player_guard", stale_player_guard_install},
    {"world_transfer", world_transfer_install_hook},
    {"world_settings_ui", world_settings_ui_install_hooks},
    {"achievement_banner", achievement_banner_install_hooks},
    {"achievement_eligibility", achievement_eligibility_install},
    {"remapping_layout", remapping_layout_install},
    {"controller_mapping", controller_mapping_install},
    {"old3ds_camera", old3ds_camera_install},
    {"binding_capture", binding_capture_install},
    {"render_distance", render_distance_install},
    {"render_distance_trace", render_distance_trace_install},
    {"render_distance_depth", render_distance_depth_install},
    {"video_render_settings", video_render_settings_install},
    {"particle_texture_trace", particle_texture_trace_install},
    {"villager_professions", villager_professions_install},
    {"offhand_pose", offhand_pose_install},
    {"offhand_render_trace", offhand_render_trace_install},
    {"options_file", options_file_install},
    {"options_ui", options_ui_install_hooks},
    {"hand_visibility", hand_visibility_install_hook},
    {"experience_hud", experience_hud_install},
    {"hud_text", hud_text_install},
    {"progress_screen_ui", progress_screen_ui_install_hooks},
    {"main_menu_buttons", main_menu_buttons_install},
    {"pause_players", pause_players_install},
    {"native_command_system", native_command_system_install_hook},
    {"resource_lifecycle", resource_lifecycle_install_hook},
    {"map_ui", map_ui_install_hooks},
    {"map_item", map_item_install_hooks},
    {"client_minimap", client_minimap_install},
    {"minimap_bounds", minimap_bounds_install},
    {"creative_item_service", creative_item_service_install_hook},
    {"scheduled_tick_retention", scheduled_tick_retention_install},
    {"minecart_command_block", minecart_command_block_install_hooks},
    {"item_pickup", item_pickup_install},
    {"minecart_type_registry", minecart_type_registry_install},
    {"minecart_placement_trace", minecart_placement_trace_install},
    {"boat_control_fix", boat_control_fix_install_hook},
    {"fishing_hook_collision_fix", fishing_hook_collision_fix_install_hook},
    {"inventory_drop_fix", inventory_drop_fix_install},
    {"remote_player", remote_player_install_hooks},
    {"movement_sound", movement_sound_install},
    {"numc3ds_extension", numc3ds_extension_install_hooks},
    {"offhand_inventory_ui", offhand_inventory_ui_install_hooks},
    {"simplex_noise", simplex_noise_install_hooks},
    {"overworld_density", overworld_density_install_hooks},
    {"overworld_terrain", overworld_terrain_install_hooks},
    {"end_terrain", end_terrain_install},
    {"structure_placement", structure_placement_install},
    {"mega_tree_clearance", mega_tree_clearance_install},
    {"feature_section_reads", feature_section_reads_install},
    {"runtime_block_section_reads", runtime_block_section_reads_install},
    {"runtime_actor_section_reads", runtime_actor_section_reads_install},
    {"runtime_section_counts", runtime_section_counts_install},
    {"extended_chunk_storage", extended_chunk_storage_install_hooks},
    {"world_limits", world_limits_install_hooks},
    {"render_chunk_grid", render_chunk_grid_install_hooks},
    {"graphics_memory", graphics_memory_install},
    {"gpu_stream_flush", gpu_stream_flush_install},
    {"shader_matrix_cache", shader_matrix_cache_install},
    {"shader_constant_cache", shader_constant_cache_install},
    {"block_source_height", block_source_height_install_hooks},
    {"block_tessellator_cache", block_tessellator_cache_install_hooks},
    {"render_chunk_builder", render_chunk_builder_install_hooks},
    {"render_chunk_dirty", render_chunk_dirty_install_hooks},
    {"render_chunk_visibility", render_chunk_visibility_install_hooks},
    {"chunk_mesh_budget", chunk_mesh_budget_install},
    {"chunk_mesh_residency", chunk_mesh_residency_install},
    {"chunk_pipeline_trace", chunk_pipeline_trace_install},
    {"texture_load_guard", texture_load_guard_install},
    {"texture_mip_upload", texture_mip_upload_install},
    {"music_streams", music_streams_install},
    {"ui_sound_samples", ui_sound_samples_install},
    {"worker_completion", worker_completion_install_hook},
    {"auxiliary_workers", auxiliary_workers_install},
    {"worker_timing", worker_timing_install},
    {"frame_timing", frame_timing_install},
    {"spawn_timing", spawn_timing_install},
#if NUMC3DS_PERF_DIAGNOSTICS
    {"entity_census", entity_census_install},
#endif
    {"render_timing", render_timing_install},
    {"graphics_stall", graphics_stall_install},
    {"dlc_trace", dlc_trace_install},
    {"scrolling_pane_trace", ui_scrolling_pane_trace_install},
    {"scrolling_pane_lifetime", ui_scrolling_pane_lifetime_install},
    {"world_delete_confirmation", world_delete_confirmation_install},
    {"chunk_preparation_priority", chunk_preparation_priority_install},
    {"chunk_preparation_progress", chunk_preparation_progress_install},
    {"block_edit_timing", block_edit_timing_install},
    {"mesh_cost_timing", mesh_cost_timing_install},
    {"initial_lighting_neighbors", initial_lighting_neighbors_install},
    {"block_edit_schedule", block_edit_schedule_install},
    {"player_chunk_demand", player_chunk_demand_install},
    {"player_chunk_region", player_chunk_region_install},
    {"chunk_generation_tasks", chunk_generation_tasks_install},
    {"list_tag", list_tag_install},
    {"level_storage_version", level_storage_version_install_hooks},
    {"player_save", player_save_install_hooks},
    {"level_metadata", level_metadata_install_hooks},
    {"fixed_slot_failure", fixed_slot_failure_install_hooks},
    {"synchronous_file_write", synchronous_file_write_install},
    {"saved_data_serialization", saved_data_serialization_install},
    {"opt", opt_install_hooks},
    {"chunk_storage", chunk_storage_install_hooks},
    {"font_fallback", font_fallback_install},
    {"block_hit_feedback", block_hit_feedback_install},
    {"local_mining_progress", local_mining_progress_install},
    /* layers after client_minimap's HUD render and destructor hooks */
    {"profiler_overlay", profiler_overlay_install},
    {"frame_presentation", frame_presentation_install},
    {"options_dpad_values", options_dpad_values_install},
#ifdef NUMC3DS_LIGHTING_AUDIT
    {"lighting_audit", lighting_audit_install},
#endif
    {"weather_authority", weather_authority_install},
    {"gui_item_render_guard", gui_item_render_guard_install_hook},
    {"cloud_render", cloud_render_install_hook},
    {"fog_control", fog_control_install_hook},
    {"entity_render_limits", entity_render_limits_install},
    {"terrain_draw_batch", terrain_draw_batch_install},
    {"cactus_faces", cactus_faces_install},
    {"build_candidates_fast", build_candidates_fast_install},
    {"terrain_occlusion", terrain_occlusion_install},
    {"old3ds_world_limits", old3ds_world_limits_install},
    {"custom_skin_service", custom_skin_service_install_hooks},
    {"network_module", network_module_install},
    {"resource_pack", resource_pack_install_hooks},
    {"patch_notes_build_info", patch_notes_build_info_install},
    {"structure_cache", structure_cache_install_hook},
    {"entity_factory_validation", entity_factory_validation_install_hook},
    {"load_profile", load_profile_install},
    {"graphics_allocation_accounting", graphics_allocation_accounting_install},
    {"inventory_render_timing", inventory_render_timing_install},
    {"texture_memory_trace", texture_memory_trace_install},
#if NUMC3DS_PERF_DIAGNOSTICS
    {"client_update_cost", client_update_cost_install},
#endif
    {"blocked_runtime", blocked_runtime_install},
};

[[gnu::section(".entry")]] s32 numc3ds_entry(const NuMC3DS_HostAbi *host) asm("numc3ds_entry");
[[gnu::section(".entry")]] s32 numc3ds_entry(const NuMC3DS_HostAbi *host) {
    int result;
    if (!host || host->magic != NUMC3DS_HOST_MAGIC || host->abi_version != NUMC3DS_HOST_ABI_VERSION ||
        host->struct_size < sizeof(*host) || !host->heap_alloc || !host->heap_free || !host->debug_string) {
        diagnostic_host_message(host, DIAGNOSTIC_INCOMPATIBLE_HOST_ABI);
        return -1;
    }
    if (s != reinterpret_cast<State *>(0xFFFFFFFFu)) {
        return (s && s->magic == MAGIC) ? 0 : -2;
    }
    State *state;
    state = &module_state;
    zero(state, sizeof(*state));
    state->magic = MAGIC;
    state->size = sizeof(*state);
    cp(&state->host, host, sizeof(*host));
    state->host.install_hook = hook_manager_install;
    state->host.remove_hook = hook_manager_remove;
    s = state;
    hook_manager_reset();

    unsigned int installer_index;
    for (installer_index = 0; installer_index < sizeof(subsystems) / sizeof(subsystems[0]); installer_index++) {
        result = subsystems[installer_index].install();
        if (result) {
            goto failed;
        }
    }
    /* the logger worker keeps module code loaded until process exit */
    sd_logger_init();
    resource_pack_startup_begin(host->minecraft_game);
    diagnostic_message(DIAGNOSTIC_READY);
    external_loader_initialized(host);
    return 0;

failed:
    rollback_installed_hooks(state);
    diagnostic_initialization_failure(subsystems[installer_index].name, installer_index, result);
    external_loader_failed();
    s = nullptr;
    return result;
}
