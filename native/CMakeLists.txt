cmake_minimum_required(VERSION 4.4)
project(LordlyCaliber VERSION 0.8.4 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Widgets Concurrent Test ZlibPrivate)
include(CTest)
set(lordly_engine_embedded_files)
macro(lordly_embed_engine_files)
  list(APPEND lordly_engine_embedded_files ${ARGN})
endmacro()
add_library(lordly_catalog_resource STATIC)
set_target_properties(lordly_catalog_resource PROPERTIES AUTOMOC OFF AUTORCC OFF)
target_link_libraries(lordly_catalog_resource PRIVATE Qt6::Core)
qt_add_resources(lordly_catalog_resource catalog PREFIX "/" BASE assets FILES assets/catalog.json)
add_library(lordly_engine STATIC engine/rom.cpp engine/archive.cpp engine/shops.cpp engine/resource.cpp engine/text.cpp engine/action_text.cpp engine/class_text.cpp engine/location_text.cpp engine/promotion.cpp engine/class_data.cpp engine/item_data.cpp engine/consumable_data.cpp engine/class_runtime_inventory.cpp engine/expanded_promotion_resource.cpp engine/save_runtime.cpp engine/project.cpp engine/project_fields.cpp engine/project_classes_items.cpp engine/project_preload.cpp engine/project_manifest.cpp engine/project_legacy_import.cpp engine/project_archive.cpp game/classes/save-format.c game/classes/save-compression.c game/classes/save-image.c rebuild/compiler.cpp rebuild/compilation_cache.cpp rebuild/class_runtime.cpp rebuild/class_menu_layout.cpp rebuild/save_runtime.cpp rebuild/elf_references.cpp)
target_sources(lordly_engine PRIVATE
  engine/bugfix_pack.cpp engine/bugfix_pack.h
  engine/shiftable_manifest.cpp engine/shiftable_manifest.h
  rebuild/bugfix_transforms.cpp rebuild/bugfix_transforms.h
  rebuild/shiftable_composer.cpp rebuild/shiftable_composer.h
  rebuild/shiftable_wave_a.cpp rebuild/shiftable_wave_a_attacks.cpp rebuild/shiftable_wave_a_phase2.cpp rebuild/shiftable_wave_a_phase2b.cpp rebuild/shiftable_wave_a_phase3.cpp rebuild/shiftable_wave_a_phase3c.cpp rebuild/shiftable_wave_a_phase4.cpp rebuild/shiftable_wave_a.h
  rebuild/shiftable_linker.cpp rebuild/shiftable_linker.h rebuild/shiftable_internal.h
  rebuild/shiftable_patches.cpp rebuild/shiftable_elf.cpp rebuild/shiftable_layout.cpp rebuild/shiftable_objects.cpp
  rebuild/elf_linker.cpp rebuild/elf_linker.h
  rebuild/tu_patch_compiler.cpp rebuild/tu_patch_compiler.h
  rebuild/rebuild_pipeline.cpp rebuild/rebuild_pipeline.h)
target_compile_definitions(lordly_engine PUBLIC LORDLY_VERSION="${PROJECT_VERSION}")
target_link_libraries(lordly_engine PRIVATE lordly_catalog_resource)
target_sources(lordly_engine PRIVATE rebuild/capacity_runtime.cpp engine/capacity_placement.cpp)
target_sources(lordly_engine PRIVATE engine/automatic_promotion.cpp)
target_sources(lordly_engine PRIVATE engine/audio_cues.cpp engine/attack_audio.cpp engine/sound_parts.cpp)
add_library(lordly_vadpcm STATIC third_party/vadpcm/codec/decode.c)
set_target_properties(lordly_vadpcm PROPERTIES C_STANDARD 11 AUTOMOC OFF)
target_include_directories(lordly_vadpcm PRIVATE third_party/vadpcm)
target_link_libraries(lordly_engine PRIVATE lordly_vadpcm)
target_sources(lordly_engine PRIVATE engine/sound_preview.cpp engine/audio_export.cpp engine/vadpcm_encoder.cpp engine/midi_to_libmus.cpp engine/custom_music.cpp rebuild/sound_preview_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/movement_types.cpp engine/movement_runtime.cpp engine/project_movement.cpp rebuild/movement_runtime.cpp game/movement/save-cache.c)
set_property(SOURCE game/movement/save-cache.c game/classes/save-format.c APPEND PROPERTY INCLUDE_DIRECTORIES
  "${CMAKE_CURRENT_SOURCE_DIR}/game/accepted/library/include")
target_sources(lordly_engine PRIVATE engine/cursor_boundary.cpp)
target_sources(lordly_engine PRIVATE engine/weapon_types.cpp engine/personal_names.cpp engine/deleted_content.cpp engine/project_content.cpp engine/day_night_transforms.cpp rebuild/day_night_runtime.cpp)
lordly_embed_engine_files(game/classes/personal-names.c game/classes/day-night-transforms.c game/classes/world-day-night-cleanup.c)
target_sources(lordly_engine PRIVATE rebuild/leader_affinity.cpp)
lordly_embed_engine_files(game/tools/leader-affinity.c)
target_sources(lordly_engine PRIVATE engine/attack_data.cpp)
target_sources(lordly_engine PRIVATE engine/effect_raster.cpp)
target_sources(lordly_engine PRIVATE engine/effect_machine.cpp)
target_sources(lordly_engine PRIVATE engine/effect_player.cpp engine/effect_composition.cpp)
target_sources(lordly_engine PRIVATE engine/accepted_effect_code.cpp)
find_program(NODE_EXECUTABLE node REQUIRED)
target_sources(lordly_engine PRIVATE engine/rom_writer.cpp rebuild/export_plan.cpp rebuild/export_contracts.cpp)
# Reuse the existing native ownership catalog; no second handwritten inventory.
file(GLOB_RECURSE export_owner_inputs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game/*.json")
file(GLOB export_owner_engine_inputs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/*.h" "${CMAKE_CURRENT_SOURCE_DIR}/engine/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/rebuild/*.cpp")
set(export_owner_catalog "${CMAKE_CURRENT_BINARY_DIR}/export-owners.json")
add_custom_command(OUTPUT "${export_owner_catalog}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/runtime-ownership.cjs" --export "${export_owner_catalog}"
  DEPENDS tools/runtime-ownership.cjs tools/runtime-sharing.json ${export_owner_inputs} ${export_owner_engine_inputs}
  COMMENT "Preparing native export ownership catalog" VERBATIM)
set_source_files_properties("${export_owner_catalog}" PROPERTIES GENERATED TRUE)
set(search_corpus_file "${CMAKE_CURRENT_BINARY_DIR}/search-corpus.json")
file(GLOB search_corpus_docs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/docs/*.md")
file(GLOB_RECURSE search_corpus_sources CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/game/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/game/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/game/*.md")
add_custom_command(OUTPUT "${search_corpus_file}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate-search-corpus.cjs" "${CMAKE_CURRENT_SOURCE_DIR}" "${search_corpus_file}"
  DEPENDS tools/generate-search-corpus.cjs ${search_corpus_docs} ${search_corpus_sources} ${export_owner_inputs}
  COMMENT "Preparing pre-packed agent search corpus" VERBATIM)
add_custom_target(lordly_search_corpus ALL DEPENDS "${search_corpus_file}")
# Bundled via lordly_generated_blobs below so lordly_engine compiles without waiting on generated blobs.
set(LORDLY_N64_TOOLS "${CMAKE_CURRENT_SOURCE_DIR}/.local/n64-toolchain" CACHE PATH "Authenticated N64 compiler directory")
file(GLOB_RECURSE accepted_effect_inputs CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/game/accepted/library/*.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/game/accepted/library/*.h")
lordly_embed_engine_files(${accepted_effect_inputs} game/accepted/rom-owners.json game/accepted/shiftable-scopes.json)
set(accepted_effect_binary "${CMAKE_CURRENT_BINARY_DIR}/accepted-effects.bin")
add_custom_command(OUTPUT "${accepted_effect_binary}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-accepted-effects.cjs"
    "${CMAKE_CURRENT_SOURCE_DIR}" "${LORDLY_N64_TOOLS}" "${accepted_effect_binary}"
  DEPENDS ${accepted_effect_inputs} game/accepted/effect-owners.json game/accepted/rom-owners.json
    tools/build-accepted-effects.cjs tools/build-accepted-rom.cjs tools/lib/compile-producer.cjs tools/decomp-evidence.cjs rebuild/toolchain.json
  COMMENT "Compiling and authenticating accepted effect C" VERBATIM)
set_source_files_properties("${accepted_effect_binary}" PROPERTIES GENERATED TRUE)
# Bundled via lordly_generated_blobs below.

set(accepted_rom_binary "${CMAKE_CURRENT_BINARY_DIR}/accepted-rom.bin")
add_custom_command(OUTPUT "${accepted_rom_binary}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-accepted-rom.cjs"
    "${CMAKE_CURRENT_SOURCE_DIR}" "${LORDLY_N64_TOOLS}" "${accepted_rom_binary}"
  DEPENDS ${accepted_effect_inputs} game/accepted/rom-owners.json
    tools/build-accepted-rom.cjs tools/lib/compile-producer.cjs tools/decomp-evidence.cjs rebuild/toolchain.json
  COMMENT "Compiling and authenticating the complete accepted C ROM baseline" VERBATIM)
set_source_files_properties("${accepted_rom_binary}" PROPERTIES GENERATED TRUE)
set(runtime_producers "${CMAKE_CURRENT_BINARY_DIR}/runtime-producers.json")
add_custom_command(OUTPUT "${runtime_producers}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/runtime-producers.cjs"
    "${CMAKE_CURRENT_SOURCE_DIR}" "${LORDLY_N64_TOOLS}" "${runtime_producers}"
  DEPENDS ${accepted_effect_inputs} game/accepted/owners.json game/accepted/rom-owners.json
    game/art/body-policy-c.json game/tools/goth-owner.json game/campaign/flag-owners.json
    tools/runtime-producers.cjs tools/lib/compile-producer.cjs tools/decomp-evidence.cjs rebuild/toolchain.json
  COMMENT "Preparing verified runtime producer layouts" VERBATIM)
set_source_files_properties("${runtime_producers}" PROPERTIES GENERATED TRUE)
set(class_patch_sources "${CMAKE_CURRENT_BINARY_DIR}/class-patches.json")
add_custom_command(OUTPUT "${class_patch_sources}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/class-patches.cjs" "${class_patch_sources}"
  DEPENDS tools/lib/class-patches.cjs tools/lib/accepted-member.cjs game/accepted/rom-owners.json
    ${accepted_effect_inputs} game/promotion/class-render-rows.c game/promotion/category-tabs.c
    game/promotion/member-selection.c game/promotion/class-controller.h game/promotion/initialize-cursors.c
  COMMENT "Selecting class C owners from verified translation units" VERBATIM)
set_source_files_properties("${class_patch_sources}" PROPERTIES GENERATED TRUE)
set(capacity_patch_sources "${CMAKE_CURRENT_BINARY_DIR}/capacity-patches.json")
add_custom_command(OUTPUT "${capacity_patch_sources}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/capacity-patches.cjs" "${capacity_patch_sources}"
  DEPENDS tools/lib/capacity-patches.cjs tools/lib/accepted-member.cjs game/accepted/rom-owners.json
    ${accepted_effect_inputs} game/scenarios/capacity/patches.json game/scenarios/capacity/recovery.c
  COMMENT "Selecting capacity C owners from verified translation units" VERBATIM)
set(display_sources "${CMAKE_CURRENT_BINARY_DIR}/display-patches.json")
add_custom_command(OUTPUT "${display_sources}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/display-patches.cjs" "${display_sources}"
  DEPENDS tools/lib/display-patches.cjs tools/lib/capacity-patches.cjs tools/lib/accepted-member.cjs
    game/accepted/rom-owners.json ${accepted_effect_inputs}
  COMMENT "Selecting display callers from verified translation units" VERBATIM)
set(battle_sources "${CMAKE_CURRENT_BINARY_DIR}/battle-patches.json")
add_custom_command(OUTPUT "${battle_sources}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/battle-patches.cjs" "${battle_sources}"
  DEPENDS tools/lib/battle-patches.cjs tools/lib/capacity-patches.cjs tools/lib/accepted-member.cjs
    game/accepted/rom-owners.json ${accepted_effect_inputs}
  COMMENT "Preparing authenticated battle C members" VERBATIM)
set(encounter_sources "${CMAKE_CURRENT_BINARY_DIR}/encounter-patches.json")
add_custom_command(OUTPUT "${encounter_sources}"
  COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/encounter-patches.cjs" "${encounter_sources}"
  DEPENDS game/encounters/custom-owners/catalog.json tools/lib/encounter-patches.cjs tools/lib/capacity-patches.cjs tools/lib/accepted-member.cjs
    game/accepted/rom-owners.json ${accepted_effect_inputs}
  COMMENT "Selecting encounter callers from verified translation units" VERBATIM)
add_library(lordly_generated_blobs STATIC)
set_target_properties(lordly_generated_blobs PROPERTIES AUTOMOC OFF AUTORCC OFF)
target_link_libraries(lordly_generated_blobs PRIVATE Qt6::Core)
qt_add_resources(lordly_generated_blobs lordly_generated_blobs_res PREFIX "/generated"
  BASE "${CMAKE_CURRENT_BINARY_DIR}"
  FILES "${battle_sources}" "${encounter_sources}" "${display_sources}" "${capacity_patch_sources}" "${class_patch_sources}" "${runtime_producers}" "${export_owner_catalog}" "${accepted_effect_binary}" "${accepted_rom_binary}")
target_link_libraries(lordly_engine PRIVATE lordly_generated_blobs)
target_sources(lordly_engine PRIVATE rebuild/accepted_rom.cpp)
target_sources(lordly_engine PRIVATE engine/name_tables.cpp)
target_sources(lordly_engine PRIVATE rebuild/effect_preview_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/attack_visual.cpp)
target_sources(lordly_engine PRIVATE engine/effect_resources.cpp)
target_sources(lordly_engine PRIVATE game/attacks/effect-image-draw.c)
lordly_embed_engine_files(game/attacks/effect-image-draw.c)
target_sources(lordly_engine PRIVATE game/attacks/effect-colors.c)
lordly_embed_engine_files(game/attacks/effect-colors.c game/attacks/effect-edits.c game/attacks/attack-audio.c game/attacks/sound-parts.c)
lordly_embed_engine_files(game/attacks/effect-targets.json)
target_sources(lordly_engine PRIVATE rebuild/attack_runtime.cpp)
lordly_embed_engine_files(game/attacks/attack-caption.c game/attacks/battle-state.h game/attacks/effect-state.h game/attacks/relocations.json game/attacks/hooks.json game/attacks/attack-strikes.c game/attacks/attack-strike-driver.c game/attacks/attack-playback.c game/attacks/attack-runtime.c game/attacks/attack-group-melee.c game/attacks/attack-group-ranged.c game/attacks/attack-group-alternate.c game/attacks/attack-visual.c game/attacks/attack-generic.c game/attacks/attack-select.c game/attacks/attack-combined.c game/attacks/attack-pedra.c)
target_sources(lordly_engine PRIVATE rebuild/weapon_types.cpp)
lordly_embed_engine_files(game/items/weapon-types.c)
file(GLOB capacity_c_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game/scenarios/capacity/*.c")
lordly_embed_engine_files(${capacity_c_sources} game/scenarios/capacity/owners.json
  game/scenarios/enemy-capacity.c game/scenarios/enemy-capacity.h
  game/scenarios/capacity-neutral.c game/scenarios/capacity-tags.c
  game/scenarios/capacity-quick-save.c game/scenarios/capacity-save.c game/scenarios/capacity-save.h
  game/scenarios/capacity-suspend-load.c game/scenarios/capacity-suspend-save.c
  game/scenarios/capacity-references.json game/scenarios/capacity-save-owners.json
  game/scenarios/capacity-bounds.json game/scenarios/capacity/patches.json
  game/scenarios/capacity/member.h game/scenarios/capacity/battle-members.h)
target_include_directories(lordly_engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_sources(lordly_engine PRIVATE engine/status_rules.cpp engine/recovery_store.cpp engine/leader_affinity.cpp engine/persuasion.cpp rebuild/persuasion.cpp)
lordly_embed_engine_files(game/items/weapon-hit.c game/items/weapon-hit.json game/tools/status-effects.json)
target_link_libraries(lordly_engine PRIVATE Qt6::ZlibPrivate)
target_sources(lordly_engine PRIVATE engine/archive_writer.cpp)
target_sources(lordly_engine PRIVATE engine/image.cpp engine/scenario_map.cpp game/scenarios/site-count.c)
target_sources(lordly_engine PRIVATE engine/battlefield.cpp)
target_sources(lordly_engine PRIVATE engine/field_resources.cpp)
target_sources(lordly_engine PRIVATE engine/map_edits.cpp engine/field_edit_geometry.cpp)
lordly_embed_engine_files(game/scenarios/field-materials.json)
lordly_embed_engine_files(game/scenarios/map-images.json)
target_sources(lordly_engine PRIVATE engine/item_icons.cpp)
target_sources(lordly_engine PRIVATE engine/icon_artwork.cpp engine/category_icons.cpp)
target_sources(lordly_engine PRIVATE engine/avatar_library.cpp engine/avatar_artwork.cpp engine/avatar_image.cpp engine/army_artwork.cpp engine/army_artwork_export.cpp)
target_sources(lordly_engine PRIVATE engine/art_resource_links.cpp)
target_sources(lordly_engine PRIVATE engine/tool_settings.cpp engine/training.cpp engine/game_rules.cpp engine/tool_artwork.cpp engine/chaos_counter.cpp)
target_sources(lordly_engine PRIVATE engine/goth_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/display_tool.cpp)
target_sources(lordly_engine PRIVATE engine/high_attack.cpp rebuild/high_attack.cpp)
target_sources(lordly_engine PRIVATE engine/save_document.cpp engine/save_document_tables.cpp engine/save_document_roster.cpp engine/save_document_formation.cpp engine/save_document_legions.cpp game/army/soldier_reserve.c game/army/leader.c game/army/character.c)
target_sources(lordly_engine PRIVATE engine/change_report.cpp engine/project_references.cpp)
target_sources(lordly_engine PRIVATE engine/sprite_library.cpp engine/sprite_sources.cpp engine/sprite_colors.cpp)
target_sources(lordly_engine PRIVATE engine/image_colors.cpp)
target_sources(lordly_engine PRIVATE engine/story_routes.cpp engine/scenario_seeder.cpp)
lordly_embed_engine_files(game/campaign/new-campaign.c game/campaign/retail-event-gate.c game/campaign/story-event-vm.c)
target_sources(lordly_engine PRIVATE engine/campaign_map.cpp engine/campaign_art.cpp engine/campaign_script.cpp engine/new_campaign.cpp rebuild/new_campaign_runtime.cpp)
qt_add_resources(lordly_engine scenario_seeder PREFIX "/" BASE . FILES game/seeder/story-start.sra game/seeder/default-army.sra game/seeder/mission-labels.json)
target_sources(lordly_engine PRIVATE engine/sprite_video.cpp engine/sprite_apng.cpp engine/sprite_webm.cpp engine/sprite_frames_zip.cpp engine/pose_preview.cpp)
if(WIN32)
  target_link_libraries(lordly_engine PRIVATE mfuuid ole32)
endif()
lordly_embed_engine_files(game/tools/bugfixes.json game/tools/high-attack.json game/tools/high-attack-references.json
  game/tools/high-attack.h game/tools/high-attack-entry.c game/tools/high-attack-layout.c
  game/tools/high-attack-stream.c game/tools/battle-loader.c)
lordly_embed_engine_files(game/tools/displays.json game/tools/display-loader.c
  game/tools/display-module.c game/tools/display-templates.c)
lordly_embed_engine_files(game/tools/experience.json game/tools/experience.c game/tools/game-rules.json game/tools/clock.c game/tools/bgm-volume.c game/tools/goth-settlement.c game/tools/goth-owner.json game/tools/training-constructor.c game/tools/reserve-xp.c)
lordly_embed_engine_files(game/tools/chaos.json game/tools/chaos-module.c game/tools/chaos-plate.c)
target_sources(lordly_engine PRIVATE engine/background_image.cpp engine/huff_image.cpp)
target_sources(lordly_engine PRIVATE engine/scene_images.cpp engine/raw_image.cpp)
target_sources(lordly_engine PRIVATE engine/scene_background_edit.cpp)
target_sources(lordly_engine PRIVATE engine/scene_actions.cpp engine/scene_action_authoring.cpp engine/scene_choice.cpp)
target_sources(lordly_engine PRIVATE engine/scene_timed_authoring.cpp engine/scene_insertion_planner.cpp)
target_sources(lordly_engine PRIVATE engine/scene_playback_inputs.cpp)
lordly_embed_engine_files(game/director/background-owners.json)
target_sources(lordly_engine PRIVATE engine/sprite_object.cpp)
target_sources(lordly_engine PRIVATE game/art/animation_readers.c game/images/sprite_readers.c)
lordly_embed_engine_files(game/art/pose_operands.h game/art/body-actor.h)
target_sources(lordly_engine PRIVATE engine/combat_artwork.cpp engine/combat_artwork_export.cpp)
target_sources(lordly_engine PRIVATE engine/animation_routes.cpp engine/body_animation_data.cpp engine/direct_descriptors.cpp engine/pose_bank.cpp engine/animation_descriptor.cpp engine/animation_sequences.cpp)
target_sources(lordly_engine PRIVATE engine/animation_override_image.cpp)
target_sources(lordly_engine PRIVATE engine/private_animation_assignments.cpp)
target_sources(lordly_engine PRIVATE engine/animation_sequence_import.cpp)
target_sources(lordly_engine PRIVATE engine/animation_transfer.cpp)
target_sources(lordly_engine PRIVATE engine/animation_file_import.cpp engine/combat_animation_edit.cpp engine/combat_animation_frames.cpp engine/combat_weapon_layers.cpp engine/combat_assignments.cpp)
target_sources(lordly_engine PRIVATE engine/body_markers.cpp rebuild/body_markers.cpp engine/body_selection.cpp rebuild/body_selection.cpp engine/pose_runtime.cpp rebuild/pose_runtime.cpp engine/body_visual_policy.cpp rebuild/body_visual_policy.cpp)
lordly_embed_engine_files(game/art/body-selection.c game/art/body-record.c game/art/pose-advance.c game/art/leader-slots.c)
file(GLOB body_policy_c CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game/art/body-policy-*.c")
lordly_embed_engine_files(${body_policy_c} game/art/body-policy-c.json)
lordly_embed_engine_files(game/art/body-height.c game/art/body-height-entry.c)
target_sources(lordly_engine PRIVATE engine/animation_overrides.cpp)
lordly_embed_engine_files(game/art/animation-overrides.json game/art/animation-override.c game/art/battle-command.c)
lordly_embed_engine_files(game/art/combat-import.json)
target_sources(lordly_engine PRIVATE game/images/sepia.c)
target_sources(lordly_engine PRIVATE engine/actor_art.cpp)
target_sources(lordly_engine PRIVATE game/director/image_motion.c engine/scene_image_motion.cpp)
target_sources(lordly_engine PRIVATE game/director/scene_launch.c)
target_sources(lordly_engine PRIVATE game/director/image_presentation.c engine/scene_image_presentation.cpp)
target_sources(lordly_engine PRIVATE game/director/image_echo.c)
target_sources(lordly_engine PRIVATE game/director/image_manual.c)
target_sources(lordly_engine PRIVATE engine/scene_image_controls.cpp)
target_sources(lordly_engine PRIVATE game/director/path_curve.c engine/scene_ribbons.cpp)
target_sources(lordly_engine PRIVATE game/director/iris.c engine/scene_iris.cpp)
target_sources(lordly_engine PRIVATE game/director/display_state.c engine/scene_display.cpp)

target_sources(lordly_engine PRIVATE game/director/screen_crop.c engine/scene_crop.cpp game/director/title_reveal.c engine/scene_title_reveal.cpp)
target_sources(lordly_engine PRIVATE engine/scene_chapter_card.cpp engine/scene_report_runtime.cpp engine/scene_report_art.cpp)
target_sources(lordly_engine PRIVATE game/director/panel_animation.c engine/scene_panels.cpp)
target_sources(lordly_engine PRIVATE game/director/actor_roster.c engine/scene_actor_roster.cpp)
target_sources(lordly_engine PRIVATE engine/scene_story_cast.cpp game/director/story_cast.c)
target_sources(lordly_engine PRIVATE engine/scene_party.cpp)
target_sources(lordly_engine PRIVATE engine/scene_launch_plan.cpp)
lordly_embed_engine_files(game/director/images.json)
target_sources(lordly_engine PRIVATE engine/director.cpp engine/scene_programs.cpp engine/scene_events.cpp engine/scene_program_resources.cpp)
target_sources(lordly_engine PRIVATE engine/event_script.cpp)
target_sources(lordly_engine PRIVATE engine/event_flow.cpp)
target_sources(lordly_engine PRIVATE engine/event_reaction.cpp)
target_sources(lordly_engine PRIVATE engine/event_authoring.cpp engine/event_lifter.cpp engine/event_simulator.cpp engine/event_templates.cpp)
target_sources(lordly_engine PRIVATE engine/mission_battlefield.cpp engine/scenario_battlefields.cpp engine/battlefield_clone.cpp engine/mission_runtime.cpp rebuild/mission_runtime.cpp engine/retail_event_gate.cpp rebuild/retail_event_gate_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/mission_tables.cpp)
qt_add_resources(lordly_engine mission_victory_c PREFIX "/" FILES game/scenarios/mission-victory.c)
target_sources(lordly_engine PRIVATE engine/entry_conditions.cpp engine/event_flag_links.cpp)
target_sources(lordly_engine PRIVATE engine/event_tree.cpp)
target_sources(lordly_engine PRIVATE engine/event_context.cpp)
target_sources(lordly_engine PRIVATE engine/director_session.cpp)
target_sources(lordly_engine PRIVATE game/director/control_flow.c)
target_sources(lordly_engine PRIVATE game/director/dispatch_core.c)
target_sources(lordly_engine PRIVATE game/director/stream_words.c)
target_sources(lordly_engine PRIVATE game/director/actor_state.c)
target_sources(lordly_engine PRIVATE game/director/actor_motion.c)
target_sources(lordly_engine PRIVATE game/director/actor_pose.c)
target_sources(lordly_engine PRIVATE game/director/sprite_pose.c engine/sprite_pose.cpp)
target_sources(lordly_engine PRIVATE engine/scene_sprites.cpp engine/sprite_renderer.cpp engine/scene_background_renderer.cpp engine/scene_world_drawing.cpp)
target_sources(lordly_engine PRIVATE game/director/direct_pose.c engine/direct_pose.cpp engine/stage_placements.cpp)
target_sources(lordly_engine PRIVATE engine/stage_orthographic.cpp)
target_sources(lordly_engine PRIVATE engine/stage_perspective.cpp engine/stage_object_renderer.cpp)
target_sources(lordly_engine PRIVATE engine/scene_resource_dispatch.cpp)
target_sources(lordly_engine PRIVATE engine/scene_dialogue_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/dialogue_draw.cpp game/director/dialogue_draw_plan.c)
target_sources(lordly_engine PRIVATE engine/dialogue_session.cpp)
target_sources(lordly_engine PRIVATE engine/dialogues.cpp)
target_sources(lordly_engine PRIVATE engine/dialogue_resources.cpp)
target_sources(lordly_engine PRIVATE game/director/actor_record.c)
target_sources(lordly_engine PRIVATE game/director/actor_body.c)
target_sources(lordly_engine PRIVATE game/director/scene_projection.c engine/scene_projection.cpp)
target_sources(lordly_engine PRIVATE engine/scene_camera.cpp)
target_sources(lordly_engine PRIVATE engine/scene_fade.cpp)
target_sources(lordly_engine PRIVATE game/director/scene_schedule.c engine/scene_addresses.c)
target_sources(lordly_engine PRIVATE engine/actor_height.cpp)
target_sources(lordly_engine PRIVATE engine/scene_playback.cpp)
target_sources(lordly_engine PRIVATE engine/scene_audio.cpp game/director/scene_audio.c)
target_sources(lordly_engine PRIVATE engine/scene_actor_movement.cpp)
target_sources(lordly_engine PRIVATE engine/actor_turn.cpp)
target_sources(lordly_engine PRIVATE engine/scene_effects.cpp)
target_sources(lordly_engine PRIVATE engine/scene_capture.cpp)
target_sources(lordly_engine PRIVATE engine/scene_image_cache.cpp)
target_sources(lordly_engine PRIVATE engine/actor_materials.cpp game/director/actor_material.c)
target_sources(lordly_engine PRIVATE engine/actor_divider.cpp game/director/actor_divider.c)
target_sources(lordly_engine PRIVATE engine/scene_transforms.cpp game/director/scene_transform.c)
target_sources(lordly_engine PRIVATE game/director/scene_matrix.c)
target_sources(lordly_engine PRIVATE game/director/graphics_math.c)
target_sources(lordly_engine PRIVATE engine/actor_matrices.cpp game/director/actor_matrices.c game/director/actor_render.c engine/actor_renderer.cpp)
target_sources(lordly_engine PRIVATE engine/scene_actor_drawing.cpp)
target_sources(lordly_engine PRIVATE engine/actor_world_matrices.cpp game/director/actor_world_matrix.c)
target_sources(lordly_engine PRIVATE engine/color_combiner.cpp engine/actor_render_state.cpp engine/scene_actor_renderer.cpp)
target_sources(lordly_engine PRIVATE engine/scene_selection.cpp)

target_sources(lordly_engine PRIVATE engine/scene_draw_queue.cpp game/director/scene_draw_queue.c)
target_sources(lordly_engine PRIVATE engine/scene_resources.cpp game/director/ui_resource.c)
target_sources(lordly_engine PRIVATE engine/scene_dialogue.cpp engine/dialogue_archive.cpp engine/scene_dialogue_context.cpp)
target_sources(lordly_engine PRIVATE engine/dialogue_text.cpp game/director/dialogue_prefix.c game/director/dialogue_layout.c)
target_sources(lordly_engine PRIVATE game/director/dialogue_motion.c)
target_sources(lordly_engine PRIVATE game/director/ui_queue.c)
target_sources(lordly_engine PRIVATE engine/dialogue_player.cpp)
target_sources(lordly_engine PRIVATE game/director/text_metrics.c)
target_sources(lordly_engine PRIVATE engine/actor_pose.cpp)
target_sources(lordly_engine PRIVATE engine/actor_instance.cpp)
target_sources(lordly_engine PRIVATE engine/scene_actors.cpp)
target_sources(lordly_engine PRIVATE engine/scene_actor_presentation.cpp game/director/actor_presentation.c)
target_sources(lordly_engine PRIVATE engine/actor_motion.cpp)
lordly_embed_engine_files(game/director/grammar.json)
target_sources(lordly_engine PRIVATE engine/eset.cpp engine/scenario_resources.cpp engine/scenarios.cpp engine/portal_spawner.cpp engine/graduation_oath.cpp)
target_sources(lordly_engine PRIVATE engine/scenario_routes.cpp engine/squad_route.cpp)
target_sources(lordly_engine PRIVATE engine/route_preview.cpp game/scenarios/route_path.c)
target_sources(lordly_engine PRIVATE engine/scenario_import.cpp)
target_sources(lordly_engine PRIVATE engine/world_resources.cpp)
target_sources(lordly_engine PRIVATE engine/scenario_world.cpp)
target_sources(lordly_engine PRIVATE engine/world_import.cpp)
lordly_embed_engine_files(game/scenarios/world-import-catalog.json)
lordly_embed_engine_files(game/scenarios/world-owners.json)
lordly_embed_engine_files(game/scenarios/import-catalog.json)
lordly_embed_engine_files(game/scenarios/resource-owners.json)
target_sources(lordly_engine PRIVATE engine/shop_runtime.cpp rebuild/shop_runtime.cpp)
target_sources(lordly_engine PRIVATE engine/consumable_effects.cpp)
target_sources(lordly_engine PRIVATE engine/consumable_tree.cpp engine/consumable_visual.cpp engine/consumable_tree_runtime.cpp rebuild/consumable_tree_runtime.cpp)
lordly_embed_engine_files(game/consumables/item-context.h game/consumables/tree.c game/consumables/tree-owners.json
  game/consumables/tree-func_000c4650.c game/consumables/tree-func_000c9850.c
  game/consumables/tree-func_001ad8cc.c game/consumables/tree-func_001ad0e4.c game/consumables/tree-func_001a9290.c)
target_sources(lordly_engine PRIVATE engine/encounters.cpp engine/encounter_rate.cpp)
target_sources(lordly_engine PRIVATE engine/creature_rewards.cpp rebuild/creature_rewards.cpp)
target_sources(lordly_engine PRIVATE engine/scenario_rates.cpp rebuild/scenario_rates.cpp)
lordly_embed_engine_files(game/encounters/rewards.json game/encounters/rewards.h game/encounters/dispatcher.c)
target_sources(lordly_engine PRIVATE engine/squad_members.cpp engine/custom_runtime.cpp engine/custom_squads.cpp rebuild/custom_encounters.cpp)
lordly_embed_engine_files(game/encounters/custom.c game/encounters/custom.h)
lordly_embed_engine_files(game/encounters/custom-owners/catalog.json)
lordly_embed_engine_files(game/encounters/dispatcher.json)
lordly_embed_engine_files(game/encounters/labels.json)
lordly_embed_engine_files(game/consumables/effects.json game/consumables/effects.c game/consumables/effects-c.json)
lordly_embed_engine_files(game/shops/owners.json game/shops/stock.c game/shops/selection-guard.c game/shops/consumers.json game/shops/func_001977E0.c game/shops/func_001989C4.c game/shops/func_001994B4.c game/shops/func_0019A294.c)
target_link_libraries(lordly_engine PUBLIC Qt6::Core Qt6::Gui PRIVATE Qt6::Concurrent)
target_sources(lordly_engine PRIVATE engine/project64_session.cpp)
target_sources(lordly_engine PRIVATE engine/scene_import.cpp)
lordly_embed_engine_files(game/director/legacy-scenes.json)
lordly_embed_engine_files(rebuild/toolchain.json game/promotion/owners.json game/promotion/family-lookup.c game/promotion/family-menu.c game/promotion/class-selection.c game/promotion/class-discovery.c game/promotion/class_menu_config.h game/classes/class-runtime.c game/classes/relocations.json game/items/relocations.json game/items/text-owners.json game/consumables/text-owners.json game/classes/text-owners.json)
lordly_embed_engine_files(game/promotion/class-compatibility.c game/promotion/compatibility-mask.c)
lordly_embed_engine_files(game/promotion/equipment-class-menu.c game/promotion/class-categories.c game/promotion/category-class-counts.c game/promotion/class-screen.c)
lordly_embed_engine_files(game/classes/save-format.c game/classes/save-compression.c game/classes/save-image.c game/classes/save_compression.h game/classes/save_checksums.h game/classes/save_format.h game/classes/save-runtime.c game/classes/event-flags.c game/classes/save-owners.json game/classes/pak-import.c game/classes/pak-export.c)
if(MSVC)
  target_compile_options(lordly_engine PUBLIC /W4 /permissive- /utf-8 /fp:strict)
endif()
if(MSVC AND NOT CMAKE_C_COMPILER_LAUNCHER MATCHES "sccache" AND NOT CMAKE_CXX_COMPILER_LAUNCHER MATCHES "sccache")
  target_precompile_headers(lordly_engine PRIVATE engine/pch.h)
endif()
# Compile the UI once for the desktop application and its test programs.
add_library(lordly_ui STATIC app/main_window.cpp app/main_window_workspaces.cpp app/main_window_io.cpp app/record_dialogs.cpp app/record_workspace.cpp app/record_model.cpp app/text_workspace.cpp app/promotion_editor.cpp)
target_sources(lordly_ui PRIVATE app/rom_build_dialog.cpp app/rom_build_dialog.h)
target_sources(lordly_ui PRIVATE app/project_recovery.cpp app/diagnostics.cpp app/recovery_draft.cpp)
target_sources(lordly_ui PRIVATE app/pending_edits.cpp app/content_refresh.cpp app/workspace_registry.cpp app/pending_edits.h app/class_setup.cpp app/class_setup.h app/shared_impact.h)
target_sources(lordly_ui PRIVATE app/theme.cpp app/formation_board.cpp app/formation_board.h app/squad_members_editor.cpp app/squad_members_editor.h)
target_sources(lordly_ui PRIVATE app/shop_editor.cpp app/consumable_editor.cpp
  app/consumable_tree_model.cpp app/consumable_tree_edit_service.cpp app/consumable_edit_session.cpp
  app/consumable_step_inspector.cpp app/consumable_amount_editor.cpp app/consumable_animation_panel.cpp
  app/consumable_assignment.cpp app/consumable_tree_dialog.cpp app/consumable_visual_dialog.cpp app/encounter_editor.cpp app/encounter_rewards.cpp app/encounter_scenarios.cpp app/custom_squad_editor.cpp app/persuasion_editor.cpp)
target_sources(lordly_ui PRIVATE app/attack_editor.cpp app/attack_editor.h app/attack_caption_editor.cpp app/attack_caption_editor.h)
target_sources(lordly_ui PRIVATE
  app/attack_audio_editor.h
  app/attack_caption_codec.cpp
  app/attack_caption_codec.h
  app/attack_catalog_model.cpp
  app/attack_catalog_model.h
  app/attack_controls.h
  app/attack_effect_artwork.cpp
  app/attack_presentation.cpp
  app/attack_rules.cpp
  app/attack_targeting_presenter.cpp
  app/attack_targeting_presenter.h
  app/attack_usage_model.cpp
  app/attack_usage_model.h
  app/effect_alignment_controller.cpp
  app/effect_alignment_controller.h
  app/effect_assignment_service.cpp
  app/effect_assignment_service.h
  app/effect_canvas.cpp
  app/effect_canvas.h
  app/effect_composition_session.cpp
  app/effect_composition_session.h
  app/effect_piece_importer.cpp
  app/effect_piece_importer.h
  app/effect_piece_inspector.cpp
  app/effect_piece_inspector.h
  app/effect_piece_list.cpp
  app/effect_piece_list.h
  app/effect_playback_controller.cpp
  app/effect_playback_controller.h
  app/effect_preview_widget.cpp
  app/effect_preview_widget.h
)
target_sources(lordly_ui PRIVATE app/attack_effect_editor.cpp app/attack_effect_editor.h)
target_sources(lordly_ui PRIVATE app/effect_artwork.cpp app/effect_library_editor.cpp app/effect_library_editor.h app/effect_composer.cpp app/effect_composer.h)
target_sources(lordly_ui PRIVATE app/scenario_editor.cpp app/scenario_route_editor.cpp app/squad_order_editor.cpp app/squad_route_steps.cpp app/squad_trigger_editor.cpp app/scenario_squad_panel.cpp)
target_sources(lordly_ui PRIVATE app/campaign_editor.cpp app/campaign_art_editor.cpp app/campaign_setup_dialog.cpp app/graduation_oath_dialog.cpp app/graduation_oath_dialog.h)
target_sources(lordly_ui PRIVATE app/scenario_event_editor.cpp)
target_sources(lordly_ui PRIVATE app/story_edit_command.cpp app/story_edit_command.h)
target_sources(lordly_ui PRIVATE
  app/event_flow_editor.cpp app/event_selection_controller.cpp app/event_row_presentation.cpp
  app/event_rule_edit_service.cpp app/event_rule_inspector.cpp app/event_step_inspector_box.cpp app/event_step_inspector_box.h app/player_decision_dialog.cpp
  app/event_rule_card.cpp app/event_rule_card.h app/event_trigger_board.cpp app/event_trigger_board.h app/world_arrival_board.cpp app/world_arrival_board.h app/scenario_flowchart_model.cpp app/mission_end_flow.cpp)
target_sources(lordly_ui PRIVATE app/event_tree_dialog.cpp)
target_sources(lordly_ui PRIVATE app/event_flag_links.cpp app/story_flags_editor.cpp app/story_flags_editor.h)
target_sources(lordly_ui PRIVATE app/scenario_world_editor.cpp app/scenario_map_editor.cpp app/scenario_map_canvas.cpp app/scenario_map_refresh.cpp app/scenario_map_tools.cpp)
target_sources(lordly_ui PRIVATE app/cutscene_editor.cpp app/scene_command_editor.cpp app/scene_event_editor.cpp app/dialogue_inspector.cpp)
target_sources(lordly_ui PRIVATE app/dialogue_preview.cpp)
target_sources(lordly_ui PRIVATE app/tools_editor.cpp app/bugfix_editor.cpp app/bugfix_editor.h app/training_editor.cpp app/game_rules_editor.cpp app/leader_affinity_editor.cpp app/movement_types_editor.cpp app/day_night_editor.cpp app/class_day_night_widget.cpp app/class_day_night_widget.h)
target_sources(lordly_ui PRIVATE app/audio_cue_view.cpp app/attack_audio_editor.cpp app/audio_editor.cpp app/audio_editor.h)
target_sources(lordly_ui PRIVATE app/save_editor.cpp app/save_unit_editor.cpp app/save_extended_tabs.cpp app/save_extended_tabs.h)
target_sources(lordly_ui PRIVATE app/save_character_card.cpp app/save_character_card.h)
target_sources(lordly_ui PRIVATE app/names_text_editor.cpp app/names_text_editor.h)
target_sources(lordly_ui PRIVATE app/testing_editor.cpp app/rom_art_import.cpp)
target_sources(lordly_ui PRIVATE app/sprite_editor.cpp app/sprite_canvas.cpp app/sprite_color_dialog.cpp app/pixel_toolbar.cpp app/pixel_toolbar.h)
target_sources(lordly_ui PRIVATE app/art_editor.cpp app/category_icon_editor.cpp app/portrait_editor.cpp app/art_image_assignment.cpp app/army_editor.cpp app/combat_editor.cpp)
target_sources(lordly_ui PRIVATE app/animation_editor.cpp)
target_sources(lordly_ui PRIVATE app/animation_override_editor.cpp)
target_sources(lordly_ui PRIVATE app/animation_sequence_editor.cpp app/frame_layer_editor.cpp)
target_sources(lordly_ui PRIVATE app/animation_sequence_tools.cpp app/animation_sequence_frames.cpp app/animation_sequence_export.cpp)
target_sources(lordly_ui PRIVATE app/combat_animation_editor.cpp app/animation_sequence_pixels.cpp)
target_sources(lordly_ui PRIVATE app/combat_animation_replace.cpp app/combat_weapon_import.cpp)
target_sources(lordly_ui PRIVATE app/animation_color_comparison.cpp)
target_sources(lordly_ui PRIVATE app/table_transfer.cpp)
target_sources(lordly_ui PRIVATE app/actor_pose_editor.cpp)
target_sources(lordly_ui PRIVATE app/transform_preview.cpp app/scene_preview.cpp
  app/scene_preview_session.cpp app/scene_launch_session.cpp app/scene_launch_settings.cpp
  app/scene_seek_controller.cpp app/scene_frame_renderer.cpp
  app/scene_interaction_controller.cpp app/scene_transport_bar.cpp)
target_link_libraries(lordly_ui PUBLIC lordly_engine Qt6::Widgets Qt6::Concurrent)
if(MSVC AND NOT CMAKE_C_COMPILER_LAUNCHER MATCHES "sccache" AND NOT CMAKE_CXX_COMPILER_LAUNCHER MATCHES "sccache")
  target_precompile_headers(lordly_ui PRIVATE app/pch.h)
endif()
target_sources(lordly_ui PRIVATE app/sound_output.cpp app/portal_editor_dialog.cpp app/portal_editor_dialog.h)
if(WIN32)
  target_link_libraries(lordly_ui PRIVATE winmm)
endif()
target_sources(lordly_ui PRIVATE app/change_report_dialog.cpp app/project_navigation.cpp app/project_review_dialog.cpp)
target_sources(lordly_ui PRIVATE app/cutscene_background.cpp)
target_sources(lordly_ui PRIVATE
    app/scene_action_editor.cpp app/scene_action_model.cpp app/scene_action_inspector.cpp
    app/scene_action_edit_service.cpp app/scene_selection_controller.cpp
    app/scene_dialogue_dialog.cpp app/scene_dialogue_codec.cpp app/scene_pose_dialog.cpp)
target_sources(lordly_ui PRIVATE app/scene_timeline.cpp app/scene_key_picker.cpp app/cutscene_workspace.cpp)
target_sources(lordly_engine PRIVATE rebuild/scene_logic.cpp)
target_sources(lordly_engine PRIVATE engine/user_extension.cpp rebuild/user_patches.cpp)
target_sources(lordly_ui PRIVATE app/code_patch_dialog.cpp)
target_sources(lordly_engine PRIVATE engine/agent_activity.cpp)
target_sources(lordly_ui PRIVATE app/agents_page.cpp)
qt_add_resources(lordly_engine scene_logic_sources PREFIX "/" BASE . FILES game/director/story-logic.c game/director/story-logic.json)
qt_add_resources(lordly_ui app_icon_resources PREFIX "/" BASE . FILES app/assets/lordly_caliber.ico app/assets/lordly_caliber_256.png)
qt_add_executable(LordlyCaliber app/main.cpp)
target_link_libraries(LordlyCaliber PRIVATE lordly_ui)
target_link_libraries(LordlyCaliber PRIVATE lordly_catalog_resource)
set_target_properties(LordlyCaliber PROPERTIES WIN32_EXECUTABLE TRUE)
install(TARGETS LordlyCaliber RUNTIME DESTINATION .)
add_executable(calibrate_map_images tools/calibrate_map_images.cpp)
target_link_libraries(calibrate_map_images PRIVATE lordly_engine)
# The engine suite exercises bounded routine checks without the CLI registry or Widgets.
set(lordly_routine_sources
  app/agent_common.cpp app/agent_common.h app/agent_targets.cpp app/agent_targets.h
  app/agent_routine_check.cpp app/agent_routine_check.h app/agent_routine_internal.h
  app/agent_routine_memory.cpp app/agent_routine_execution.cpp)

add_library(lordly_cli_core STATIC
  ${lordly_routine_sources}
  app/agent_commands.cpp app/agent_commands.h app/agent_operations.h
  app/agent_registry.cpp app/agent_registry.h app/agent_schema.cpp app/agent_schema.h
  app/agent_project_commands.cpp app/agent_record_commands.cpp app/agent_text_commands.cpp
  app/agent_content_commands.cpp app/agent_animation_commands.cpp app/agent_rules_commands.cpp
  app/agent_structured_combat.cpp app/agent_structured_artwork.cpp
  app/agent_structured_world.cpp app/agent_map_commands.cpp app/agent_scenario_commands.cpp
  app/agent_battlefield_commands.cpp app/agent_structured_story.cpp
  app/agent_dialogue.cpp app/agent_dialogue.h app/agent_scene_commands.cpp
  app/agent_mission_commands.cpp app/agent_save_commands.cpp app/agent_sim_commands.cpp
  app/agent_code_commands.cpp app/agent_routine_commands.cpp
  app/agent_knowledge.cpp app/agent_knowledge.h app/agent_knowledge_metadata.cpp
  app/agent_knowledge_metadata.h app/agent_ownership.cpp app/agent_ownership.h
  app/agent_symbol_index.cpp app/agent_symbol_index.h app/agent_symbol_commands.cpp
  app/agent_xrefs.cpp app/agent_xrefs.h app/agent_xref_scan.cpp app/agent_xref_scan.h
  app/agent_disassembly.cpp app/agent_disassembly.h app/agent_rom_sources.cpp app/agent_rom_sources.h
  app/agent_rom_toolbox.cpp
  app/agent_scope_commands.cpp
  app/agent_patch_commands.cpp app/agent_patch_inspect.cpp app/agent_patch_inspect.h
  app/agent_workspace.cpp app/agent_workspace.h app/agent_workspace_session.h
  app/agent_workspace_operations.cpp app/agent_workspace_controls.cpp app/agent_workspace_input.cpp
  rebuild/agent_extension.cpp)
target_link_libraries(lordly_cli_core PUBLIC lordly_ui)
if(MSVC AND NOT CMAKE_C_COMPILER_LAUNCHER MATCHES "sccache" AND NOT CMAKE_CXX_COMPILER_LAUNCHER MATCHES "sccache")
  target_precompile_headers(lordly_cli_core PRIVATE app/pch.h)
endif()
qt_add_executable(LordlyCaliber-cli app/cli.cpp app/cli.h app/cli_guide.cpp app/cli_runner.cpp)
target_link_libraries(LordlyCaliber-cli PRIVATE lordly_cli_core)
target_link_libraries(LordlyCaliber-cli PRIVATE lordly_catalog_resource)
set_target_properties(LordlyCaliber-cli PROPERTIES WIN32_EXECUTABLE FALSE)
install(TARGETS LordlyCaliber-cli RUNTIME DESTINATION .)
target_compile_definitions(lordly_ui PUBLIC LORDLY_VERSION="${PROJECT_VERSION}")
if(WIN32)
  enable_language(RC)
  if("${PROJECT_VERSION_PATCH}" STREQUAL "")
    set(LORDLY_VERSION_PATCH 0)
  else()
    string(REGEX REPLACE "^0+([0-9])" "\\1" LORDLY_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
  endif()
  set(LORDLY_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/app/assets/lordly_caliber.ico")
  foreach(appTarget IN ITEMS LordlyCaliber LordlyCaliber-cli)
    if(appTarget STREQUAL "LordlyCaliber")
      set(LORDLY_FILE_DESCRIPTION "Lordly Caliber ROM Editor")
    else()
      set(LORDLY_FILE_DESCRIPTION "Lordly Caliber Command-line Tool")
    endif()
    configure_file(app/windows-version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/${appTarget}-version.rc" @ONLY)
    target_sources(${appTarget} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${appTarget}-version.rc")
  endforeach()
endif()
install(FILES ../LICENSE DESTINATION licenses RENAME LordlyCaliber.txt)
if(BUILD_TESTING)
  if(WIN32)
    qt_add_executable(project64_fixture tests/project64_fixture.cpp)
    target_link_libraries(project64_fixture PRIVATE Qt6::Widgets)
    set_target_properties(project64_fixture PROPERTIES WIN32_EXECUTABLE TRUE)
  endif()

  qt_add_executable(recovery_tests tests/recovery_tests.cpp)
  set_target_properties(recovery_tests PROPERTIES WIN32_EXECUTABLE FALSE)
  target_link_libraries(recovery_tests PRIVATE lordly_ui Qt6::Test)
  add_test(NAME native_recovery COMMAND recovery_tests -o recovery-test-report.txt,txt)

  qt_add_executable(engine_suite_tests
    tests/suite_main.cpp
    ${lordly_routine_sources}
    tests/actor_runtime_tests.cpp
    tests/agent_routine_check_tests.cpp
    tests/animation_descriptor_tests.cpp
    tests/animation_override_tests.cpp
    tests/animation_routes_tests.cpp
    tests/animation_sequences_tests.cpp
    tests/army_artwork_tests.cpp
    tests/artwork_dither_tests.cpp
    tests/attack_data_tests.cpp
    tests/avatar_artwork_tests.cpp
    tests/background_edit_tests.cpp
    tests/background_tests.cpp
    tests/body_art_tests.cpp
    tests/body_policy_tests.cpp
    tests/change_report_tests.cpp
    tests/combat_artwork_tests.cpp
    tests/compilation_cache_tests.cpp
    tests/shiftable_linker_tests.cpp
    tests/shiftable_composer_tests.cpp
    tests/dialogue_runtime_tests.cpp
    tests/direct_descriptors_tests.cpp
    tests/director_tests.cpp
    tests/effect_raster_tests.cpp
    tests/engine_tests.cpp
    tests/entry_conditions_tests.cpp
    tests/event_flag_links_tests.cpp
    tests/event_helper_names_tests.cpp
    tests/event_simulator_tests.cpp
    tests/event_tests.cpp
    tests/export_plan_tests.cpp
    tests/graphics_math_tests.cpp
    tests/icon_artwork_tests.cpp
    tests/image_tests.cpp
    tests/map_tests.cpp
    tests/pose_bank_tests.cpp
    tests/presentation_runtime_tests.cpp
    tests/resource_runtime_tests.cpp
    tests/route_preview_tests.cpp
    tests/save_document_tests.cpp
    tests/scene_action_tests.cpp
    tests/scene_import_tests.cpp
    tests/scene_runtime_tests.cpp
    tests/sprite_library_tests.cpp
    tests/sprite_runtime_tests.cpp
    tests/sprite_tests.cpp
    tests/sprite_video_tests.cpp
    tests/stage_props_tests.cpp
    tests/tool_settings_tests.cpp)
  set_target_properties(engine_suite_tests PROPERTIES WIN32_EXECUTABLE FALSE)
  target_link_libraries(engine_suite_tests PRIVATE lordly_engine lordly_catalog_resource Qt6::Gui Qt6::Test)
  target_compile_definitions(engine_suite_tests PRIVATE LORDLY_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

  if(MSVC)
    set_source_files_properties(tests/ui_tests.cpp PROPERTIES COMPILE_OPTIONS "/bigobj")
  endif()
  qt_add_executable(ui_suite_tests
    tests/suite_main.cpp
    tests/agent_cli_tests.cpp
    tests/audio_cues_tests.cpp
    tests/automatic_promotion_tests.cpp
    tests/battlefield_clone_tests.cpp
    tests/consumable_tree_tests.cpp
    tests/shell_navigation_tests.cpp
    tests/event_authoring_tests.cpp
    tests/event_context_tests.cpp
    tests/event_flow_tests.cpp
    tests/event_tree_tests.cpp
    tests/event_value_tests.cpp
    tests/mission_battlefield_tests.cpp
    tests/mission_program_capacity_tests.cpp
    tests/movement_types_tests.cpp
    tests/retail_event_gate_tests.cpp
    tests/scenario_battlefield_tests.cpp
    tests/scene_workspace_tests.cpp
    tests/sequence_editor_tests.cpp
    tests/story_authoring_tests.cpp
    tests/table_transfer_tests.cpp
    tests/ui_tests.cpp
    tests/weapon_types_tests.cpp)
  set_target_properties(ui_suite_tests PROPERTIES WIN32_EXECUTABLE FALSE)
  target_link_libraries(ui_suite_tests PRIVATE lordly_cli_core lordly_catalog_resource Qt6::Test)
  target_compile_definitions(ui_suite_tests PRIVATE LORDLY_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  if(WIN32)
    add_dependencies(ui_suite_tests project64_fixture)
  endif()

  if(MSVC)
    if(NOT CMAKE_DISABLE_PRECOMPILE_HEADERS AND NOT CMAKE_C_COMPILER_LAUNCHER MATCHES "sccache" AND NOT CMAKE_CXX_COMPILER_LAUNCHER MATCHES "sccache")
      target_precompile_headers(engine_suite_tests PRIVATE tests/suite_qtest_override.h)
      target_precompile_headers(ui_suite_tests PRIVATE tests/suite_qtest_override.h)
    else()
      target_compile_options(engine_suite_tests PRIVATE "/FI${CMAKE_CURRENT_SOURCE_DIR}/tests/suite_qtest_override.h")
      target_compile_options(ui_suite_tests PRIVATE "/FI${CMAKE_CURRENT_SOURCE_DIR}/tests/suite_qtest_override.h")
    endif()
  endif()

  # Several UI tests save screenshots relative to the test working directory.
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/native/build")
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/movement")
  add_test(NAME native_route_preview COMMAND engine_suite_tests route_preview_tests -o route-preview-report.txt,txt)
  foreach(shard RANGE 1 4)
    add_test(NAME native_scene_actions_${shard} COMMAND engine_suite_tests scene_action_tests --shard ${shard}/4 -o scene-action-tests-${shard}.txt,txt)
    set_tests_properties(native_scene_actions_${shard} PROPERTIES LABELS slow COST 150 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_background_edit COMMAND engine_suite_tests background_edit_tests -o background-edit-tests.txt,txt)
  add_test(NAME native_change_report COMMAND engine_suite_tests change_report_tests -o change-report-tests.txt,txt)
  add_test(NAME native_artwork_dither COMMAND engine_suite_tests artwork_dither_tests -o artwork-dither-report.txt,txt)
  add_test(NAME native_agent_routine_check COMMAND engine_suite_tests agent_routine_check_tests -o -,txt -o agent-routine-test-report.txt,txt)
  add_test(NAME native_pose_banks COMMAND engine_suite_tests pose_bank_tests -o pose-bank-report.txt,txt)
  add_test(NAME native_animation_descriptors COMMAND engine_suite_tests animation_descriptor_tests -o animation-descriptor-report.txt,txt)
  foreach(shard RANGE 1 4)
    add_test(NAME native_animation_sequences_${shard} COMMAND engine_suite_tests animation_sequences_tests --shard ${shard}/4 -o animation-sequences-report-${shard}.txt,txt)
    set_tests_properties(native_animation_sequences_${shard} PROPERTIES LABELS slow COST 95 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_consumable_tree COMMAND ui_suite_tests consumable_tree_tests -o consumable-tree-report.txt,txt)
  foreach(shard RANGE 1 2)
    set(_se_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/sequence-editor-${shard}")
    file(MAKE_DIRECTORY "${_se_dir}/native/build")
    add_test(NAME native_sequence_editor_${shard} COMMAND ui_suite_tests sequence_editor_tests --shard ${shard}/2 -platform offscreen -o "${CMAKE_CURRENT_BINARY_DIR}/sequence-editor-report-${shard}.txt,txt")
    set_tests_properties(native_sequence_editor_${shard} PROPERTIES WORKING_DIRECTORY "${_se_dir}" LABELS slow COST 120 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_direct_descriptors COMMAND engine_suite_tests direct_descriptors_tests -o direct-descriptors-report.txt,txt)
  add_test(NAME native_animation_overrides COMMAND engine_suite_tests animation_override_tests -o animation-override-report.txt,txt)
  foreach(shard RANGE 1 2)
    add_test(NAME native_animation_routes_${shard} COMMAND engine_suite_tests animation_routes_tests --shard ${shard}/2 -o animation-routes-report-${shard}.txt,txt)
    set_tests_properties(native_animation_routes_${shard} PROPERTIES LABELS slow COST 175 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  foreach(shard RANGE 1 2)
    add_test(NAME native_body_policies_${shard} COMMAND engine_suite_tests body_policy_tests --shard ${shard}/2 -o body-policies-report-${shard}.txt,txt)
    set_tests_properties(native_body_policies_${shard} PROPERTIES LABELS slow COST 125 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_combat_artwork COMMAND engine_suite_tests combat_artwork_tests -o combat-artwork-report.txt,txt)
  foreach(shard RANGE 1 2)
    add_test(NAME native_army_artwork_${shard} COMMAND engine_suite_tests army_artwork_tests --shard ${shard}/2 -o army-artwork-report-${shard}.txt,txt)
    set_tests_properties(native_army_artwork_${shard} PROPERTIES LABELS slow COST 160 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_avatar_artwork COMMAND engine_suite_tests avatar_artwork_tests -o avatar-artwork-report.txt,txt)
  foreach(shard RANGE 1 2)
    add_test(NAME native_icon_artwork_${shard} COMMAND engine_suite_tests icon_artwork_tests --shard ${shard}/2 -o icon-artwork-report-${shard}.txt,txt)
    set_tests_properties(native_icon_artwork_${shard} PROPERTIES LABELS slow COST 140 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_sprite_library COMMAND engine_suite_tests sprite_library_tests -o sprite-library-report.txt,txt)
  add_test(NAME native_sprite_video COMMAND engine_suite_tests sprite_video_tests -o sprite-video-report.txt,txt)
  foreach(shard RANGE 1 2)
    add_test(NAME native_save_document_${shard} COMMAND engine_suite_tests save_document_tests --shard ${shard}/2 -o save-document-report-${shard}.txt,txt)
    set_tests_properties(native_save_document_${shard} PROPERTIES LABELS slow COST 70 RESOURCE_LOCK project64)
  endforeach()
  foreach(shard RANGE 1 4)
    add_test(NAME native_tools_${shard} COMMAND engine_suite_tests tool_settings_tests --shard ${shard}/4 -o tools-test-report-${shard}.txt,txt)
    set_tests_properties(native_tools_${shard} PROPERTIES LABELS slow COST 145 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_body_art COMMAND engine_suite_tests body_art_tests -o body-art-test-report.txt,txt)
  add_test(NAME native_actor_runtime COMMAND engine_suite_tests actor_runtime_tests -o actor-runtime-test-report.txt,txt)
  add_test(NAME native_graphics_math COMMAND engine_suite_tests graphics_math_tests -o graphics-math-test-report.txt,txt)
  add_test(NAME native_dialogue_runtime COMMAND engine_suite_tests dialogue_runtime_tests -o dialogue-runtime-test-report.txt,txt)
  add_test(NAME native_resource_runtime COMMAND engine_suite_tests resource_runtime_tests -o resource-runtime-test-report.txt,txt)
  add_test(NAME native_presentation_runtime COMMAND engine_suite_tests presentation_runtime_tests -o presentation-runtime-test-report.txt,txt)
  add_test(NAME native_stage_props COMMAND engine_suite_tests stage_props_tests -o stage-props-test-report.txt,txt)
  add_test(NAME native_sprite_runtime COMMAND engine_suite_tests sprite_runtime_tests -o sprite-runtime-test-report.txt,txt)
  add_test(NAME native_scene_runtime COMMAND engine_suite_tests scene_runtime_tests -o scene-runtime-test-report.txt,txt)
  add_test(NAME native_sprites COMMAND engine_suite_tests sprite_tests -o sprite-test-report.txt,txt)
  add_test(NAME native_backgrounds COMMAND engine_suite_tests background_tests -o background-test-report.txt,txt)
  add_test(NAME native_scene_import COMMAND engine_suite_tests scene_import_tests -o scene-import-test-report.txt,txt)
  add_test(NAME native_event_helper_names COMMAND engine_suite_tests event_helper_names_tests)
  add_test(NAME native_event_simulator COMMAND engine_suite_tests event_simulator_tests)
  foreach(scenario_suite IN ITEMS mission_battlefield_tests battlefield_clone_tests retail_event_gate_tests mission_program_capacity_tests)
    add_test(NAME native_${scenario_suite} COMMAND ui_suite_tests ${scenario_suite})
  endforeach()
  foreach(shard RANGE 1 2)
    add_test(NAME native_scenario_battlefield_tests_${shard} COMMAND ui_suite_tests scenario_battlefield_tests --shard ${shard}/2)
    set_tests_properties(native_scenario_battlefield_tests_${shard} PROPERTIES LABELS slow COST 180 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  foreach(shard RANGE 1 2)
    set(_ea_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/event-authoring-${shard}")
    file(MAKE_DIRECTORY "${_ea_dir}/native/build")
    add_test(NAME native_event_authoring_${shard} COMMAND ui_suite_tests event_authoring_tests --shard ${shard}/2 -platform offscreen)
    set_tests_properties(native_event_authoring_${shard} PROPERTIES WORKING_DIRECTORY "${_ea_dir}" LABELS slow COST 100 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_entry_conditions COMMAND engine_suite_tests entry_conditions_tests)
  add_test(NAME native_event_flag_links COMMAND engine_suite_tests event_flag_links_tests)
  foreach(shard RANGE 1 2)
    set(_ef_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/event-flow-${shard}")
    file(MAKE_DIRECTORY "${_ef_dir}/native/build")
    add_test(NAME native_event_flow_${shard} COMMAND ui_suite_tests event_flow_tests --shard ${shard}/2 -platform offscreen)
    set_tests_properties(native_event_flow_${shard} PROPERTIES WORKING_DIRECTORY "${_ef_dir}" LABELS slow COST 80 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_event_context COMMAND ui_suite_tests event_context_tests -platform offscreen)
  add_test(NAME native_event_tree COMMAND ui_suite_tests event_tree_tests -platform offscreen)
  add_test(NAME native_event_values COMMAND ui_suite_tests event_value_tests -platform offscreen)
  # These UI checks save their review images under native/build. Keep CTest's
  # working directory consistent with direct invocations, and retain stdout so
  # a failed assertion is visible in CI instead of an empty failure report.
  set_tests_properties(native_event_context
    native_event_tree native_event_values PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/..")
  foreach(shard RANGE 1 2)
    add_test(NAME native_events_${shard} COMMAND engine_suite_tests event_tests --shard ${shard}/2 -o event-test-report-${shard}.txt,txt)
    set_tests_properties(native_events_${shard} PROPERTIES LABELS slow COST 80 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_directors COMMAND engine_suite_tests director_tests -o director-test-report.txt,txt)
  add_test(NAME native_maps COMMAND engine_suite_tests map_tests -o map-test-report.txt,txt)
  add_test(NAME native_images COMMAND engine_suite_tests image_tests -o image-test-report.txt,txt)
  add_test(NAME native_export_plan COMMAND engine_suite_tests export_plan_tests)
  foreach(shard RANGE 1 2)
    add_test(NAME native_shiftable_linker_${shard} COMMAND engine_suite_tests shiftable_linker_tests --shard ${shard}/2 -o -,txt -o shiftable-test-report-${shard}.txt,txt)
    set_tests_properties(native_shiftable_linker_${shard} PROPERTIES LABELS slow COST 110 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  foreach(shard RANGE 1 4)
    add_test(NAME native_shiftable_composer_${shard} COMMAND engine_suite_tests shiftable_composer_tests --shard ${shard}/4 -o -,txt -o shiftable-composer-test-report-${shard}.txt,txt)
    set_tests_properties(native_shiftable_composer_${shard} PROPERTIES LABELS slow COST 230 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=900000")
  endforeach()
  add_test(NAME native_compilation_cache COMMAND engine_suite_tests compilation_cache_tests)
  set(_engine_contract_shards "")
  foreach(shard RANGE 1 8)
    add_test(NAME engine_contracts_${shard} COMMAND engine_suite_tests engine_tests --shard ${shard}/8 --exclude capacityPublicExport --exclude capacityComposition -o engine-test-report-${shard}.txt,txt)
    set_tests_properties(engine_contracts_${shard} PROPERTIES LABELS slow COST 220 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
    list(APPEND _engine_contract_shards engine_contracts_${shard})
  endforeach()
  add_test(NAME engine_contracts_capacity COMMAND engine_suite_tests engine_tests capacityPublicExport capacityComposition -o engine-test-report-capacity.txt,txt)
  set_tests_properties(engine_contracts_capacity PROPERTIES LABELS slow COST 220 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  add_test(NAME native_table_transfer COMMAND ui_suite_tests table_transfer_tests)
  set_tests_properties(native_table_transfer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  foreach(shard RANGE 1 4)
    set(_er_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/effect-raster-${shard}")
    file(MAKE_DIRECTORY "${_er_dir}/native/build")
    add_test(NAME native_effect_raster_${shard} COMMAND engine_suite_tests effect_raster_tests --shard ${shard}/4)
    set_tests_properties(native_effect_raster_${shard} PROPERTIES WORKING_DIRECTORY "${_er_dir}" LABELS slow COST 120 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  foreach(shard RANGE 1 6)
    add_test(NAME native_attack_data_${shard} COMMAND engine_suite_tests attack_data_tests --shard ${shard}/6 -o -,txt -o attack-data-report-${shard}.txt,txt)
    set_tests_properties(native_attack_data_${shard} PROPERTIES LABELS slow COST 225 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  add_test(NAME native_weapon_types COMMAND ui_suite_tests weapon_types_tests -platform offscreen)
  foreach(shard RANGE 1 6)
    set(_sw_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/scene-shard-${shard}")
    file(MAKE_DIRECTORY "${_sw_dir}/native/build")
    add_test(NAME native_scene_workspace_${shard} COMMAND ui_suite_tests scene_workspace_tests --shard ${shard}/6 -platform offscreen -o "${CMAKE_CURRENT_BINARY_DIR}/scene-workspace-tests-${shard}.txt,txt")
    set_tests_properties(native_scene_workspace_${shard} PROPERTIES
      WORKING_DIRECTORY "${_sw_dir}"
      ENVIRONMENT "LORDLY_SCENE_TEST_OUTPUT=${_sw_dir}/out;QTEST_FUNCTION_TIMEOUT=900000"
      LABELS slow COST 160)
  endforeach()
  foreach(shard RANGE 1 2)
    add_test(NAME native_story_authoring_${shard} COMMAND ui_suite_tests story_authoring_tests --shard ${shard}/2 -platform offscreen)
    set_tests_properties(native_story_authoring_${shard} PROPERTIES LABELS slow COST 75 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  foreach(scale IN ITEMS 1.25 1.5)
    add_test(NAME native_shell_${scale} COMMAND ui_suite_tests ShellNavigationTests -platform offscreen)
    set_tests_properties(native_shell_${scale} PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=${scale}" LABELS slow COST 40)
  endforeach()
  foreach(shard RANGE 1 16)
    set(_ui_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/ui-shard-${shard}")
    file(MAKE_DIRECTORY "${_ui_dir}/native/build")
    add_test(NAME desktop_editing_${shard} COMMAND ui_suite_tests ui_tests --shard ${shard}/16 --exclude testingColdBoot -platform offscreen -o "${CMAKE_CURRENT_BINARY_DIR}/ui-test-report-${shard}.txt,txt")
    set_tests_properties(desktop_editing_${shard} PROPERTIES
      WORKING_DIRECTORY "${_ui_dir}"
      ENVIRONMENT "LORDLY_TEST_SCREENSHOT=${_ui_dir}/workspace.png;QTEST_FUNCTION_TIMEOUT=600000"
      LABELS slow COST 200)
  endforeach()
  set(_p64_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/ui-project64")
  file(MAKE_DIRECTORY "${_p64_dir}/native/build")
  add_test(NAME desktop_editing_project64 COMMAND ui_suite_tests ui_tests testingColdBoot -platform offscreen -o "${CMAKE_CURRENT_BINARY_DIR}/ui-test-report-project64.txt,txt")
  set_tests_properties(desktop_editing_project64 PROPERTIES
    WORKING_DIRECTORY "${_p64_dir}"
    ENVIRONMENT "LORDLY_TEST_SCREENSHOT=${_p64_dir}/workspace.png"
    LABELS slow COST 20 RESOURCE_LOCK project64)
  add_test(NAME automatic_class_requirements COMMAND ui_suite_tests automatic_promotion_tests -platform offscreen)
  foreach(shard RANGE 1 2)
    set(_aud_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/audio-shard-${shard}")
    file(MAKE_DIRECTORY "${_aud_dir}")
    add_test(NAME native_audio_cues_${shard} COMMAND ui_suite_tests audio_cues_tests --shard ${shard}/2 -platform offscreen)
    set_tests_properties(native_audio_cues_${shard} PROPERTIES
      ENVIRONMENT "LORDLY_AUDIO_TEST_OUTPUT=${_aud_dir};QTEST_FUNCTION_TIMEOUT=600000"
      LABELS slow COST 60)
  endforeach()
  foreach(shard RANGE 1 2)
    set(_mv_dir "${CMAKE_CURRENT_BINARY_DIR}/test-outputs/movement-shard-${shard}")
    file(MAKE_DIRECTORY "${_mv_dir}")
    add_test(NAME native_movement_types_${shard} COMMAND ui_suite_tests movement_types_tests --shard ${shard}/2 -platform offscreen)
    set_tests_properties(native_movement_types_${shard} PROPERTIES
      ENVIRONMENT "LORDLY_MOVEMENT_TEST_OUTPUT=${_mv_dir};QTEST_FUNCTION_TIMEOUT=600000"
      LABELS slow COST 170)
  endforeach()
  foreach(shard RANGE 1 4)
    add_test(NAME native_agent_cli_${shard} COMMAND ui_suite_tests agent_cli_tests --shard ${shard}/4 -platform offscreen -o -,txt -o "agent-cli-test-report-${shard}.txt,txt")
    set_tests_properties(native_agent_cli_${shard} PROPERTIES LABELS slow COST 65 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  endforeach()
  # Classify unsharded tests into fast (<=25s even with N64 toolchain active) vs slow
  # so `build.ps1 -FastTests` finishes in ~20 to 30 seconds in parallel.
  set_tests_properties(
    native_recovery native_route_preview native_background_edit native_artwork_dither
    native_agent_routine_check native_pose_banks native_combat_artwork
    native_sprite_library native_sprite_video native_actor_runtime native_graphics_math
    native_resource_runtime native_presentation_runtime native_stage_props
    native_sprite_runtime native_sprites native_backgrounds native_scene_import
    native_event_helper_names native_event_simulator native_mission_battlefield_tests
    native_retail_event_gate_tests native_entry_conditions native_event_flag_links
    native_event_context native_event_tree native_export_plan native_table_transfer
    PROPERTIES LABELS fast)
  set_tests_properties(
    native_change_report native_animation_descriptors native_consumable_tree
    native_direct_descriptors native_animation_overrides
    native_avatar_artwork native_body_art native_dialogue_runtime native_scene_runtime
    native_battlefield_clone_tests native_mission_program_capacity_tests
    native_event_values native_directors
    native_maps native_images native_compilation_cache
    native_weapon_types automatic_class_requirements
    PROPERTIES LABELS slow COST 85 ENVIRONMENT "QTEST_FUNCTION_TIMEOUT=600000")
  find_program(NODE_EXECUTABLE node)
  if(NODE_EXECUTABLE)
    add_test(NAME event_register_labels COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/event-register-labels.cjs")
    add_test(NAME runtime_ownership COMMAND "${NODE_EXECUTABLE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/tools/tests/runtime-ownership.test.cjs")
    add_test(NAME decomp_intake COMMAND "${NODE_EXECUTABLE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/tools/tests/decomp-evidence.test.cjs")
    add_test(NAME class_menu_mips COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/class_menu_mips.cjs")
    add_test(NAME animation_override_sources COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/animation-override-source.cjs")
    add_test(NAME original_save_codec COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/save-codec-mips.cjs")
    set_tests_properties(original_save_codec PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME save_consumable_bag_mips COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/save-consumable-bag-mips.cjs")
    set_tests_properties(save_consumable_bag_mips PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME lha_encoding_compatibility COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/lha-encoding-compatibility.cjs" "${CMAKE_CURRENT_BINARY_DIR}/lha-encoding.json")
    add_test(NAME eset_framing_compatibility COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/eset-framing-compatibility.cjs" "${CMAKE_CURRENT_BINARY_DIR}/eset-framing.json" --require-rom)
    add_test(NAME scenario_resource_mips COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/scenario-resources-mips.cjs" "${CMAKE_CURRENT_BINARY_DIR}/scenario-resources.json" --require-rom)
    set_tests_properties(scenario_resource_mips PROPERTIES DEPENDS "${_engine_contract_shards}" SKIP_RETURN_CODE 77)
    add_test(NAME world_resource_mips COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/world-resources-mips.cjs" "${CMAKE_CURRENT_BINARY_DIR}/world-resources.json" --require-rom)
    set_tests_properties(world_resource_mips PROPERTIES DEPENDS "${_engine_contract_shards}" SKIP_RETURN_CODE 77)
    set_tests_properties(lha_encoding_compatibility eset_framing_compatibility PROPERTIES DEPENDS "${_engine_contract_shards}")
    set_tests_properties(eset_framing_compatibility PROPERTIES SKIP_RETURN_CODE 77)
    set_tests_properties(
      event_register_labels runtime_ownership decomp_intake
      animation_override_sources
      PROPERTIES LABELS fast)
    set_tests_properties(
      class_menu_mips original_save_codec save_consumable_bag_mips
      lha_encoding_compatibility eset_framing_compatibility scenario_resource_mips world_resource_mips
      PROPERTIES LABELS slow COST 50)
  endif()
  find_program(PYTHON_EXECUTABLE NAMES python3 python)
  if(PYTHON_EXECUTABLE)
    add_test(NAME ares_live_smoke
      COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/ares_verify/ares_verify.py"
        --skip-if-unconfigured
        --cli "$<TARGET_FILE:LordlyCaliber-cli>"
        --tier smoke
        --port 9159)
    set_tests_properties(ares_live_smoke PROPERTIES LABELS "slow;ares" COST 90 SKIP_RETURN_CODE 77)
  endif()
endif()

lordly_embed_engine_files(game/director/events.json)
target_sources(lordly_engine PRIVATE engine/event_semantics.cpp)
lordly_embed_engine_files(game/director/event-semantics.json)

# Shared squad authoring and the in-place scenario member constructor.
target_sources(lordly_engine PRIVATE engine/scenario_member_runtime.cpp rebuild/scenario_members.cpp)
lordly_embed_engine_files(game/scenarios/squad-member.c game/scenarios/squad-member.json)




lordly_embed_engine_files(game/tools/chaos-call.json game/tools/chaos-task.c
  game/encounters/persuasion-lookup.c
  game/accepted/owners.json)

target_sources(lordly_engine PRIVATE rebuild/encounter_owners.cpp)

# Campaign map route extension and ROM artwork.
target_sources(lordly_engine PRIVATE engine/campaign_runtime.cpp rebuild/campaign.cpp)
lordly_embed_engine_files(game/campaign/roads.c game/campaign/road-flags.c game/campaign/road-get.c game/campaign/flag-owners.json game/campaign/owners.json)

target_sources(lordly_ui PRIVATE app/custom_content.cpp)

file(GLOB movement_c_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game/movement/*")
lordly_embed_engine_files(${movement_c_sources} game/scenarios/enemy-capacity.h)


list(REMOVE_DUPLICATES lordly_engine_embedded_files)
set(lordly_engine_qrc_lines "<RCC><qresource prefix=\"/\">")
foreach(embedded_file IN LISTS lordly_engine_embedded_files)
  if(IS_ABSOLUTE "${embedded_file}")
    file(RELATIVE_PATH embedded_alias "${CMAKE_CURRENT_SOURCE_DIR}" "${embedded_file}")
    set(embedded_abs "${embedded_file}")
  else()
    set(embedded_alias "${embedded_file}")
    set(embedded_abs "${CMAKE_CURRENT_SOURCE_DIR}/${embedded_file}")
  endif()
  list(APPEND lordly_engine_qrc_lines "  <file alias=\"${embedded_alias}\">${embedded_abs}</file>")
endforeach()
list(APPEND lordly_engine_qrc_lines "</qresource></RCC>\n")
string(JOIN "\n" lordly_engine_qrc_content ${lordly_engine_qrc_lines})
set(lordly_engine_qrc "${CMAKE_CURRENT_BINARY_DIR}/lordly_engine_sources.qrc")
set(lordly_engine_qrc_existing "")
if(EXISTS "${lordly_engine_qrc}")
  file(READ "${lordly_engine_qrc}" lordly_engine_qrc_existing)
endif()
if(NOT lordly_engine_qrc_existing STREQUAL lordly_engine_qrc_content)
  file(WRITE "${lordly_engine_qrc}" "${lordly_engine_qrc_content}")
endif()
qt_add_resources(lordly_engine_qrc_srcs "${lordly_engine_qrc}")
add_library(lordly_engine_sources_obj OBJECT ${lordly_engine_qrc_srcs})
set_target_properties(lordly_engine_sources_obj PROPERTIES AUTOMOC OFF AUTORCC OFF)
target_link_libraries(lordly_engine_sources_obj PRIVATE Qt6::Core)
foreach(lordly_res_consumer IN ITEMS LordlyCaliber LordlyCaliber-cli calibrate_map_images)
  target_sources(${lordly_res_consumer} PRIVATE $<TARGET_OBJECTS:lordly_engine_sources_obj>)
endforeach()
if(BUILD_TESTING)
  foreach(lordly_test_consumer IN ITEMS recovery_tests engine_suite_tests ui_suite_tests)
    target_sources(${lordly_test_consumer} PRIVATE $<TARGET_OBJECTS:lordly_engine_sources_obj>)
  endforeach()
endif()
