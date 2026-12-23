"""Bind TU1.5 contact pair, group lookup and bounded row insertion while retaining the original child boundaries."""

from native_physics_wake_replacements import bind_relocated

INCLUDE = '#include "physics/runtime/native_tu15_contact_properties_frame.hpp"\n'
FUNCTIONS = {'27e2d0': 'notify_pair', '1d8e50': 'find_member', '1d3df0': 'append_contact'}
UNITS = {'ObservedWorldState': (
    '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2',
    {
        '27e2d0': ('c4f47b1e9604b195f05be5dbd31d7e8faf783b7d24a32142cb9288c9f40cd714',
                   '00ff0f90ba41396fe52b66d2caad58bcb1242345de7843b86b5ea8e1475c1702'),
        '1d8e50': ('2458f1ae1fa1d20dc6c69a36a6fd7ae1dba8aa7fd237c0ea7053d52afa30b0b2',
                   'bd833b21aa1ee2811b27d2a0c505932418dd6cb5f3b4f19f75706de4b52ce898'),
        '1d3df0': ('c2888fa3209ed52224d4eafad579d5cf332419df7d7bf5998fd7b2aa2b276ba7',
                   '0730ff5283c2cc642039d42a86e370bf8df6a225011e4f0bfd3991690cba4675'),
    })}


def prefix(state, entry):
    owner, invoke = {
        '27e2d0': ('Pair', 'notify(run_1d3fc0)'),
        '1d8e50': ('Group', 'find(run_2295f0)'),
        '1d3df0': ('Rows', 'append(run_1d40b0, run_2df710, run_1d2df0, run_1dc1a0)'),
    }[entry]
    return ('\n    if(halo2::native_contact_properties::admitted(s.image))\n'
            f'        return halo2::native_contact_properties::{owner}<{state}>{{{{s}}}}.{invoke};')


def install(canonical, output):
    return bind_relocated(canonical, output, INCLUDE, UNITS, prefix)
