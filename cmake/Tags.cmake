target_link_libraries(halo2_cache PRIVATE halo2_snapshot_storage)
# The shared tag module is linked into every cache consumer and the engine.
target_sources(halo2_cache PRIVATE
    src/tags/types.cpp
    src/tags/binary.cpp
    src/tags/directory.cpp
    src/tags/native_directory.cpp
    src/tags/system.cpp)
add_executable(inspect_tags tools/inspect_tags.cpp)
target_link_libraries(inspect_tags PRIVATE halo2_cache)
if(BUILD_TESTING)
    add_executable(generate_native_tu15_operands tools/generate_native_tu15_operands.cpp)
    target_link_libraries(generate_native_tu15_operands PRIVATE halo2_cache)
    add_executable(native_tu15_operand_tests tests/native_tu15_operand_tests.cpp)
    target_link_libraries(native_tu15_operand_tests PRIVATE halo2_cache)
    add_test(NAME native_tu15_operands_without_executable COMMAND native_tu15_operand_tests)
    add_test(NAME native_tu15_operands_reference COMMAND native_tu15_operand_tests
        "/home/eric/.local/share/halo2-native/imports/halo2-dlc-927a4b262a57/Halo 2 DLC/content/u5English/default.xbe")
    set_tests_properties(native_tu15_operands_reference PROPERTIES SKIP_RETURN_CODE 77)
    find_program(HALO2_OPERAND_SCHEMA_CLANG NAMES clang++)
    if(HALO2_OPERAND_SCHEMA_CLANG)
        add_test(NAME native_tu15_operand_schema COMMAND ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_native_tu15_operand_schema.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}" --compiler "${HALO2_OPERAND_SCHEMA_CLANG}" --check)
    endif()
    add_executable(multiplayer_snapshot_check_tests tests/multiplayer_snapshot_check_tests.cpp)
    target_link_libraries(multiplayer_snapshot_check_tests PRIVATE halo2_systems)
    add_test(NAME native_multiplayer_snapshot_checks COMMAND multiplayer_snapshot_check_tests)
    add_executable(cache_file_snapshot_tests tests/cache_file_snapshot_tests.cpp)
    target_link_libraries(cache_file_snapshot_tests PRIVATE halo2_snapshot_storage)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_definitions(cache_file_snapshot_tests PRIVATE HALO2_SNAPSHOT_WRITEBACK_TEST=1)
        target_link_options(cache_file_snapshot_tests PRIVATE "LINKER:--wrap=sync_file_range" "LINKER:--wrap=fdatasync")
    endif()
    add_test(NAME cache_file_snapshot COMMAND cache_file_snapshot_tests)
    set_tests_properties(cache_file_snapshot PROPERTIES SKIP_RETURN_CODE 77)
    add_executable(native_footstep_position_tests tests/native_footstep_position_tests.cpp)
    target_link_libraries(native_footstep_position_tests PRIVATE halo2_systems)
    add_test(NAME native_footstep_position COMMAND native_footstep_position_tests)
    add_executable(scene_capsule_contact_tests tests/scene_capsule_contact_tests.cpp)
    target_link_libraries(scene_capsule_contact_tests PRIVATE halo2_systems)
    add_test(NAME native_scene_capsule_contacts COMMAND scene_capsule_contact_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/disc/maps/headlong.map"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03")
    set_tests_properties(native_scene_capsule_contacts PROPERTIES SKIP_RETURN_CODE 77)
    add_executable(tag_vehicle_template_tests tests/tag_vehicle_template_tests.cpp)
    target_link_libraries(tag_vehicle_template_tests PRIVATE halo2_systems)
    add_test(NAME tag_vehicle_template_original_assets COMMAND tag_vehicle_template_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/disc/maps")
    set_tests_properties(tag_vehicle_template_original_assets PROPERTIES SKIP_RETURN_CODE 77)
    add_executable(tag_object_prediction_tests tests/tag_object_prediction_tests.cpp)
    target_link_libraries(tag_object_prediction_tests PRIVATE halo2_systems)
    add_test(NAME tag_object_prediction_original_assets COMMAND tag_object_prediction_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/disc/maps"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/object_prediction_resources.tsv")
    set_tests_properties(tag_object_prediction_original_assets PROPERTIES SKIP_RETURN_CODE 77)
    # Explicit live verification target; run manually with original files and
    # a display. It drives SDL inputs through complete rendered matches.
    add_executable(tag_gameplay_match_tests tests/tag_gameplay_match_tests.cpp src/gameplay/multiplayer/multiplayer_runtime.cpp)
    target_link_libraries(tag_gameplay_match_tests PRIVATE halo2_renderer SDL2::SDL2 Vulkan::Vulkan halo2_glm)
    target_compile_definitions(tag_gameplay_match_tests PRIVATE HALO2_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders")
    add_dependencies(tag_gameplay_match_tests halo2_shaders)
    # Separate host/client processes exercise each rendered tag world.
    add_executable(tag_network_match_tests tests/tag_network_match_tests.cpp src/gameplay/multiplayer/multiplayer_runtime.cpp)
    target_link_libraries(tag_network_match_tests PRIVATE halo2_renderer SDL2::SDL2 Vulkan::Vulkan halo2_glm)
    target_compile_definitions(tag_network_match_tests PRIVATE HALO2_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders")
    add_dependencies(tag_network_match_tests halo2_shaders)
    # Manual guarded simulation: one real tag world and lightweight UDP peers.
    # This does not start SDL devices or prove presentation/live-match parity.
    add_executable(tag_multiplayer_simulation_tests tests/tag_multiplayer_simulation_tests.cpp)
    target_link_libraries(tag_multiplayer_simulation_tests PRIVATE halo2_systems)
    add_executable(tag_campaign_simulation_tests tests/tag_campaign_simulation_tests.cpp)
    target_link_libraries(tag_campaign_simulation_tests PRIVATE halo2_renderer)
    add_executable(tag_campaign_residency_tests tests/tag_campaign_residency_tests.cpp)
    target_link_libraries(tag_campaign_residency_tests PRIVATE halo2_systems)
    add_executable(tag_campaign_definition_tests tests/tag_campaign_definition_tests.cpp)
    target_link_libraries(tag_campaign_definition_tests PRIVATE halo2_systems)
    add_executable(tag_campaign_encounter_tests tests/tag_campaign_encounter_tests.cpp)
    target_link_libraries(tag_campaign_encounter_tests PRIVATE halo2_systems)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_library(tag_campaign_runtime_entry OBJECT src/app/main.cpp src/app/steam_workshop.cpp)
        target_link_libraries(tag_campaign_runtime_entry PRIVATE halo2_renderer)
        target_compile_definitions(tag_campaign_runtime_entry PRIVATE main=tag_campaign_runtime_entry
            HALO2_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders")
        add_executable(tag_campaign_gameplay_tests tests/tag_campaign_gameplay_tests.cpp
            src/ui/frontend.cpp src/gameplay/multiplayer/multiplayer_runtime.cpp $<TARGET_OBJECTS:tag_campaign_runtime_entry>)
        target_link_libraries(tag_campaign_gameplay_tests PRIVATE halo2_renderer)
        target_compile_definitions(tag_campaign_gameplay_tests PRIVATE HALO2_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders")
        target_link_options(tag_campaign_gameplay_tests PRIVATE
            "-Wl,--wrap=_ZN5halo210Simulation4stepERKNS_8ControlsE" "-Wl,--wrap=SDL_CreateWindow")
        add_dependencies(tag_campaign_gameplay_tests halo2_shaders)
        if(HALO2_MCC_MULTIPLAYER_ENGINE_MAP AND EXISTS "${HALO2_TU15_GAMEPLAY_XBE}")
            get_filename_component(campaign_menu_mcc_maps "${HALO2_MCC_MULTIPLAYER_ENGINE_MAP}" DIRECTORY)
            if(EXISTS "${campaign_menu_mcc_maps}/07b_forerunnership.map")
                add_executable(campaign_bsp_menu_recovery_tests tests/campaign_bsp_menu_recovery_tests.cpp
                    src/ui/frontend.cpp src/gameplay/multiplayer/multiplayer_runtime.cpp
                    $<TARGET_OBJECTS:tag_campaign_runtime_entry>)
                target_link_libraries(campaign_bsp_menu_recovery_tests PRIVATE halo2_renderer)
                target_compile_definitions(campaign_bsp_menu_recovery_tests PRIVATE HALO2_TEST_CAMPAIGN_BSP_DELIVERY_WRAP
                    HALO2_SHADER_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders")
                target_link_options(campaign_bsp_menu_recovery_tests PRIVATE
                    "LINKER:--wrap=_ZN5halo210Simulation4stepERKNS_8ControlsE"
                    "LINKER:--wrap=_ZN5halo212run_frontendERKNS_15FrontendOptionsE"
                    "LINKER:--wrap=_ZN5halo237source_deliver_runtime_cache_bsp_tu15ERNS_19SourceRuntimeMemoryERKNS_26SourceRuntimeCacheBspImageENS_29SourceRuntimeNativeCacheRangeERKSt8functionIFbvEE")
                add_dependencies(campaign_bsp_menu_recovery_tests halo2_shaders)
                set(campaign_menu_tag_activation_argument)
                if((NOT DEFINED HALO2_SPECIALIZE_NATIVE_OPERANDS OR HALO2_SPECIALIZE_NATIVE_OPERANDS) AND
                    EXISTS "${campaign_menu_mcc_maps}/../../native-operands/tu15-cache-signing.bin")
                    set(campaign_menu_tag_activation_argument --require-native-tag-activation)
                endif()
                add_test(NAME campaign_rendered_bsp_menu_recovery_tu15 COMMAND campaign_bsp_menu_recovery_tests
                    "${campaign_menu_mcc_maps}/07b_forerunnership.map" "${campaign_menu_mcc_maps}" "${HALO2_TU15_GAMEPLAY_XBE}"
                    ${campaign_menu_tag_activation_argument})
                add_test(NAME campaign_native_bsp_checkpoint_roundtrip_tu15 COMMAND campaign_bsp_menu_recovery_tests
                    "${campaign_menu_mcc_maps}/07b_forerunnership.map" "${campaign_menu_mcc_maps}" "${HALO2_TU15_GAMEPLAY_XBE}"
                    ${campaign_menu_tag_activation_argument} --verify-bsp-roundtrip)
                add_test(NAME campaign_native_save_safety_tu15 COMMAND campaign_bsp_menu_recovery_tests
                    "${campaign_menu_mcc_maps}/07b_forerunnership.map" "${campaign_menu_mcc_maps}" "${HALO2_TU15_GAMEPLAY_XBE}"
                    ${campaign_menu_tag_activation_argument} --verify-save-safety)
                add_test(NAME campaign_native_cinematic_clone_tu15 COMMAND campaign_bsp_menu_recovery_tests
                    "${campaign_menu_mcc_maps}/07b_forerunnership.map" "${campaign_menu_mcc_maps}" "${HALO2_TU15_GAMEPLAY_XBE}"
                    ${campaign_menu_tag_activation_argument} --verify-cinematic-clone)
                set_tests_properties(campaign_rendered_bsp_menu_recovery_tu15 campaign_native_bsp_checkpoint_roundtrip_tu15
                    campaign_native_save_safety_tu15 campaign_native_cinematic_clone_tu15 PROPERTIES
                    TIMEOUT 240 SKIP_RETURN_CODE 77)
            endif()
        endif()
    endif()
    add_test(NAME tag_system_engine_access COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_engine_tag_access.py" "${CMAKE_CURRENT_SOURCE_DIR}")
    add_executable(tag_system_tests tests/tag_system_tests.cpp)
    target_link_libraries(tag_system_tests PRIVATE halo2_cache)
    add_test(NAME tag_system_contract COMMAND tag_system_tests)
    add_executable(tag_owner_index_tests tests/tag_owner_index_tests.cpp)
    target_link_libraries(tag_owner_index_tests PRIVATE halo2_cache)
    add_test(NAME tag_owner_index_contract COMMAND tag_owner_index_tests)
    add_executable(native_tag_directory_tests tests/native_tag_directory_tests.cpp
        src/tags/native_directory.cpp)
    target_include_directories(native_tag_directory_tests PRIVATE include)
    add_test(NAME native_tag_directory_capacity COMMAND native_tag_directory_tests)
    set_tests_properties(native_tag_directory_capacity PROPERTIES TIMEOUT 20)
    add_executable(tag_system_asset_tests tests/tag_system_asset_tests.cpp)
    target_link_libraries(tag_system_asset_tests PRIVATE halo2_cache)
    add_test(NAME tag_system_original_assets COMMAND tag_system_asset_tests
        "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(tag_system_original_assets PROPERTIES SKIP_RETURN_CODE 77)
    add_executable(tag_system_oracle_tests tests/tag_system_oracle_tests.cpp)
    target_link_libraries(tag_system_oracle_tests PRIVATE halo2_cache)
    add_test(NAME tag_system_retail_oracle COMMAND tag_system_oracle_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tag_system_retail.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(tag_system_retail_oracle PROPERTIES SKIP_RETURN_CODE 77)
endif()
