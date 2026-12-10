include("${CMAKE_CURRENT_LIST_DIR}/NativeTu15DataArrayIteration.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/NativeTu15Crc32.cmake")

set(campaign_native_ai_save_safety_sources
    src/campaign/ai/native_campaign_ai_save_safety_tu15.cpp
    src/campaign/ai/native_campaign_ai_save_actor_frame_tu15.cpp
    src/campaign/ai/native_campaign_ai_save_timer_tu15.cpp
    src/campaign/ai/native_campaign_save_projectile_tu15.cpp
    src/campaign/ai/native_campaign_save_item_tu15.cpp
    src/campaign/ai/native_campaign_save_effect_entry_tu15.cpp
    src/campaign/ai/native_campaign_save_effect_loop_tu15.cpp
    src/campaign/ai/native_campaign_save_unit_state_tu15.cpp
    src/campaign/ai/native_campaign_save_player_ready_tu15.cpp
    src/campaign/ai/native_campaign_save_player_unit_tu15.cpp
    src/campaign/ai/native_campaign_save_state_flags_tu15.cpp
    src/campaign/ai/native_campaign_save_biped_motion_tu15.cpp
    src/campaign/ai/native_campaign_save_biped_records_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_allocate_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_copy_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_file_publish_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_locations_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_prepare_physics_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_prepare_profiles_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_resource_pump_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_staging_release_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_staging_sweep_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_write_progress_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_write_request_tu15.cpp
    src/campaign/ai/native_campaign_checkpoint_writer_tu15.cpp)
add_library(halo2_native_campaign_save_safety_tu15 STATIC ${campaign_native_ai_save_safety_sources})
target_include_directories(halo2_native_campaign_save_safety_tu15 PUBLIC include PRIVATE src)
target_compile_features(halo2_native_campaign_save_safety_tu15 PUBLIC cxx_std_20)
set_target_properties(halo2_native_campaign_save_safety_tu15 PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(halo2_native_campaign_save_safety_tu15 PRIVATE halo2_native_tu15_data_array_delete halo2_native_raw_allocator)
target_link_libraries(halo2_physics_world_runtime PRIVATE halo2_native_campaign_save_safety_tu15)
target_sources(halo2_physics_world_runtime PRIVATE
    src/campaign/ai/native_campaign_checkpoint_bookkeeping_tu15.cpp
    src/campaign/ai/native_campaign_save_controller_tu15.cpp
    src/campaign/ai/native_campaign_save_notice_locale_tu15.cpp
    src/campaign/ai/native_campaign_save_pending_tu15.cpp
    src/campaign/ai/native_campaign_save_player_heal_tu15.cpp
    src/campaign/ai/native_campaign_save_request_tu15.cpp
    src/campaign/ai/native_campaign_save_timer_lifecycle_tu15.cpp
    src/campaign/ai/native_campaign_save_timestamp_tu15.cpp
    src/campaign/scripting/native_campaign_hs_save_control_tu15.cpp
    src/campaign/scripting/native_campaign_hs_save_evaluator_tu15.cpp
    src/campaign/scripting/native_campaign_hs_boolean_publish_tu15.cpp)
target_link_libraries(halo2_physics_world_runtime PRIVATE halo2_native_tu15_crc32)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${campaign_native_ai_save_safety_sources} PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off;-frounding-math")
    set_source_files_properties(
        src/campaign/ai/native_campaign_save_controller_tu15.cpp
        src/campaign/ai/native_campaign_save_pending_tu15.cpp
        src/campaign/ai/native_campaign_save_player_heal_tu15.cpp
        PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off;-frounding-math")
endif()
