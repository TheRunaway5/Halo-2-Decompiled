"""Bind original TU1.5 impact presentation in the published environment unit."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/vehicles/native_tu15_impact_presentation_queries.hpp"\n'
SELECTION_INCLUDE = '#include "physics/vehicles/native_tu15_impact_presentation_selection.hpp"\n'
MATERIAL_INCLUDE = '#include "physics/vehicles/native_tu15_impact_effect_material.hpp"\n'
SELECTION_PIN = '981712f0d4edf0e90e9e35793c70178a3c1e8bd5ddceb4e097b3ff824c2af0a4'
SELECTION = '''void run_18b1d0(MathState &s) {
    halo2::native_tu15_impact_presentation_selection::select(s,
        [](auto &state) { run_18b160(state); }, [](auto &state) { run_1755b0(state); },
        [](auto &state) { run_18af20(state); }, [](auto &state) { run_18b0c0(state); });
}'''
LEAVES = {
    '1755b0': ('proximity', '261da71c4999f3a3306e30cc66d29079a4b58d5242b4afee8c7e834fc755158e'),
    '18b160': ('radius', 'f68b42113f89751c18ee6c8ddcd80fc4232cf70797d7db5cfa37ad432bb5b98a'),
}
MATERIAL = {
    '18add0': ('material', '317ba06b8813b2f622638e61d68ae969dbccbf27c2f14dd2603fedf4676f8302', ''),
    '18ae80': ('category', 'c8092280c30b3602ef8f291087a7bba82e9cb16dfa1336a3c644c3d7fa956233', ''),
    '18af20': ('definition', '3db1618cf55b2bd40090d021c6c80fda42356326687efa2cac32b9f127558efd',
              ',\n        [](auto &state) { run_18ae80(state); }, [](auto &state) { run_18add0(state); }'),
    '18b0c0': ('inherited', '8525b945a172bbea0f48123a9299046020f1b8a62c3d255f57c1c1794f7a0353',
              ',\n        [](auto &state) { run_18ae80(state); }, [](auto &state) { run_18add0(state); }'),
}


def leaf_binding(entry, method):
    return (f'void run_{entry}(MathState &s) {{\n'
            f'    halo2::native_tu15_impact_presentation_queries::{method}(s);\n}}')


def install(source):
    entry = function(source, 'source_run_physics_vehicle_environment_state_runtime')
    provider = function(source, 'run_18b1d0')
    existing = source.count(INCLUDE) == 1
    expected_counts = {pc: 1 for pc in (*LEAVES, *MATERIAL, '18b1d0')}
    if (any(entry.count(f'case 0x{pc}u:run_{pc}(s);break;') != count for pc, count in expected_counts.items()) or
            (existing and (source.count(SELECTION_INCLUDE) != 1 or provider != SELECTION)) or
            (not existing and (SELECTION_INCLUDE in source or digest(provider) != SELECTION_PIN))):
        raise ValueError('Authenticated TU1.5 impact selection or provider changed')
    output = source
    for pc, (method, pin) in LEAVES.items():
        body = function(source, f'run_{pc}')
        bound = leaf_binding(pc, method)
        if existing and body == bound:
            continue
        if INCLUDE in source or digest(body) != pin:
            raise ValueError(f'Authenticated TU1.5 impact query changed at {pc}')
        output = output.replace(body, bound, 1)
    for pc, (method, pin, providers) in MATERIAL.items():
        body = function(source, f'run_{pc}')
        bound = (f'void run_{pc}(MathState &s) {{\n'
                 f'    halo2::native_tu15_impact_effect_material::{method}(s{providers});\n}}')
        if source.count(MATERIAL_INCLUDE) == 1 and body == bound:
            continue
        if MATERIAL_INCLUDE in source or digest(body) != pin:
            raise ValueError(f'Authenticated TU1.5 impact effect material owner changed at {pc}')
        output = output.replace(body, bound, 1)
    if MATERIAL_INCLUDE not in source:
        output = MATERIAL_INCLUDE + output
    if existing:
        return output
    return INCLUDE + SELECTION_INCLUDE + output.replace(provider, SELECTION, 1)
