# Compose vehicle state construction, class motion and verified helper owners.
# Remaining solver, animation, activation and CRT owners stay explicit.
include(cmake/NativeOperandSpecialization.cmake)

add_library(halo2_physics_vehicle_motion STATIC src/physics/vehicles/physics_vehicle_motion_generated.cpp)
target_include_directories(halo2_physics_vehicle_motion PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(halo2_physics_vehicle_motion PUBLIC cxx_std_20)
target_link_libraries(halo2_physics_vehicle_motion PUBLIC halo2_physics_vehicle_update)
if(MSVC)
    target_compile_options(halo2_physics_vehicle_motion PRIVATE /fp:strict)
else()
    target_compile_options(halo2_physics_vehicle_motion PRIVATE -fno-fast-math -ffp-contract=off -frounding-math)
endif()
if(HALO2_SANITIZERS AND NOT MSVC)
    target_compile_options(halo2_physics_vehicle_motion PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(halo2_physics_vehicle_motion PUBLIC -fsanitize=address,undefined)
endif()
if(TARGET halo2_systems)
    target_link_libraries(halo2_systems PUBLIC halo2_physics_vehicle_motion)
endif()
if(BUILD_TESTING)
    add_executable(physics_vehicle_motion_tests tests/physics_vehicle_motion_tests.cpp)
    add_executable(native_vehicle_marker_emission_instruction_tests
        tests/native_vehicle_marker_emission_instruction_tests.cpp)
    target_include_directories(native_vehicle_marker_emission_instruction_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_features(native_vehicle_marker_emission_instruction_tests PRIVATE cxx_std_20)
    add_test(NAME native_vehicle_marker_emission_instruction COMMAND native_vehicle_marker_emission_instruction_tests)
    add_executable(native_vehicle_marker_matrix_instruction_tests
        tests/native_vehicle_marker_emission_instruction_tests.cpp)
    target_include_directories(native_vehicle_marker_matrix_instruction_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(native_vehicle_marker_matrix_instruction_tests PRIVATE cxx_std_20)
    target_compile_definitions(native_vehicle_marker_matrix_instruction_tests PRIVATE HALO2_TEST_VEHICLE_MARKER_MATRIX)
    add_test(NAME native_vehicle_marker_matrix_instruction COMMAND native_vehicle_marker_matrix_instruction_tests)
    target_link_libraries(physics_vehicle_motion_tests PRIVATE halo2_physics_vehicle_motion nlohmann_json::nlohmann_json)
    foreach(image IN ITEMS disc u5)
        add_test(NAME original_physics_vehicle_motion_${image} COMMAND physics_vehicle_motion_tests
            ${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/vehicle-motion-20261011/original-verified/${image}.json)
        set_tests_properties(original_physics_vehicle_motion_${image} PROPERTIES SKIP_RETURN_CODE 77)
    endforeach()
    if(NOT MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i.86)$")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND EXISTS "${HALO2_TU15_GAMEPLAY_XBE}")
            set(vehicle_reference_python "${Python3_EXECUTABLE}")
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.tools/python/bin/python")
                set(vehicle_reference_python "${CMAKE_CURRENT_SOURCE_DIR}/.tools/python/bin/python")
            endif()
            set(vehicle_velocity_fixture_arg)
            set(vehicle_wake_fixture_arg)
            if(HALO2_SPECIALIZE_NATIVE_OPERANDS)
                set(vehicle_velocity_fixture_dir "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-velocity-fixture")
                set(vehicle_velocity_remap "${vehicle_velocity_fixture_dir}/remap_sites.inc")
                add_custom_command(OUTPUT "${vehicle_velocity_remap}"
                    COMMAND "${Python3_EXECUTABLE}" -B
                        "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_world_leaves_remap_sites.py"
                        "${vehicle_velocity_fixture_dir}" vehicle_sites
                    DEPENDS tools/native_world_leaves_remap_sites.py src/physics/physics_phantom_world_tu15_generated.cpp
                    VERBATIM)
                add_custom_target(native_tu15_vehicle_fixture_sites DEPENDS "${vehicle_velocity_remap}")
                foreach(vehicle_fixture IN ITEMS native_tu15_vehicle_velocity_tests native_tu15_vehicle_wake_tests)
                    add_executable(${vehicle_fixture} tests/native_tu15_vehicle_motion_prologue_tests.cpp)
                    add_dependencies(${vehicle_fixture} native_tu15_vehicle_fixture_sites)
                    target_include_directories(${vehicle_fixture} PRIVATE
                        "${CMAKE_CURRENT_SOURCE_DIR}/src" "${vehicle_velocity_fixture_dir}")
                    target_compile_definitions(${vehicle_fixture} PRIVATE HALO2_TEST_LINKED_VEHICLE_UPDATE)
                    target_compile_options(${vehicle_fixture} PRIVATE -fno-fast-math -ffp-contract=off -frounding-math)
                    target_link_libraries(${vehicle_fixture} PRIVATE halo2_physics_phantom_force_tu15 nlohmann_json::nlohmann_json)
                endforeach()
                target_compile_definitions(native_tu15_vehicle_wake_tests PRIVATE HALO2_TEST_LINKED_PHANTOM_WORLD)
                target_link_libraries(native_tu15_vehicle_wake_tests PRIVATE halo2_physics_phantom_world_tu15)
                set(vehicle_velocity_fixture_arg --linked-fixture $<TARGET_FILE:native_tu15_vehicle_velocity_tests>)
                set(vehicle_wake_fixture_arg --linked-fixture $<TARGET_FILE:native_tu15_vehicle_wake_tests>)
            endif()
            add_test(NAME native_tu15_vehicle_motion_prologue_20e350
                COMMAND "${vehicle_reference_python}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_motion_prologue_tu15.py"
                --compiler "${CMAKE_CXX_COMPILER}" --xbe "${HALO2_TU15_GAMEPLAY_XBE}"
                ${vehicle_velocity_fixture_arg}
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-motion-prologue.json")
            set_tests_properties(native_tu15_vehicle_motion_prologue_20e350 PROPERTIES TIMEOUT 180)
            add_test(NAME native_tu15_vehicle_contact_impulse_20ecf7
                COMMAND "${vehicle_reference_python}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_motion_prologue_tu15.py"
                --compiler "${CMAKE_CXX_COMPILER}" --xbe "${HALO2_TU15_GAMEPLAY_XBE}"
                ${vehicle_velocity_fixture_arg} --contact-impulse
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-impulse.json")
            set_tests_properties(native_tu15_vehicle_contact_impulse_20ecf7 PROPERTIES TIMEOUT 180)
            add_test(NAME native_tu15_body_velocity_1d92c0
                COMMAND "${vehicle_reference_python}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_motion_prologue_tu15.py"
                --compiler "${CMAKE_CXX_COMPILER}" --xbe "${HALO2_TU15_GAMEPLAY_XBE}"
                ${vehicle_velocity_fixture_arg} --body-velocity
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-body-velocity.json")
            set_tests_properties(native_tu15_body_velocity_1d92c0 PROPERTIES TIMEOUT 180)
            add_test(NAME native_tu15_body_wake_316d40
                COMMAND "${vehicle_reference_python}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_motion_prologue_tu15.py"
                --compiler "${CMAKE_CXX_COMPILER}" --xbe "${HALO2_TU15_GAMEPLAY_XBE}"
                ${vehicle_wake_fixture_arg} --wake-world
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-body-wake-world.json")
            set_tests_properties(native_tu15_body_wake_316d40 PROPERTIES TIMEOUT 180)
            if(TARGET native_tu15_vehicle_wake_tests)
                add_test(NAME native_tu15_world_lock_registry_2e12a0
                    COMMAND "${vehicle_reference_python}" -B
                    "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_motion_prologue_tu15.py"
                    --compiler "${CMAKE_CXX_COMPILER}" --xbe "${HALO2_TU15_GAMEPLAY_XBE}"
                    ${vehicle_wake_fixture_arg} --world-lock-registry
                    --report "${CMAKE_CURRENT_BINARY_DIR}/native-world-lock-registry.json")
                set_tests_properties(native_tu15_world_lock_registry_2e12a0 PROPERTIES TIMEOUT 300)
            endif()
        endif()
        add_test(NAME native_tu15_vehicle_wheel_offset_20e414
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_cross_product_20e481
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --cross-product --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_force_20e4f4
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --force --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_response_20e6c3
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --response --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_output_20e91f
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --output-stage --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_scratch_reset_20ea32
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --scratch-reset --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_curve_20e84a
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --curve --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_contact_output_20f6e0
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --contact-output --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_contact_projection_20ee92
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_wheel_offset_20e414.py"
                --contact-projection --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_alternate_tangent_20f09a
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_alternate_tangent_20f09a.py"
                --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-alternate-tangent-20f09a.json")
        set_tests_properties(native_tu15_vehicle_alternate_tangent_20f09a PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_wheel_contact_query_20f3a8
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_query_20f3a8.py"
                --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_contact_collection_20ea64
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_collection_20ea64.py"
                --compiler "${CMAKE_CXX_COMPILER}")
        add_test(NAME native_tu15_vehicle_wheel_contact_surface_20f187
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_surface_20f187.py"
                --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-surface-20f187.json")
        set_tests_properties(native_tu15_vehicle_wheel_contact_surface_20f187 PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_wheel_contact_weight_20f209
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_surface_20f187.py"
                --weight --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-weight-20f209.json")
        set_tests_properties(native_tu15_vehicle_wheel_contact_weight_20f209 PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_slip_impulse_20f2d7
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_surface_20f187.py"
                --impulse --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-slip-impulse-20f2d7.json")
        set_tests_properties(native_tu15_vehicle_slip_impulse_20f2d7 PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_contact_release_call_20f8f4
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_release_call_20f8f4.py"
                --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-release-call-20f8f4.json")
        set_tests_properties(native_tu15_vehicle_contact_release_call_20f8f4 PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_contact_select_20f900
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_select_20f900.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-select-20f900.json")
        set_tests_properties(native_tu15_vehicle_contact_select_20f900 PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_contact_force_20f631
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_force_20f631.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-force-20f631.json")
        set_tests_properties(native_tu15_vehicle_contact_force_20f631 PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_motion_return_20fb5b
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_surface_20f187.py"
                --epilogue --compiler "${CMAKE_CXX_COMPILER}"
                --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-motion-return-20fb5b.json")
        set_tests_properties(native_tu15_vehicle_motion_return_20fb5b PROPERTIES TIMEOUT 180)
        add_test(NAME native_tu15_vehicle_contact_filter_20f9a0
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_contact_filter_20f9a0.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-contact-filter-20f9a0.json")
        set_tests_properties(native_tu15_vehicle_contact_filter_20f9a0 PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_descriptor_query_20f9b5
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_descriptor_query_20f9b5.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-descriptor-query-20f9b5.json")
        set_tests_properties(native_tu15_vehicle_descriptor_query_20f9b5 PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_descriptor_result_20f9fd
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_descriptor_result_20f9fd.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-descriptor-result-20f9fd.json")
        set_tests_properties(native_tu15_vehicle_descriptor_result_20f9fd PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_descriptor_decrement_20fa84
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_descriptor_decrement_20fa84.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-descriptor-decrement-20fa84.json")
        set_tests_properties(native_tu15_vehicle_descriptor_decrement_20fa84 PROPERTIES TIMEOUT 300)
        add_test(NAME native_tu15_vehicle_descriptor_call_handoffs
            COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_test.py" --
                "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_native_vehicle_descriptor_call_handoffs.py"
                --compiler "${CMAKE_CXX_COMPILER}" --report "${CMAKE_CURRENT_BINARY_DIR}/native-vehicle-descriptor-call-handoffs.json")
        set_tests_properties(native_tu15_vehicle_descriptor_call_handoffs PROPERTIES TIMEOUT 300)
    endif()
endif()
