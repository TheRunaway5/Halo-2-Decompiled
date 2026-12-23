"""Bind both contact-record frames with their exact TU1.5 property walks."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_record_frame.hpp"\n'
FUNCTIONS = {'1d2df0': 'initialize', '1d3fc0': 'lookup'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '1d2df0': ('ed222bb403215d4d7acf0908a9d7b6da77803b7954a0fa1c5bd20f51208a140d',
                   '0b414660e6c1caeb3c2d720b194c64add32195ecbe4a0740e40fd00d8c29d4da'),
        '1d3fc0': ('97170a8c3160a36cbfe7e42794ee189e2d40057b088e3e84e68ddc799462e97d',
                   '97170a8c3160a36cbfe7e42794ee189e2d40057b088e3e84e68ddc799462e97d'),
    })}


def prefix(state, entry):
    invoke = 'initialize()' if entry == '1d2df0' else 'lookup(run_1d40b0)'
    return ('\n    if(halo2::native_contact_records::admitted(s.image))\n'
            f'        return halo2::native_contact_records::Records<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
