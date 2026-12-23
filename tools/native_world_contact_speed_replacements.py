"""Bind TU1.5 283120 while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_speed_frame.hpp"\n'
FUNCTIONS = {'27f6c0': 'evaluate_speed'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '27f6c0': ('3fed58513830f164cae08aee45b7409a4610686872413748db7d37a33628e77f',
                   'f683b777e292c6d12cf130e2ab4ec70efbde57dafa0fbafd8ddb81ed0d052d65'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '27f6c0': ('Contact', 'evaluate(dispatch, run_27f570, run_1d3700)'),
    }[entry]
    return ('\n    if(halo2::native_contact_speed::admitted(s.image))\n'
            f'        return halo2::native_contact_speed::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
