"""Bind TU1.5 281710 material choice and 2E4B60 shape callbacks while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_shape_dispatch_frame.hpp"\n'
FUNCTIONS = {'27dca0': 'dispatch_material', '2e1070': 'dispatch_shape'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '27dca0': ('ac5b82e8b8dc001df6f32ead1f9b9352f9ddae1e834d3bcffc098a7c659e95e2',
                   'a9c3487546d444ed675969387e4a9fe65f4307e6a32106e50f5239a20de78a16'),
        '2e1070': ('3c6dd8a0f2edc5d7dc1294ec435fd1d7dc7f891841e061534a4a7467ab744208',
                   'b4f7051f4d22932be2af2ce37dbdb18a5ccd929f793d87ea56db942f8234c050'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '27dca0': ('Material', 'process(dispatch, run_183910, run_183960, run_31b8d0, run_27de20)'),
        '2e1070': ('Shape', 'process(dispatch, run_3126f0, run_27f6c0)'),
    }[entry]
    return ('\n    if(halo2::native_shape_dispatch::admitted(s.image))\n'
            f'        return halo2::native_shape_dispatch::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
