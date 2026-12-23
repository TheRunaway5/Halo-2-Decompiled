include_guard(GLOBAL)

# Both callbacks use selected PCs directly. Keep each prepared source at
# its original relative path so optional execution accounting can recover
# the authority and instrument all fallback statements.
function(halo2_native_phantom_callbacks output relative)
    set(original "${PROJECT_SOURCE_DIR}/src/${relative}")
    set(alias "${CMAKE_BINARY_DIR}/native-operands/${relative}")
    string(REGEX REPLACE "\\.cpp$" ".operands.json" receipt "${alias}")
    set(provider "${PROJECT_SOURCE_DIR}/tools/native_frame_phantom.py")
    add_custom_command(OUTPUT "${alias}" "${receipt}"
        COMMAND "${Python3_EXECUTABLE}" -B "${provider}" --source "${original}" --output "${alias}"
        DEPENDS "${original}" "${provider}" "${PROJECT_SOURCE_DIR}/tools/native_frame_turf_forces.py"
        COMMENT "Binding TU1.5 physics callbacks in ${relative}"
        VERBATIM)
    set(${output} "${alias}" PARENT_SCOPE)
endfunction()
