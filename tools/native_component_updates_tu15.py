"""Select TU1.5 velocity delivery, shape queries and collision list ownership."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_component_updates.hpp"\n'
FUNCTIONS = {'1c8430': 'velocities', '313e50': 'release_edges', '3037c0': 'center',
             '2ef970': 'initialize_contacts', '2efa10': 'release_contacts', '2e2380': 'motion_bounds'}
UNITS = {
    'VehicleState': (
        '1ad94227d3a1fefcce67499652d13611b97df348eef749f2bb19c323da59196a',
        {
            '1c8430': ('ffd62a12390ca874ef64502e1b9dcc0091a841fd4da7831103aa3488f09d92b0',
                       'fa449d36bbe988797b194969e36c6360af59eddef9b2178348a442b078a4c472'),
        }),
    'ObservedWorldState': (
        '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
        {
            '313e50': ('59f7076071b0fabf75e69a9e0b7436224adbbb6b350ab684402bd5ef8aab2b34',
                       '47db7f98c8e81fc8aedb8594916de5ebc7326ac01c176d3e06c33e99702f3974'),
            '3037c0': ('430d922f80baf783fa790a2e9295fe7f82b5a31445d06ea4a25ff71d9f207da0',
                       '430d922f80baf783fa790a2e9295fe7f82b5a31445d06ea4a25ff71d9f207da0'),
            '2ef970': ('feb8bdd66e3e576f5441a12ceae30d280e108d283391c4234027b2f1d5c04f3d',
                       'c074737d78c201b94959aa2254fe7d71dd4f3c24e719b9e350657ec15a3d6641'),
            '2efa10': ('022fcdc9579a18126c3b0aa18994d84ddf69d571d817445e0c50ac62f23cb61b',
                       '785bb1d0616b1a5169a79f96e92994588b7fb2efe9ac933be522a88632753bb2'),
            '2e2380': ('e32c6be7a56c0beb8e5352ffc56a41dadf2f2f8b8096d92cb35579860365f291',
                       '3e1ad739e3c751967c522b52c39eaa22d34b2b27c5473f30ae1502edf4af07cb'),
        }),
}


def prefix(state, entry):
    args = 's' if entry == '3037c0' else 's, dispatch'
    return ('\n    if(halo2::native_component_updates::admitted(s.image))\n'
            f'        return halo2::native_component_updates::{FUNCTIONS[entry]}({args});')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
