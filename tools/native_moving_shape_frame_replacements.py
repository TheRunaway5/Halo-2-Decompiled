"""Authenticate the complete live-support TU1.5 moving-shape caller."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_moving_shape_frame.hpp"\n'
UNITS = {'WorldState': (
    '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
    {'2e5320': ('44f90283d363b214816b5b7f8db13b6e964d04509b9ad6857461b886a6af2a1d',
                '88ae46e20f93d5611f1eb8482fce39b387f20486b072ccd743abb4f114ac9fbf')})}


def prefix(state, entry):
    assert state == 'WorldState' and entry == '2e5320'
    return ('\n    if(halo2::native_moving_shape_frame::admitted(s.image))\n'
            '        return halo2::native_moving_shape_frame::Process<WorldState>{{s}}.run('
            'dispatch, run_309150, run_2f8b60);')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
