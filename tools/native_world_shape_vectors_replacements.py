"""Bind TU1.5 2E7D90, 2E8120 and 323A10 shape vector queries while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_shape_vectors_frame.hpp"\n'
FUNCTIONS = {'2e42a0': 'pick_endpoint', '2e4670': 'bound_endpoints', '31feb0': 'point_velocity'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '2e42a0': ('a7a47cc91930dc7f6e12f9ed7aca480e12bbf651a974b7cdfb39919efbc29c91',
                   'a22721956e6bedeefc9a2329d6454a85cf51d41e7ae7e5f46c27917ec91b18f6'),
        '2e4670': ('1692935b3581444f50f6cd96c2200e80b261d641ab7d9920ff3f00ce00682e60',
                   '1692935b3581444f50f6cd96c2200e80b261d641ab7d9920ff3f00ce00682e60'),
        '31feb0': ('d545e4ac84dd86c1ec4ab36544efb7973a50adc9c9e5cea53cdd7b599adeaa7e',
                   'd545e4ac84dd86c1ec4ab36544efb7973a50adc9c9e5cea53cdd7b599adeaa7e'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '2e42a0': ('Capsule', 'support()'),
        '2e4670': ('Bounds', 'transformed()'),
        '31feb0': ('Velocity', 'evaluate()'),
    }[entry]
    return ('\n    if(halo2::native_shape_vectors::admitted(s.image))\n'
            f'        return halo2::native_shape_vectors::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
