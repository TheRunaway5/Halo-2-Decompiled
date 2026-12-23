"""Bind TU1.5 1D77D0 contact response while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_response_frame.hpp"\n'
FUNCTIONS = {'1d2f10': 'resolve_contact'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '1d2f10': ('e91c16a5febb11f7638905fa59d9c9eb396f790bcc00a2200651be16c9e09fe3',
                   'b98c7eaa0a4a4a0e3e08a8ec30c97481d8a974acc52c27ec99e67209ec6c9087'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '1d2f10': ('Response', 'apply(dispatch, run_1d32a0, source_estimate)'),
    }[entry]
    return ('\n    if(halo2::native_contact_response::admitted(s.image))\n'
            f'        return halo2::native_contact_response::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
