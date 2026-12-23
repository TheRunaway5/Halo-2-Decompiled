"""Bind TU1.5 325D90, 325F20 and 325F80 contact slots while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_slots_frame.hpp"\n'
FUNCTIONS = {'322220': 'remove_slot', '322410': 'add_slot', '3223b0': 'publish_slot'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '322220': ('7ec2b82b4a486b48564a1d4194bb11e84656b2949f7006350242148438d5f411',
                   'ae2756a362c3e0d2b475de2eaecbdd6457eabb301ef9f040078cc764e4f2ce4e'),
        '322410': ('49806234e345b357123d19b1943b74b827e4071cda191fa2e9bde4f95d4fa5ae',
                   'ba2f3f3bf2099c9b2b685775bbd3aa32ccc07685b4cd754a865a5b347b76f084'),
        '3223b0': ('6259e70d79c2eec3a3b71f2e1be38f9462b8ce3d1d0f256e99305a000259009d',
                   'c2e23554040df7095e8ff8410f0ebd02fe01594987f27d1c6a0efa920ea7ff67'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '322220': ('Slots', 'erase(dispatch)'),
        '322410': ('Slots', 'insert(dispatch, run_2df710, run_3223b0)'),
        '3223b0': ('Slots', 'index(run_2df780)'),
    }[entry]
    return ('\n    if(halo2::native_contact_slots::admitted(s.image))\n'
            f'        return halo2::native_contact_slots::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
