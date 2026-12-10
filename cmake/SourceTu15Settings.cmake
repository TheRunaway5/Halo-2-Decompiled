add_library(halo2_tu15_settings_runtime OBJECT src/platform/native_tu15_settings_runtime.cpp)
target_include_directories(halo2_tu15_settings_runtime PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(halo2_tu15_settings_runtime PRIVATE cxx_std_20)

add_library(halo2_source_tu15_settings STATIC
    src/platform/source_tu15_settings.cpp
    src/platform/source_tu15_settings_startup.cpp
    $<TARGET_OBJECTS:halo2_tu15_settings_runtime>)
target_include_directories(halo2_source_tu15_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(halo2_source_tu15_settings PUBLIC cxx_std_20)
target_link_libraries(halo2_source_tu15_settings PUBLIC halo2_source_tu15_startup_records)
if(TARGET halo2_systems)
    target_link_libraries(halo2_systems PUBLIC halo2_source_tu15_settings)
endif()
set(settings_targets halo2_source_tu15_settings halo2_tu15_settings_runtime)
if(BUILD_TESTING)
    add_library(tu15_settings_runtime_reference OBJECT
        src/platform/source_tu15_settings_runtime_generated.cpp)
    target_include_directories(tu15_settings_runtime_reference PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(tu15_settings_runtime_reference PRIVATE cxx_std_20)
    target_compile_definitions(tu15_settings_runtime_reference PRIVATE
        source_run_tu15_settings_runtime=source_run_tu15_settings_runtime_reference)
    add_executable(native_tu15_settings_runtime_tests tests/native_tu15_settings_runtime_tests.cpp)
    target_include_directories(native_tu15_settings_runtime_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(native_tu15_settings_runtime_tests PRIVATE cxx_std_20)
    target_link_libraries(native_tu15_settings_runtime_tests PRIVATE
        halo2_tu15_settings_runtime tu15_settings_runtime_reference)
    list(APPEND settings_targets tu15_settings_runtime_reference native_tu15_settings_runtime_tests)
    add_test(NAME native_tu15_settings_runtime COMMAND native_tu15_settings_runtime_tests)

    add_executable(source_tu15_settings_tests tests/source_tu15_settings_tests.cpp
        src/runtime/source_runtime_memory.cpp src/runtime/source_runtime_image.cpp src/runtime/source_runtime_host_virtual_memory.cpp)
    target_link_libraries(source_tu15_settings_tests PRIVATE halo2_snapshot_storage)
    target_link_libraries(source_tu15_settings_tests PRIVATE halo2_source_tu15_settings nlohmann_json::nlohmann_json)
    add_test(NAME original_tu15_fresh_startup_settings COMMAND source_tu15_settings_tests
        ${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/tu15-settings-startup-20261012/original-v2/fixture.json
        "/home/eric/.local/share/halo2-native/imports/halo2-dlc-927a4b262a57/Halo 2 DLC/content/u5English/default.xbe"
        ${CMAKE_CURRENT_SOURCE_DIR}/analysis/multiplayer/sandbox-source/tu15-kernel-hardware-20261012/boot-v3/eeprom.bin)
    set_tests_properties(original_tu15_fresh_startup_settings PROPERTIES SKIP_RETURN_CODE 77)
endif()
foreach(settings_target IN LISTS settings_targets)
    if(MSVC)
        target_compile_options(${settings_target} PRIVATE /fp:strict)
    else()
        target_compile_options(${settings_target} PRIVATE -fno-fast-math -ffp-contract=off -frounding-math)
    endif()
    if(HALO2_SANITIZERS AND NOT MSVC)
        target_compile_options(${settings_target} PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${settings_target} PUBLIC -fsanitize=address,undefined)
    endif()
endforeach()
unset(settings_targets)
