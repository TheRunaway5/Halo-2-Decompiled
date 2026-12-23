"""Bind TU1.5 contact pair owners, preserving their original child calls."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_pair_frame.hpp"\n'
FUNCTIONS = {'2e5bc0': 'prepare_bounds', '27e160': 'evaluate_pair', '1d8ef0': 'admit_entry'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '2e5bc0': ('773746cb97cf79114e3e794065afbe512a7e7304b0d8163a5cb572596b3a9a4e',
                   '897c8cb0cc16c70a9f4b1f0a8d5e1b6a8034237c96c382b600b92dd8ed587186'),
        '27e160': ('2b0f078a942bd4b280f6ad80d319bc3be64f6dbf94fbb2797891fdf201df31ae',
                   '8c51c6b59eebbe9eacd3ac1329fd43244dfc4e23eadef7a311c125052426172e'),
        '1d8ef0': ('3bdfb25d175876783ad77b05641822c84f8047a229401fe2bd7704c46812eb4f',
                   '85e35d43b0e9860c4d88448ffc8f1480206cce34640c3e9ae6f2706f4bc61186'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '2e5bc0': ('Bounds', 'prepare(run_3066e0)'),
        '27e160': ('Pair', 'evaluate(run_184600, run_bb0c0)'),
        '1d8ef0': ('Admission', 'check(run_2287a0, run_229490)'),
    }[entry]
    return ('\n    if(halo2::native_contact_pair::admitted(s.image))\n'
            f'        return halo2::native_contact_pair::{owner}<{state}>{{{{{{s}}}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
