"""Bind the TU1.5 player movement projection and unit control record."""

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "gameplay/players/native_tu15_control_vectors.hpp"\n'
CALLS = {
    '152e80': 'movement(run_152e00, run_152d60, run_e8a30)',
    '153070': 'control(run_cdcf0, run_152e80, run_c93d0, run_c92c0)',
}
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4', {
            '152e80': ('203861f70e7e70e1b5b40a449a1f0d1bc994a1e0896ac6b27464aee9d0e8a736',
                        'a8a1618fbe9a85a9175fd71e73905a31bd759bf693294bc2927af1d809f15320'),
            '153070': ('0935b133222164d6c35e1019fceba2f3c08daf7bfda012448448fec97ea99a31',
                        'ea61afd9e4543c99b8ebb49795cc2fa74bcbffca04405b99a69a5a93af4c7e2f'),
        }),
}


def prefix(state, entry):
    return f'\n    halo2::native_control_vectors::Control<{state}>{{{{s}}}}.{CALLS[entry]};'


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
