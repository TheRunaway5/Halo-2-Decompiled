"""Bind TU1.5 185A00 and 282080 while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_surface_frame.hpp"\n'
FUNCTIONS = {'184600': 'surface_values', '27e610': 'shape_contact'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '184600': ('011e226b14970ac07439cdc8abb782818ae71a4af48d2c8ed5a0858e8becfd97',
                   'bd7ab73ec5d52da57369df21f94d03431b52c58bf284a9f38df9e4aa342035be'),
        '27e610': ('1cc8128aaaf261b9d62addd0a87b277bb619d2bc17503993adc89726925e1c36',
                   '7874310d117c0e05606e7a6bb657765b97b01d4137643f0dc79803e743d4aa53'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '184600': ('Surface', 'resolve(dispatch, run_1f1de0, run_1d2c70)'),
        '27e610': ('DispatchContact', 'process(dispatch, run_1d2c70, run_31b950)'),
    }[entry]
    return ('\n    if(halo2::native_contact_surface::admitted(s.image))\n'
            f'        return halo2::native_contact_surface::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
