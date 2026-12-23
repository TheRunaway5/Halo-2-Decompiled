# Complete source bodies and the real GPU consumer are available to their
# retained owners. Ordinary scheduling still requires its bitmap publication
# and parent/view owner; adding bodies does not synthesize a visible request.
include(cmake/VulkanLensRetirementObserver.cmake)
target_sources(halo2_physics_world_runtime PRIVATE src/rendering/effects/source_lens_draw_tu15_generated.cpp)
target_sources(halo2_renderer PRIVATE src/rendering/effects/source_lens_draw_geometry_tu15.cpp src/rendering/effects/source_lens_draw_gpu.cpp src/rendering/effects/source_lens_draw_frame_tu15.cpp src/rendering/effects/source_lens_cpu_cache_tu15.cpp src/rendering/effects/source_lens_presentation_handoff_tu15.cpp src/rendering/effects/native_lens_presentation_tu15.cpp)
if(MSVC)
    set_property(SOURCE src/rendering/effects/source_lens_draw_frame_tu15.cpp src/rendering/effects/source_lens_cpu_cache_tu15.cpp
        APPEND PROPERTY COMPILE_OPTIONS /fp:strict)
else()
    set_property(SOURCE src/rendering/effects/source_lens_draw_frame_tu15.cpp src/rendering/effects/source_lens_cpu_cache_tu15.cpp
        APPEND PROPERTY COMPILE_OPTIONS -ffp-contract=off)
endif()
add_library(halo2_mcc_lens_bitmap_layout STATIC src/rendering/effects/mcc_lens_bitmap_layout.cpp)
target_include_directories(halo2_mcc_lens_bitmap_layout PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(halo2_renderer PRIVATE halo2_mcc_lens_bitmap_layout)
set(lens_draw_shaders)
foreach(shader source_lens_draw.vert source_lens_draw.frag)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader}.spv")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
        COMMAND "${GLSLANG_VALIDATOR}" -V -I${CMAKE_CURRENT_SOURCE_DIR}/shaders
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}" -o "${output}"
        DEPENDS "shaders/${shader}" shaders/source_lens_program.glsl shaders/combiner.glsl shaders/particle_depth.glsl VERBATIM)
    list(APPEND lens_draw_shaders "${output}")
endforeach()
add_custom_target(source_lens_draw_shaders DEPENDS ${lens_draw_shaders})
add_dependencies(halo2_renderer source_lens_draw_shaders)
if(BUILD_TESTING)
    add_executable(source_map_effect_lens_tu15_tests EXCLUDE_FROM_ALL tests/source_map_effect_lens_tu15_tests.cpp)
    target_link_libraries(source_map_effect_lens_tu15_tests PRIVATE halo2_systems)
    set(HALO2_MCC_SCENERY_EFFECT_MAP "" CACHE FILEPATH "Prepared MCC Elongation for actual source scenery/UDP lens validation")
    add_test(NAME source_map_effect_lens_tu15 COMMAND source_map_effect_lens_tu15_tests
        "${HALO2_MCC_SCENERY_EFFECT_MAP}" "${CMAKE_CURRENT_BINARY_DIR}/map-effect-lens.json")
    set_tests_properties(source_map_effect_lens_tu15 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180 RUN_SERIAL TRUE)
    add_executable(source_light_lens_tu15_tests EXCLUDE_FROM_ALL tests/source_light_lens_tu15_tests.cpp)
    target_link_libraries(source_light_lens_tu15_tests PRIVATE halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_light_lens_requests COMMAND source_light_lens_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/light_lens_tu15.json")
    add_executable(source_effect_replica_render_tu15_tests EXCLUDE_FROM_ALL tests/source_effect_replica_render_tu15_tests.cpp)
    target_link_libraries(source_effect_replica_render_tu15_tests PRIVATE halo2_systems)
    add_test(NAME original_tu15_effect_part_lens_requests COMMAND source_effect_replica_render_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/effect_part_lens_tu15.json")
    add_executable(native_lens_presentation_tu15_tests tests/native_lens_presentation_tu15_tests.cpp)
    target_link_libraries(native_lens_presentation_tu15_tests PRIVATE halo2_renderer halo2_systems nlohmann_json::nlohmann_json)
    set(HALO2_MCC_NATIVE_LENS_MAP "" CACHE FILEPATH "Owned prepared MCC map for replica lens GPU validation")
    add_test(NAME source_native_lens_presentation_tu15 COMMAND native_lens_presentation_tu15_tests
        "${HALO2_MCC_NATIVE_LENS_MAP}" "${CMAKE_CURRENT_BINARY_DIR}/native-lens-presentation.json")
    set_tests_properties(source_native_lens_presentation_tu15 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180 RUN_SERIAL TRUE)
    add_executable(lens_draw_handoff_tu15_tests tests/lens_draw_handoff_tu15_tests.cpp)
    halo2_observe_vulkan_lens_retirement(lens_draw_handoff_tu15_tests)
    target_link_libraries(lens_draw_handoff_tu15_tests PRIVATE halo2_renderer halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_lens_draw_handoff COMMAND lens_draw_handoff_tu15_tests
        "${HALO2_TU15_GAMEPLAY_XBE}" "${HALO2_TEST_ASSET_SOURCE_ROOT}/assets/disc/maps/lockout.map"
        "${CMAKE_CURRENT_BINARY_DIR}/lens-draw-handoff.json")
    set_tests_properties(original_tu15_lens_draw_handoff PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RUN_SERIAL TRUE)
    add_executable(mcc_lens_bitmap_layout_tests tests/mcc_lens_bitmap_layout_tests.cpp)
    target_link_libraries(mcc_lens_bitmap_layout_tests PRIVATE halo2_cache halo2_mcc_lens_bitmap_layout)
    add_test(NAME mcc_lens_bitmap_layout_contract COMMAND mcc_lens_bitmap_layout_tests)
    set(HALO2_MCC_LENS_BITMAP_DONOR "" CACHE FILEPATH "Optional owned MCC map for lens bitmap layout validation")
    add_test(NAME mcc_lens_bitmap_layout_mcc_only COMMAND mcc_lens_bitmap_layout_tests
        "${HALO2_MCC_LENS_BITMAP_DONOR}")
    set_tests_properties(mcc_lens_bitmap_layout_mcc_only PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
    add_executable(lens_draw_gpu_tests tests/lens_draw_gpu_tests.cpp)
    target_link_libraries(lens_draw_gpu_tests PRIVATE halo2_renderer halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_lens_draw_gpu COMMAND lens_draw_gpu_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_geometry_tu15_hardware.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/disc/maps/headlong.map"
        "${CMAKE_CURRENT_BINARY_DIR}/lens-draw-gpu-validation"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_callback_tu15_hardware.json")
    set_tests_properties(original_tu15_lens_draw_gpu PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)
    add_executable(lens_draw_tu15_tests tests/lens_draw_tu15_tests.cpp)
    target_link_libraries(lens_draw_tu15_tests PRIVATE halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_lens_draw_geometry COMMAND lens_draw_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_geometry_tu15_hardware.json")
    set_tests_properties(original_tu15_lens_draw_geometry PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    add_test(NAME original_tu15_lens_draw_callbacks COMMAND lens_draw_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_callback_tu15_hardware.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/vehicle-motion-math-20261011/correspondence-verified/report.json")
    set_tests_properties(original_tu15_lens_draw_callbacks PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    add_test(NAME original_tu15_lens_draw_setup COMMAND lens_draw_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_setup_tu15_hardware.json")
    set_tests_properties(original_tu15_lens_draw_setup PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    add_test(NAME original_tu15_lens_parent_gate COMMAND lens_draw_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_gate_tu15_hardware.json")
    set_tests_properties(original_tu15_lens_parent_gate PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

# Campaign authored halo-destruction request, bitmap preparation and camera handoff.
if(BUILD_TESTING)
    add_executable(campaign_lens_tu15_tests tests/campaign_lens_tu15_tests.cpp)
    target_link_libraries(campaign_lens_tu15_tests PRIVATE halo2_renderer halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME source_campaign_lens_camera_tu15 COMMAND campaign_lens_tu15_tests --camera)
    add_test(NAME original_campaign_lens_request_tu15 COMMAND campaign_lens_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign_lens_tu15.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/disc/maps/00a_introduction.map")
    set_tests_properties(original_campaign_lens_request_tu15 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

# Sparse MCC lens CPU-cache contract and source-fixture controls.
if(BUILD_TESTING)
    add_executable(lens_cpu_cache_tu15_tests tests/lens_cpu_cache_tu15_tests.cpp)
    target_include_directories(lens_cpu_cache_tu15_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(lens_cpu_cache_tu15_tests PRIVATE halo2_renderer halo2_systems)
    add_test(NAME source_lens_cpu_cache_tu15_contract COMMAND lens_cpu_cache_tu15_tests)
    add_executable(lens_sparse_cache_tu15_tests tests/lens_sparse_cache_tu15_tests.cpp)
    target_include_directories(lens_sparse_cache_tu15_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(lens_sparse_cache_tu15_tests PRIVATE halo2_renderer halo2_systems nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_lens_sparse_setup COMMAND lens_sparse_cache_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_setup_tu15_hardware.json")
    add_test(NAME original_tu15_lens_sparse_callbacks COMMAND lens_sparse_cache_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_callback_tu15_hardware.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/vehicle-motion-math-20261011/correspondence-verified/report.json")
    add_test(NAME original_tu15_lens_sparse_unknown_coordinate COMMAND lens_sparse_cache_tu15_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/lens_draw_callback_tu15_hardware.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/vehicle-motion-math-20261011/correspondence-verified/report.json")
    set_tests_properties(original_tu15_lens_sparse_setup original_tu15_lens_sparse_callbacks
        original_tu15_lens_sparse_unknown_coordinate PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    set_tests_properties(original_tu15_lens_sparse_unknown_coordinate PROPERTIES
        ENVIRONMENT "HALO2_LENS_REJECT_COORDINATE_ONE=1")
endif()
