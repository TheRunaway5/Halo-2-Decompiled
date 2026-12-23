"""Bind the original TU1.5 two-axis pose motion curves."""

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "physics/runtime/native_tu15_pose_motion.hpp"\n'
CALLS = {
    'c97e0': 'plan()',
    'c9ab0': 'synchronize()',
    'c9d20': 'update(run_30bd0, run_c9c30, run_32ccd8)',
}
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
        {
            'c97e0': ('e578777367af0793082534fdb39e570ad11acb9ac35df506f70ff9f179b71b09',
                       '2b394fb42058b2a00df65b5aad39450e9fedf6362a0bf363c5f77bbdb7debd14'),
            'c9ab0': ('4b18b3d9bdbe39db84dd09c0bde31bda611a53d73ea541b65c50c53e83f18793',
                       '74391aed97f8706354911a4656cdabdf53e0e8cad063346e8642846d7c26a07c'),
            'c9d20': ('ae3d99171eb44d4b2a747e8cae9c3b4884ced7f58059c3182436af5a925f77c7',
                       '8af7d3e10a69773411b5503541cf9dba0a29972ccafa67b2de9eb1d8732becba'),
        }),
}


def prefix(state, entry):
    if entry == 'c9d20':
        return (f'\n    halo2::native_pose_motion::Direction<{state}, native_fpatan, native_fcos, '
                f'native_fsin>{{{{{{s}}}}}}.{CALLS[entry]};')
    return f'\n    halo2::native_pose_motion::Motion<{state}>{{{{s}}}}.{CALLS[entry]};'


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
